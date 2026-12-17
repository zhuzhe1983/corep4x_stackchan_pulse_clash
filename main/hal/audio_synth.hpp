#pragma once

#include <cstdint>

enum class SfxId : uint8_t {
    NONE = 0,
    UI_TAP,
    CARD_SELECT,
    TABLE_SLAM,      // Heavy dramatic table slam + pulse shockwave!
    ATTACK_SLASH,    // Crisp blade/laser attack hit
    DIRECT_FACE_HIT, // Huge bass impact + shield crack when hitting core!
    SPELL_BOLT,      // High-voltage electric zap
    SPELL_STORM,     // Sweeping electromagnetic thunder
    SPELL_FREEZE,    // Crystalline ice chime
    SPELL_HEAL,      // Ascending warm restore triad
    SPELL_OVERCLOCK, // Rising turbo power-up
    SPELL_SEIZE,     // Spooky sci-fi hijack sweep
    NFC_LOCKON,      // Futuristic NFC scan lock beep
    TAUNT_CHUCKLE,   // Cocky robotic "heh-heh-heh!"
    PANIC_GASP,      // Nervous comic alarm squeak
    HEARTBEAT,       // Tense low lub-dub
    TURN_START,      // Shonen battle drum + chime
    PET_CHIRP,       // Cute happy chirp when petting head
    VICTORY_FANFARE, // Big heroic victory fanfare
    DEFEAT_TROMBONE, // Dramatic comic defeat slide
};

class AudioSynth {
public:
    static AudioSynth& instance();

    void init();
    void play(SfxId id);
    void setMuted(bool muted) { muted_ = muted; }
    bool isMuted() const { return muted_; }

private:
    static void taskEntry(void* arg);
    void runTask();
    void renderAndStream(SfxId id);

    bool muted_ = false;
    void* queue_ = nullptr;
};
