#pragma once

#include <cstdint>
#include <vector>
#include "card_db.hpp"
#include "player_profile.hpp"

constexpr int kBaseLifeMax = 30;
constexpr int kMaxSupplyCap = 10;
constexpr int kMaxBoardUnits = 6; // Clean fit on 480px & 320px screens
constexpr int kMaxHandSize = 8;

struct BoardUnit {
    uint16_t iid = 0;
    uint8_t card_id = 0;
    CardShell shell = CardShell::GREEN;
    int8_t durability = 1;
    int8_t max_durability = 1;
    int8_t atk_bonus = 0;
    int8_t temp_atk = 0;
    int8_t series_hp_bonus = 0;
    bool guard = false;
    bool sick = true;
    bool attacked = false;
    bool frozen = false;
    uint8_t attach_count = 0;
};

enum class GameEventType : uint8_t {
    NONE = 0,
    TURN_START,
    CARD_SLAMMED,
    UNIT_ATTACKED_UNIT,
    UNIT_ATTACKED_BASE,
    SPELL_CAST,
    UNIT_DESTROYED,
    CARD_DRAWN,
    ACTION_REJECTED,
    GAME_OVER,
};

struct GameEvent {
    GameEventType type = GameEventType::NONE;
    uint8_t actor_seat = 0;  // 0 = player, 1 = StackChan bot
    uint8_t card_id = 0;
    int8_t value = 0;        // Damage / heal / etc.
    bool dramatic = false;   // Trigger full manga cut-in!
    char text[64] = {};
};

struct BotAction {
    enum class Op : uint8_t { END_TURN = 0, PLAY_CARD, ATTACK_UNIT, ATTACK_BASE };
    Op op = Op::END_TURN;
    int hand_idx = -1;
    int from_slot = -1;
    int target_slot = -1;
};

class PulseEngine {
public:
    void startMatch(uint32_t seed, const PlayerProfile* player_prof = nullptr);

    // Queries
    int baseHp(int seat) const { return base_hp_[seat]; }
    int supply(int seat) const { return supply_[seat]; }
    int maxSupply(int seat) const { return max_supply_[seat]; }
    int currentSeat() const { return seat_; }
    int turnNumber() const { return turn_num_; }
    int winner() const { return winner_; } // -1 ongoing, 0 player, 1 bot, 2 draw
    bool isGameOver() const { return winner_ >= 0; }
    bool isAiflowArmed(int seat) const { return aiflow_armed_[seat]; }

    // hand(seat) stores packed bytes: unpackCardId(b) + unpackCardShell(b)
    const std::vector<uint8_t>& hand(int seat) const { return hand_[seat]; }
    uint8_t handCardId(int seat, int idx) const { return unpackCardId(hand_[seat][idx]); }
    CardShell handCardShell(int seat, int idx) const { return unpackCardShell(hand_[seat][idx]); }
    const std::vector<BoardUnit>& board(int seat) const { return board_[seat]; }
    const std::vector<uint8_t>& initialDeck(int seat) const { return initial_deck_[seat]; }
    int deckRemaining(int seat) const { return static_cast<int>(deck_[seat].size()); }

    int effectiveAttack(int seat, const BoardUnit& u) const;
    bool canUnitAttack(int seat, int slot) const;
    bool hasEnemyGuard(int seat) const;
    bool canAttackBase(int seat, int slot) const;
    bool canAttackEnemyUnit(int seat, int from_slot, int enemy_slot) const;
    bool canPlayCard(int seat, int hand_idx, const char** reason = nullptr) const;
    bool cardHasValidTargets(int seat, uint8_t card_id) const;

    // Actions (return true if committed, pushing events into event queue)
    bool playCard(int seat, int hand_idx, int target_slot = -1);
    bool attackUnit(int seat, int from_slot, int enemy_slot);
    bool attackBase(int seat, int from_slot);
    bool endTurn(int seat);

    // Bot AI (returns next single action so UI can animate step-by-step!)
    BotAction planNextBotAction() const;

    // Drain events emitted since last frame
    std::vector<GameEvent> drainEvents();

private:
    void buildDeck(int seat, uint32_t& rng, const PlayerProfile* prof = nullptr);
    void beginTurn(int seat);
    void drawCard(int seat);
    void applySeriesAdjacency(int seat);
    void cleanupDeaths();
    void checkWin();
    void pushEvent(const GameEvent& ev);

    int base_hp_[2] = { kBaseLifeMax, kBaseLifeMax };
    int supply_[2] = { 0, 0 };
    int max_supply_[2] = { 0, 0 };
    int fatigue_[2] = { 0, 0 };
    bool aiflow_armed_[2] = { false, false };

    std::vector<uint8_t> deck_[2];
    std::vector<uint8_t> initial_deck_[2];
    std::vector<uint8_t> hand_[2];
    std::vector<BoardUnit> board_[2];

    int seat_ = 0;
    int turn_num_ = 1;
    int winner_ = -1;
    uint16_t next_iid_ = 1;

    std::vector<GameEvent> events_;
};
