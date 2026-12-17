#pragma once

#include <cstdint>
#include "i18n.hpp"

enum class CardKind : uint8_t {
    MAIN = 0,
    SPELL,
    ATTACHMENT,
};

enum class CardEffect : uint8_t {
    NONE = 0,
    PLAY_DRAW,
    PLAY_DAMAGE,
    PLAY_HEAL,
    DAMAGE,          // Single enemy unit damage
    DAMAGE_ALL,      // All enemy units damage
    FREEZE,          // Freeze enemy unit (+ optional draw)
    BOUNCE,          // Return enemy unit to hand
    EXECUTE,         // Destroy enemy unit with ATK >= threshold
    HEAL_BASE,       // Restore core HP (+ optional draw)
    OVERCLOCK,       // Friendly unit +ATK this turn
    DRAW_CARDS,      // Draw N cards
    ARM_AIFLOW,      // Next strike +2 ATK this turn
    SEIZE,           // Steal enemy unit!
    SUPPLY_BOOST,    // +1 temporary supply (0-cost token)
};

enum class CardSeries : uint8_t {
    NONE = 0,
    STAMP,
    ATOM,
    STICK,
    CORE,
    TACTIC,
    CHAIN,
};

struct CardDef {
    uint8_t id;           // 0..kCardCount-1
    const char* rid;      // Official PulseClash NFC RID (e.g. "H038", "H039f")
    const char* tpl_id;   // Template ID
    const char* name_zh;
    const char* name_en;
    const char* name_ja;
    const char* desc_zh;
    const char* desc_en;
    const char* desc_ja;
    const char* shout_zh;
    const char* shout_en;
    const char* shout_ja;
    CardKind kind;
    CardSeries series;
    uint8_t cost;
    uint8_t attack;
    uint8_t durability;
    bool guard;
    bool rush;
    uint8_t atk_bonus;
    bool grants_guard;
    CardEffect effect;
    uint8_t amount;
    bool bonus_draw;
    uint8_t art_idx;

    const char* name() const  { return tr(name_zh,  name_en,  name_ja); }
    const char* desc() const  { return tr(desc_zh,  desc_en,  desc_ja); }
    const char* shout() const { return tr(shout_zh, shout_en, shout_ja); }
};

constexpr int kCardCount = 32;
constexpr uint8_t kCardBatteryToken = 31;

const CardDef& getCardDef(uint8_t id);
int findCardByRidOrTpl(const char* rid_or_tpl);
bool cardNeedsEnemyTarget(const CardDef& c);
bool cardNeedsFriendlyTarget(const CardDef& c);
