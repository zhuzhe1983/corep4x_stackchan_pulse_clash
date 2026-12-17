#pragma once

#include <cstdint>
#include "esp_err.h"

enum class ServoIntensity : uint8_t {
    OFF = 0,
    GENTLE = 1,  // Default: calm, small micro-gestures that settle dead-center
    LIVELY = 2,  // Larger expressive nods/tilts, still settles cleanly
};

enum class BodyMotion : uint8_t {
    IDLE = 0,
    SLAM_TABLE,     // Wind up -> dramatic snap slam down!
    TAUNT_LAUGH,    // Cocky side-to-side smirk + laughing nods
    SMUG_SWAY,      // Winning slow confident sway
    TENSE_LEAN,     // Neck-and-neck lean forward intense stare
    PANIC_TREMBLE,  // Losing jerk back + nervous micro-tremor
    DIRECT_HIT,     // Violent knockback slap when player hits bot face!
    CARD_PLAY_NOD,  // Crisp confident nod on bot play
    PET_HAPPY,      // Cute wiggle when player pets head
    VICTORY_DANCE,  // Big celebratory sway
    DEFEAT_SLUMP,   // Defeated head drop
};

enum class RgbEffect : uint8_t {
    IDLE_CYBER = 0,
    SLAM_SHOCKWAVE, // Expanding white/gold/cyan shockwave
    TAUNT_GOLD,     // Smug gold-purple chasing strobe
    TENSE_HEARTBEAT,// Slow intense lub-dub crimson-amber pulse
    PANIC_SIREN,    // Urgent flashing crimson/orange warning sweep
    HIT_STROBE,     // Violent red damage flash
    NFC_RING,       // Bright turquoise NFC lock-on swirl
    VICTORY_RAINBOW,
    DEFEAT_DIM,
};

struct HeadTouchState {
    bool left = false;
    bool center = false;
    bool right = false;
};

class StackChanBody {
public:
    static StackChanBody& instance();

    esp_err_t init();
    bool hasExpander() const { return expander_ok_; }
    bool hasServos() const { return servo_ok_; }
    bool hasHeadTouch() const { return touch_ok_; }

    // Trigger expressive motions (crisp finite one-shot, then settles completely still so screen is easy to tap)
    void playMotion(BodyMotion motion);
    void setAmbientMood(BodyMotion ambient_mood);
    void setServoIntensity(ServoIntensity level);
    ServoIntensity servoIntensity() const { return servo_intensity_; }
    bool isMoving(uint32_t now_ms) const;

    // RGB LED bar (12 WS2812 LEDs via PY32L020 @ 0x6F)
    void triggerRgbBurst(RgbEffect burst, uint32_t duration_ms = 650);
    void setAmbientRgb(RgbEffect ambient);

    // Poll top 3-zone capacitive touch (Si12T @ 0x68)
    HeadTouchState readHeadTouch();

    // Call periodically (~30-50 Hz) from background hardware task
    void tick(uint32_t now_ms);

    // Direct safe servo positioning (yaw deg: -60..+60, pitch deg: 5..78)
    void moveServos(float yaw_deg, float pitch_deg, uint16_t time_ms = 220);
    void releaseServoTorque();

private:
    void initExpander();
    void initServos();
    void initHeadTouch();
    void writeServoPos(uint8_t id, uint16_t raw_pos, uint16_t time_ms);
    void writeServoTorque(uint8_t id, bool enable);
    int readServoPos(uint8_t id);
    void pushRgbFrame(const uint8_t rgb[12][3]);

    void settleToAmbientPose(uint16_t time_ms = 240);

    bool expander_ok_ = false;
    bool servo_ok_ = false;
    bool touch_ok_ = false;

    int yaw_zero_ = 460;
    int pitch_zero_ = 620;

    BodyMotion active_motion_ = BodyMotion::IDLE;
    BodyMotion ambient_motion_ = BodyMotion::IDLE;
    volatile BodyMotion pending_motion_ = BodyMotion::IDLE;
    volatile bool has_pending_motion_ = false;
    volatile BodyMotion pending_ambient_ = BodyMotion::IDLE;
    volatile bool has_pending_ambient_ = false;
    bool motion_active_ = false;
    int motion_step_ = -1;
    ServoIntensity servo_intensity_ = ServoIntensity::GENTLE;
    uint32_t motion_start_ms_ = 0;
    uint32_t last_servo_cmd_ms_ = 0;
    bool torque_on_ = false;
    float cur_yaw_ = 0.0f;
    float cur_pitch_ = 22.0f;

    RgbEffect burst_rgb_ = RgbEffect::IDLE_CYBER;
    RgbEffect ambient_rgb_ = RgbEffect::IDLE_CYBER;
    uint32_t rgb_burst_until_ms_ = 0;
    uint32_t last_rgb_ms_ = 0;
    uint32_t last_motion_tick_ms_ = 0;
};
