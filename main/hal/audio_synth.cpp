#include "audio_synth.hpp"
#include "board_hal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

namespace {

static const char* TAG = "audio_synth";
constexpr int kSampleRate = 16000;
constexpr float kTwoPi = 6.283185307f;

// 15-bit NES/GameBoy-style LFSR digital noise (crisp metallic/electric grain)
struct LfsrNoise {
    uint16_t reg = 0x7FFF;
    int hold_cnt = 0;
    float held = 0.0f;

    // step_div controls metallic bitcrushed pitch (1 = crisp hiss, 4..16 = crunchy 8-bit static)
    float next(int step_div) {
        if (--hold_cnt <= 0) {
            hold_cnt = std::max(1, step_div);
            uint16_t bit = static_cast<uint16_t>((reg ^ (reg >> 1)) & 1u);
            reg = static_cast<uint16_t>((reg >> 1) | (bit << 14));
            held = (reg & 1u) ? 1.0f : -1.0f;
        }
        return held;
    }
};

inline float wrapPhase(float p) {
    p -= floorf(p);
    return p;
}

// Crisp band-limited-ish pulse wave with variable duty cycle (0.125 = sharp electric, 0.25 = arcade lead, 0.5 = square)
// Slight edge ramp (poly-ish softening) avoids harsh aliasing at 16 kHz while keeping crisp digital bite.
inline float pulseWave(float norm_phase, float duty) {
    float p = wrapPhase(norm_phase);
    return (p < duty) ? 1.0f : -1.0f;
}

// Pure digital triangle wave (warm retro arcade bass / soft chime body)
inline float triWave(float norm_phase) {
    float p = wrapPhase(norm_phase);
    return (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
}

// Quantized bitcrusher for authentic retro digital texture
inline float bitCrush(float x, float levels) {
    return roundf(x * levels) / levels;
}

inline float clamp1(float v) {
    if (v > 0.98f) return 0.98f;
    if (v < -0.98f) return -0.98f;
    return v;
}

inline float softClip(float v) {
    return tanhf(v * 1.25f);
}

// Clickless micro-envelope for individual staccato beeps inside a sequence
inline float staccatoEnv(float local_t, float note_len, float decay_rate, float gap_s = 0.006f) {
    if (local_t < 0.0f || local_t >= note_len - gap_s) return 0.0f;
    float atk = std::min(1.0f, local_t / 0.0025f);
    float rel = std::min(1.0f, (note_len - gap_s - local_t) / 0.004f);
    return atk * rel * expf(-local_t * decay_rate);
}

} // namespace

AudioSynth& AudioSynth::instance() {
    static AudioSynth inst;
    return inst;
}

void AudioSynth::init() {
    if (queue_) return;
    queue_ = xQueueCreate(4, sizeof(SfxId));
    xTaskCreatePinnedToCore(taskEntry, "audio_synth", 4096, this, 4, nullptr, 0);
}

void AudioSynth::play(SfxId id) {
    if (muted_ || !queue_ || !BoardHal::instance().audioReady()) return;
    // Keep queue responsive: if full, drop oldest
    if (xQueueSend(static_cast<QueueHandle_t>(queue_), &id, 0) != pdTRUE) {
        SfxId dummy;
        xQueueReceive(static_cast<QueueHandle_t>(queue_), &dummy, 0);
        xQueueSend(static_cast<QueueHandle_t>(queue_), &id, 0);
    }
}

void AudioSynth::taskEntry(void* arg) {
    static_cast<AudioSynth*>(arg)->runTask();
}

void AudioSynth::runTask() {
    SfxId id = SfxId::NONE;
    while (true) {
        if (xQueueReceive(static_cast<QueueHandle_t>(queue_), &id, portMAX_DELAY) == pdTRUE) {
            if (!muted_ && BoardHal::instance().audioReady()) {
                renderAndStream(id);
            }
        }
    }
}

void AudioSynth::renderAndStream(SfxId id) {
    auto& hal = BoardHal::instance();
    float dur_s = 0.22f;

    switch (id) {
        case SfxId::UI_TAP:          dur_s = 0.044f; break;
        case SfxId::CARD_SELECT:     dur_s = 0.076f; break;
        case SfxId::TABLE_SLAM:      dur_s = 0.29f;  break;
        case SfxId::ATTACK_SLASH:    dur_s = 0.21f;  break;
        case SfxId::DIRECT_FACE_HIT: dur_s = 0.39f;  break;
        case SfxId::SPELL_BOLT:      dur_s = 0.26f;  break;
        case SfxId::SPELL_STORM:     dur_s = 0.48f;  break;
        case SfxId::SPELL_FREEZE:    dur_s = 0.35f;  break;
        case SfxId::SPELL_HEAL:      dur_s = 0.34f;  break;
        case SfxId::SPELL_OVERCLOCK: dur_s = 0.36f;  break;
        case SfxId::SPELL_SEIZE:     dur_s = 0.39f;  break;
        case SfxId::NFC_LOCKON:      dur_s = 0.22f;  break;
        case SfxId::TAUNT_CHUCKLE:   dur_s = 0.38f;  break;
        case SfxId::PANIC_GASP:      dur_s = 0.33f;  break;
        case SfxId::HEARTBEAT:       dur_s = 0.36f;  break;
        case SfxId::TURN_START:      dur_s = 0.26f;  break;
        case SfxId::PET_CHIRP:       dur_s = 0.22f;  break;
        case SfxId::VICTORY_FANFARE: dur_s = 0.88f;  break;
        case SfxId::DEFEAT_TROMBONE: dur_s = 0.78f;  break;
        default: return;
    }

    const int total_frames = static_cast<int>(dur_s * kSampleRate);
    static bool s_logged_first = false;
    if (!s_logged_first) {
        ESP_LOGI(TAG, "Streaming digital pulse SFX id=%u (%d frames @ %d Hz)",
                 static_cast<unsigned>(id), total_frames, kSampleRate);
        s_logged_first = true;
    }

    constexpr int kChunk = 256;
    int16_t buf[kChunk * 2];

    float p1 = 0.0f; // Normalized oscillator phase [0..1)
    float p2 = 0.0f;
    float p3 = 0.0f;
    LfsrNoise lfsr;

    // 1-pole high-pass (~120 Hz) strips asymmetric PWM DC offset & sub-bass mud on micro speaker
    float hp_prev_x = 0.0f;
    float hp_y = 0.0f;

    for (int pos = 0; pos < total_frames; pos += kChunk) {
        int n = std::min(kChunk, total_frames - pos);
        for (int i = 0; i < n; ++i) {
            int idx = pos + i;
            float t = static_cast<float>(idx) / kSampleRate;
            float u = static_cast<float>(idx) / total_frames;
            float s = 0.0f;

            switch (id) {
                // -------------------------------------------------------------
                // 1. UI_TAP: Ultra-crisp Teenage Engineering / GameBoy tick-blip
                // -------------------------------------------------------------
                case SfxId::UI_TAP: {
                    float f = (t < 0.018f) ? 1568.0f : 2349.3f; // G6 -> D7 micro-double-tick
                    float lt = (t < 0.018f) ? t : (t - 0.018f);
                    p1 += f / kSampleRate;
                    float env = staccatoEnv(lt, (t < 0.018f) ? 0.018f : 0.026f, 80.0f, 0.002f);
                    s = (pulseWave(p1, 0.20f) * 0.45f + sinf(p1 * kTwoPi) * 0.25f) * env;
                    break;
                }

                // -------------------------------------------------------------
                // 2. CARD_SELECT: Tactile 2-step cyber cartridge snap-beep
                // -------------------------------------------------------------
                case SfxId::CARD_SELECT: {
                    float f = (t < 0.032f) ? 987.77f : 1479.98f; // B5 -> F#6
                    float lt = (t < 0.032f) ? t : (t - 0.032f);
                    p1 += f / kSampleRate;
                    float env = staccatoEnv(lt, (t < 0.032f) ? 0.032f : 0.044f, 38.0f, 0.003f);
                    float click = (t < 0.004f) ? (lfsr.next(2) * 0.25f) : 0.0f;
                    s = (pulseWave(p1, 0.25f) * 0.45f + triWave(p1) * 0.22f) * env + click;
                    break;
                }

                // -------------------------------------------------------------
                // 3. TABLE_SLAM: Punchy digital shock-pulse + 3-step electric confirm!
                // -------------------------------------------------------------
                case SfxId::TABLE_SLAM: {
                    // Tight digital kick sweep in micro-speaker punch band (280 -> 92 Hz)
                    float f_kick = 92.0f + 220.0f * expf(-t * 34.0f);
                    p1 += f_kick / kSampleRate;
                    float kick = (triWave(p1) * 0.75f + pulseWave(p1, 0.35f) * 0.35f) * expf(-t * 15.0f);

                    // Bitcrushed cyber snap transient (first 35ms)
                    float snap = lfsr.next(3) * expf(-t * 82.0f) * 0.65f;

                    // Crisp 3-step electric confirmation pulse riding the slam!
                    float arp = 0.0f;
                    if (t >= 0.025f) {
                        static const float kNotes[3] = { 659.25f, 987.77f, 1318.5f }; // E5-B5-E6
                        float at = t - 0.025f;
                        int step = std::min(2, static_cast<int>(at / 0.065f));
                        float lt = at - step * 0.065f;
                        p2 += kNotes[step] / kSampleRate;
                        float env = staccatoEnv(lt, (step == 2) ? 0.135f : 0.065f, 18.0f, 0.006f);
                        arp = pulseWave(p2, 0.25f) * env * 0.48f;
                    }
                    s = softClip(kick + snap + arp) * 0.88f;
                    break;
                }

                // -------------------------------------------------------------
                // 4. ATTACK_SLASH: High-speed arcade laser pulse slice!
                // -------------------------------------------------------------
                case SfxId::ATTACK_SLASH: {
                    // Rapid descending FM-modulated laser pulse
                    float f = 2400.0f * expf(-t * 16.0f) + 220.0f;
                    p1 += f / kSampleRate;
                    p2 += (f * 2.5f) / kSampleRate;
                    float fm = sinf(p1 * kTwoPi + 1.8f * sinf(p2 * kTwoPi));
                    float pulse = pulseWave(p1, 0.18f);
                    float edge = lfsr.next(2) * expf(-t * 36.0f) * 0.35f;
                    float env = expf(-t * 13.0f);
                    s = softClip((pulse * 0.55f + fm * 0.45f) * env + edge) * 0.82f;
                    break;
                }

                // -------------------------------------------------------------
                // 5. DIRECT_FACE_HIT: Core-breaker glitch crunch + stepped HP-hit buzz!
                // -------------------------------------------------------------
                case SfxId::DIRECT_FACE_HIT: {
                    // Punchy 8-bit impact crunch
                    float f_imp = 85.0f + 300.0f * expf(-t * 24.0f);
                    p1 += f_imp / kSampleRate;
                    float boom = bitCrush(triWave(p1) + 0.5f * pulseWave(p1, 0.5f), 6.0f) * expf(-t * 9.0f) * 0.85f;
                    float crunch = lfsr.next(5) * expf(-t * 18.0f) * 0.70f;

                    // Stepped retro glitch-alarm buzz (620 -> 480 -> 340 -> 220 Hz)
                    static const float kDrop[5] = { 660.0f, 520.0f, 415.0f, 310.0f, 220.0f };
                    int st = std::min(4, static_cast<int>(t / 0.055f));
                    float lt = t - st * 0.055f;
                    p2 += kDrop[st] / kSampleRate;
                    float buzz = pulseWave(p2, 0.15f) * staccatoEnv(lt, 0.055f, 16.0f, 0.005f) * 0.52f;

                    s = softClip(boom + crunch + buzz) * 0.90f;
                    break;
                }

                // -------------------------------------------------------------
                // 6. SPELL_BOLT: High-voltage electric pulse zap!
                // -------------------------------------------------------------
                case SfxId::SPELL_BOLT: {
                    // Stepped electric arc jumps every 16ms + narrow 12.5% PWM crackle
                    static const float kArc[16] = {
                        2350, 1760, 2637, 1318, 2093, 1568, 2489, 1175,
                        1976, 1397, 2217, 1046, 1760, 988,  1480, 784
                    };
                    int st = std::min(15, static_cast<int>(u * 16.0f));
                    float f = kArc[st];
                    p1 += f / kSampleRate;
                    p2 += (f * 3.17f) / kSampleRate; // Inharmonic electric spark sideband
                    float zap = pulseWave(p1, 0.125f) * 0.62f + sinf(p2 * kTwoPi) * 0.25f;
                    float spark = lfsr.next(2) * ((st & 1) ? 0.30f : 0.10f);
                    float env = expf(-t * 7.5f);
                    s = softClip((zap + spark) * env) * 0.78f;
                    break;
                }

                // -------------------------------------------------------------
                // 7. SPELL_STORM: Sweeping EMP digital thunder & pulse bursts
                // -------------------------------------------------------------
                case SfxId::SPELL_STORM: {
                    // Stepped EMP frequency modulation + rhythmic electric crackle
                    int tick = static_cast<int>(t / 0.022f);
                    float mod = ((tick % 3) == 0) ? 1.5f : (((tick % 3) == 1) ? 1.0f : 0.75f);
                    float f = (220.0f + 680.0f * (1.0f - u)) * mod;
                    p1 += f / kSampleRate;
                    p2 += (f * 2.13f) / kSampleRate;
                    float env = (u < 0.08f) ? (u / 0.08f) : expf(-(u - 0.08f) * 2.8f);
                    float wave = pulseWave(p1, 0.20f) * 0.50f * (0.5f + 0.5f * pulseWave(p2, 0.5f));
                    float thunder = lfsr.next(4 + static_cast<int>(u * 8.0f)) * 0.55f;
                    s = softClip((wave + thunder) * env) * 0.85f;
                    break;
                }

                // -------------------------------------------------------------
                // 8. SPELL_FREEZE: Crystalline 8-bit ice chimes (FM bell + 12.5% pulse)
                // -------------------------------------------------------------
                case SfxId::SPELL_FREEZE: {
                    static const float kIce[5] = { 2637.0f, 2093.0f, 1760.0f, 1568.0f, 1318.5f };
                    float step_len = dur_s / 5.0f;
                    int st = std::min(4, static_cast<int>(t / step_len));
                    float lt = t - st * step_len;
                    p1 += kIce[st] / kSampleRate;
                    p2 += (kIce[st] * 2.756f) / kSampleRate; // Classic glass/ice FM ratio
                    float bell = sinf(p1 * kTwoPi + 1.1f * sinf(p2 * kTwoPi) * expf(-lt * 30.0f));
                    float sparkle = pulseWave(p1, 0.125f) * 0.28f;
                    float env = staccatoEnv(lt, step_len, 22.0f, 0.004f);
                    s = (bell * 0.62f + sparkle) * env * 0.72f;
                    break;
                }

                // -------------------------------------------------------------
                // 9. SPELL_HEAL: Uplifting 16-bit chiptune restore arpeggio
                // -------------------------------------------------------------
                case SfxId::SPELL_HEAL: {
                    static const float kHeal[4] = { 523.25f, 659.25f, 783.99f, 1046.5f }; // C5-E5-G5-C6
                    float step_len = dur_s / 4.0f;
                    int st = std::min(3, static_cast<int>(t / step_len));
                    float lt = t - st * step_len;
                    float f = kHeal[st];
                    if (st == 3) f *= (1.0f + 0.012f * sinf(lt * 55.0f)); // Subtle retro vibrato
                    p1 += f / kSampleRate;
                    p2 += (f * 0.5f) / kSampleRate;
                    float env = staccatoEnv(lt, step_len, (st == 3) ? 8.0f : 18.0f, (st == 3) ? 0.002f : 0.007f);
                    s = (pulseWave(p1, 0.25f) * 0.48f + triWave(p2) * 0.35f) * env * 0.78f;
                    break;
                }

                // -------------------------------------------------------------
                // 10. SPELL_OVERCLOCK: 8-step quantized CPU turbo-charge beep ramp!
                // -------------------------------------------------------------
                case SfxId::SPELL_OVERCLOCK: {
                    static const float kClock[8] = {
                        392.0f, 440.0f, 523.25f, 659.25f, 783.99f, 1046.5f, 1318.5f, 1760.0f
                    };
                    float step_len = dur_s / 8.0f;
                    int st = std::min(7, static_cast<int>(t / step_len));
                    float lt = t - st * step_len;
                    p1 += kClock[st] / kSampleRate;
                    p2 += (kClock[st] * 1.5f) / kSampleRate;
                    float env = staccatoEnv(lt, step_len, 22.0f, 0.005f);
                    s = (pulseWave(p1, 0.25f) * 0.55f + pulseWave(p2, 0.125f) * 0.22f) * env * 0.78f;
                    break;
                }

                // -------------------------------------------------------------
                // 11. SPELL_SEIZE: Cyber data-packet hijack dual-tone modem chirp!
                // -------------------------------------------------------------
                case SfxId::SPELL_SEIZE: {
                    static const float kLo[6] = { 440.0f, 622.25f, 523.25f, 740.0f, 659.25f, 987.77f };
                    static const float kHi[6] = { 1318.5f, 1760.0f, 1480.0f, 2093.0f, 1760.0f, 2349.3f };
                    float step_len = dur_s / 6.0f;
                    int st = std::min(5, static_cast<int>(t / step_len));
                    float lt = t - st * step_len;
                    p1 += kLo[st] / kSampleRate;
                    p2 += kHi[st] / kSampleRate;
                    float env = staccatoEnv(lt, step_len, 16.0f, 0.006f);
                    float ring = pulseWave(p1, 0.25f) * 0.50f + pulseWave(p2, 0.125f) * 0.35f;
                    s = softClip(ring * env) * 0.76f;
                    break;
                }

                // -------------------------------------------------------------
                // 12. NFC_LOCKON: Iconic 3-step cyber hardware scanner tri-beep!
                // -------------------------------------------------------------
                case SfxId::NFC_LOCKON: {
                    static const float kNfc[3] = { 1174.66f, 1567.98f, 2349.32f }; // D6 -> G6 -> D7
                    static const float kAt[3]  = { 0.000f, 0.064f, 0.128f };
                    static const float kLen[3] = { 0.056f, 0.056f, 0.092f };
                    int st = (t < 0.064f) ? 0 : (t < 0.128f ? 1 : 2);
                    float lt = t - kAt[st];
                    p1 += kNfc[st] / kSampleRate;
                    float env = staccatoEnv(lt, kLen[st], (st == 2) ? 18.0f : 32.0f, 0.004f);
                    s = (pulseWave(p1, 0.25f) * 0.45f + sinf(p1 * kTwoPi) * 0.42f) * env * 0.80f;
                    break;
                }

                // -------------------------------------------------------------
                // 13. TAUNT_CHUCKLE: Playful 8-bit robot "bi-bi-bi!" smug chuckle
                // -------------------------------------------------------------
                case SfxId::TAUNT_CHUCKLE: {
                    float step_len = dur_s / 3.0f;
                    int syl = std::min(2, static_cast<int>(t / step_len));
                    float lt = t - syl * step_len;
                    float base = (syl == 0) ? 740.0f : (syl == 1) ? 880.0f : 659.25f;
                    float f = base * (1.0f - 0.30f * (lt / step_len));
                    p1 += f / kSampleRate;
                    p2 += (f * 2.0f) / kSampleRate;
                    float env = staccatoEnv(lt, step_len, 14.0f, 0.018f);
                    s = softClip((pulseWave(p1, 0.22f) * 0.55f + triWave(p2) * 0.25f) * env) * 0.74f;
                    break;
                }

                // -------------------------------------------------------------
                // 14. PANIC_GASP: Rapid 4-step retro arcade warning "bi-bo-bi-bo!"
                // -------------------------------------------------------------
                case SfxId::PANIC_GASP: {
                    static const float kAlert[4] = { 1318.5f, 1760.0f, 1396.9f, 2093.0f };
                    float step_len = dur_s / 4.0f;
                    int st = std::min(3, static_cast<int>(t / step_len));
                    float lt = t - st * step_len;
                    p1 += kAlert[st] / kSampleRate;
                    float env = staccatoEnv(lt, step_len, 18.0f, 0.009f);
                    s = pulseWave(p1, 0.15f) * env * 0.66f;
                    break;
                }

                // -------------------------------------------------------------
                // 15. HEARTBEAT: Tactical digital radar double-pulse ("bup-bup")
                // -------------------------------------------------------------
                case SfxId::HEARTBEAT: {
                    float env = 0.0f;
                    float f = 155.0f;
                    if (t < 0.095f) {
                        env = staccatoEnv(t, 0.095f, 24.0f, 0.004f);
                        f = 165.0f - 45.0f * (t / 0.095f);
                    } else if (t >= 0.155f && t < 0.250f) {
                        float lt = t - 0.155f;
                        env = 0.78f * staccatoEnv(lt, 0.095f, 26.0f, 0.004f);
                        f = 140.0f - 35.0f * (lt / 0.095f);
                    }
                    p1 += f / kSampleRate;
                    p2 += 440.0f / kSampleRate;
                    s = (triWave(p1) * 0.85f + pulseWave(p2, 0.125f) * 0.14f) * env * 0.82f;
                    break;
                }

                // -------------------------------------------------------------
                // 16. TURN_START: Snappy 3-step arcade "READY!" pulse chime
                // -------------------------------------------------------------
                case SfxId::TURN_START: {
                    static const float kReady[3] = { 587.33f, 880.0f, 1174.66f }; // D5 -> A5 -> D6
                    static const float kAt[3]    = { 0.000f, 0.068f, 0.136f };
                    static const float kLen[3]   = { 0.062f, 0.062f, 0.124f };
                    int st = (t < 0.068f) ? 0 : (t < 0.136f ? 1 : 2);
                    float lt = t - kAt[st];
                    p1 += kReady[st] / kSampleRate;
                    p2 += (kReady[st] * 0.5f) / kSampleRate;
                    float env = staccatoEnv(lt, kLen[st], (st == 2) ? 14.0f : 26.0f, 0.005f);
                    float tick = (t < 0.006f) ? (lfsr.next(3) * 0.25f) : 0.0f;
                    s = (pulseWave(p1, 0.25f) * 0.48f + triWave(p2) * 0.34f) * env * 0.82f + tick;
                    break;
                }

                // -------------------------------------------------------------
                // 17. PET_CHIRP: Cute 3-note rising robot trill
                // -------------------------------------------------------------
                case SfxId::PET_CHIRP: {
                    static const float kCute[3] = { 880.0f, 1318.5f, 1760.0f };
                    float step_len = dur_s / 3.0f;
                    int st = std::min(2, static_cast<int>(t / step_len));
                    float lt = t - st * step_len;
                    p1 += kCute[st] / kSampleRate;
                    float env = staccatoEnv(lt, step_len, 20.0f, 0.006f);
                    s = (pulseWave(p1, 0.25f) * 0.45f + sinf(p1 * kTwoPi) * 0.35f) * env * 0.70f;
                    break;
                }

                // -------------------------------------------------------------
                // 18. VICTORY_FANFARE: Heroic 2-channel 8-bit chiptune victory jingle!
                // -------------------------------------------------------------
                case SfxId::VICTORY_FANFARE: {
                    static const float kLead[6]   = { 523.25f, 659.25f, 783.99f, 1046.5f, 783.99f, 1046.5f };
                    static const float kBass[6]   = { 261.63f, 196.00f, 261.63f, 329.63f, 392.00f, 261.63f };
                    static const float kStarts[6] = { 0.00f, 0.10f, 0.20f, 0.30f, 0.46f, 0.56f };
                    static const float kLens[6]   = { 0.095f, 0.095f, 0.095f, 0.155f, 0.095f, 0.32f };
                    int st = 0;
                    for (int k = 5; k >= 0; --k) if (t >= kStarts[k]) { st = k; break; }
                    float lt = t - kStarts[st];
                    float f_lead = kLead[st];
                    if (st == 5 && lt > 0.06f) {
                        f_lead *= (1.0f + 0.015f * sinf(lt * 48.0f)); // Classic victory vibrato!
                    }
                    p1 += f_lead / kSampleRate;
                    p2 += kBass[st] / kSampleRate;
                    p3 += (f_lead * 1.5f) / kSampleRate; // Subtle 5th shimmer on final chord
                    float env = staccatoEnv(lt, kLens[st], (st == 5) ? 4.2f : 11.0f, (st == 5) ? 0.004f : 0.008f);
                    float lead = pulseWave(p1, 0.25f) * 0.52f + ((st == 5) ? pulseWave(p3, 0.125f) * 0.18f : 0.0f);
                    float bass = triWave(p2) * 0.42f;
                    s = softClip((lead + bass) * env) * 0.80f;
                    break;
                }

                // -------------------------------------------------------------
                // 19. DEFEAT_TROMBONE: Retro 8-bit power-down descending jingle
                // -------------------------------------------------------------
                case SfxId::DEFEAT_TROMBONE: {
                    static const float kLead[4]   = { 659.25f, 622.25f, 587.33f, 523.25f }; // E5-Eb5-D5-C5
                    static const float kBass[4]   = { 220.00f, 207.65f, 196.00f, 130.81f };
                    static const float kStarts[4] = { 0.00f, 0.15f, 0.30f, 0.45f };
                    static const float kLens[4]   = { 0.14f, 0.14f, 0.14f, 0.33f };
                    int st = 0;
                    for (int k = 3; k >= 0; --k) if (t >= kStarts[k]) { st = k; break; }
                    float lt = t - kStarts[st];
                    float f = kLead[st];
                    if (st == 3) {
                        // Stepped retro power-down bend + comic wobble
                        f *= (1.0f - lt * 0.55f + 0.025f * sinf(lt * 42.0f));
                    }
                    p1 += std::max(140.0f, f) / kSampleRate;
                    p2 += kBass[st] / kSampleRate;
                    float env = staccatoEnv(lt, kLens[st], (st == 3) ? 4.0f : 9.0f, (st == 3) ? 0.004f : 0.012f);
                    s = softClip((pulseWave(p1, 0.25f) * 0.50f + triWave(p2) * 0.38f) * env) * 0.76f;
                    break;
                }

                default:
                    break;
            }

            // Global clickless 2ms fade-in/out + 120 Hz DC/sub-mud high-pass for micro-speaker clarity
            float edge_env = 1.0f;
            if (idx < 32) edge_env = idx / 32.0f;
            else if (total_frames - 1 - idx < 32) edge_env = (total_frames - 1 - idx) / 32.0f;
            s *= edge_env;

            hp_y = 0.955f * (hp_y + s - hp_prev_x);
            hp_prev_x = s;

            int16_t sample = static_cast<int16_t>(clamp1(hp_y) * 21000.0f);
            buf[i * 2]     = sample;
            buf[i * 2 + 1] = sample;
        }
        hal.writeAudioStereo(buf, n);
    }

    // Brief zero tail to keep I2S DMA completely silent between beeps
    int16_t zero[128] = {};
    hal.writeAudioStereo(zero, 64);
}
