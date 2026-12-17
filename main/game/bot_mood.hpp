#pragma once

#include <cstdint>
#include "pulse_engine.hpp"

enum class MangaExpr : uint8_t {
    IDLE_COOL = 0,   // Confident normal duel gaze
    SMUG_TAUNT,      // Winning cocky smirk + half-lidded eyes + sparkle
    DOMINATING,      // Huge lead: gleaming star eyes + wide grin + aura
    TENSE_FOCUS,     // Close neck-and-neck: fierce slanted eyes + focus lines
    PANIC_SWEAT,     // Losing: wide shaky eyes + comic blue sweat drop!
    SHOCKED_HIT,     // Direct face hit: >_< wince + jaw drop + impact stars
    SLAM_FURY,       // Card slam cut-in: blazing eyes + shouting mouth + anger vein!
    HAPPY_PET,       // Player petted head: ^_^ happy blush
    VICTORY_STAR,    // Bot won: triumphant sparkling eyes
    DEFEAT_KO,       // Bot lost: X_X dizzy defeated eyes
};

class BotMoodDirector {
public:
    void reset();

    // Recompute ongoing momentum (-100 = player crushes bot, +100 = bot crushes player)
    void evaluateMomentum(const PulseEngine& eng, uint32_t now_ms);

    // React to a concrete battle event (updates expression, speech, servos, RGB, SFX!)
    void onGameEvent(const GameEvent& ev, const PulseEngine& eng, uint32_t now_ms);
    void onHeadPet(uint32_t now_ms);
    void onNfcTap(const char* card_name, bool played, uint32_t now_ms);

    // Tick ongoing periodic heartbeat/taunt triggers
    void tick(const PulseEngine& eng, uint32_t now_ms);

    MangaExpr currentExpr(uint32_t now_ms) const;
    const char* moodBadge() const;
    const char* speechText(uint32_t now_ms) const;
    int momentum() const { return momentum_; } // -100..+100

private:
    void setBurst(MangaExpr expr, const char* line, uint32_t duration_ms, uint32_t now_ms);
    const char* pickLine(const char* const* list, int count);

    int momentum_ = 0; // + = bot winning, - = player winning
    MangaExpr ambient_expr_ = MangaExpr::IDLE_COOL;
    MangaExpr burst_expr_ = MangaExpr::IDLE_COOL;
    uint32_t burst_until_ms_ = 0;

    char speech_[96] = {};
    uint32_t speech_until_ms_ = 0;
    uint32_t last_heartbeat_ms_ = 0;
    uint32_t line_counter_ = 0;
};
