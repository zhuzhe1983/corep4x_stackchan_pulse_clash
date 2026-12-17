#include "pulse_engine.hpp"
#include "i18n.hpp"

#include <algorithm>
#include <cstdio>

namespace {

uint32_t xorshift32(uint32_t& s) {
    if (s == 0) s = 0xCAFEBABEu;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

} // namespace

void PulseEngine::pushEvent(const GameEvent& ev) {
    if (events_.size() < 24) {
        events_.push_back(ev);
    }
}

std::vector<GameEvent> PulseEngine::drainEvents() {
    std::vector<GameEvent> out;
    out.swap(events_);
    return out;
}

void PulseEngine::buildDeck(int seat, uint32_t& rng, const PlayerProfile* prof) {
    std::vector<uint8_t> pool;

    if (seat == 0 && prof && prof->loaded && prof->deck_count >= 8) {
        // Use the player's own 12-card custom deck from their NFC PlayerProfile (2x each = 24 cards)
        for (int copy = 0; copy < 2; ++copy) {
            for (int i = 0; i < prof->deck_count; ++i) {
                uint8_t col_idx = prof->deck[i];
                if (col_idx < prof->collection_count) {
                    pool.push_back(prof->collection[col_idx]);
                }
            }
        }
    } else {
        // Balanced 28-card PulseClash tactical-v1 deck with mixed Green/Blue/Purple/Red hardware shells
        static const uint8_t kBasePool[] = {
            0, 1, 2, 3, 4, 5, 6, 7,
            8, 9, 10, 11, 12, 13, 14,
            15, 16, 17,
            18, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
            28, 29, 30
        };
        pool.reserve(sizeof(kBasePool));
        for (size_t i = 0; i < sizeof(kBasePool); ++i) {
            uint32_t r = xorshift32(rng) % 100u;
            CardShell sh = (r < 6u) ? CardShell::RED :
                           (r < 20u) ? CardShell::PURPLE :
                           (r < 48u) ? CardShell::BLUE : CardShell::GREEN;
            pool.push_back(packCardByte(kBasePool[i], sh));
        }
    }

    // Shuffle
    for (int i = static_cast<int>(pool.size()) - 1; i > 0; --i) {
        int j = static_cast<int>(xorshift32(rng) % static_cast<uint32_t>(i + 1));
        std::swap(pool[i], pool[j]);
    }
    // Guarantee at least 2 cheap (cost <= 2) mains in top 4 so early turns are always action-packed!
    auto isCheapMain = [](uint8_t packed) {
        const auto& c = getCardDef(unpackCardId(packed));
        return c.kind == CardKind::MAIN && c.cost <= 2;
    };
    int cheap_in_top = 0;
    for (int i = 0; i < std::min<int>(4, pool.size()); ++i) if (isCheapMain(pool[i])) cheap_in_top++;
    for (int i = 4; i < static_cast<int>(pool.size()) && cheap_in_top < 2; ++i) {
        if (isCheapMain(pool[i])) {
            for (int k = 0; k < 4; ++k) {
                if (!isCheapMain(pool[k])) {
                    std::swap(pool[k], pool[i]);
                    cheap_in_top++;
                    break;
                }
            }
        }
    }
    deck_[seat] = std::move(pool);
    initial_deck_[seat] = deck_[seat];
}

void PulseEngine::startMatch(uint32_t seed, const PlayerProfile* player_prof) {
    events_.clear();
    base_hp_[0] = base_hp_[1] = kBaseLifeMax;
    supply_[0] = supply_[1] = 0;
    max_supply_[0] = max_supply_[1] = 0;
    fatigue_[0] = fatigue_[1] = 0;
    aiflow_armed_[0] = aiflow_armed_[1] = false;
    hand_[0].clear();
    hand_[1].clear();
    board_[0].clear();
    board_[1].clear();
    seat_ = 0;
    turn_num_ = 0;
    winner_ = -1;
    next_iid_ = 1;

    uint32_t rng = seed ? seed : 0x57AC4C4Au;
    buildDeck(0, rng, player_prof);
    buildDeck(1, rng, nullptr);

    // Opening hands: first player 3, second player 4 + 备用电池
    for (int i = 0; i < 3; ++i) drawCard(0);
    for (int i = 0; i < 4; ++i) drawCard(1);
    hand_[1].push_back(packCardByte(kCardBatteryToken, CardShell::GREEN));
    events_.clear(); // Don't spam draw events before turn 1

    beginTurn(0);
}

void PulseEngine::beginTurn(int seat) {
    seat_ = seat;
    if (seat == 0) turn_num_++;
    aiflow_armed_[seat] = false;

    for (auto& u : board_[seat]) {
        u.sick = false;
        u.attacked = false;
        u.temp_atk = 0;
    }

    if (max_supply_[seat] < kMaxSupplyCap) {
        max_supply_[seat]++;
    }
    supply_[seat] = max_supply_[seat];

    // First player skips turn 1 draw; everyone else draws 1
    if (!(seat == 0 && turn_num_ == 1)) {
        drawCard(seat);
    }

    GameEvent ev;
    ev.type = GameEventType::TURN_START;
    ev.actor_seat = static_cast<uint8_t>(seat);
    ev.value = static_cast<int8_t>(turn_num_);
    snprintf(ev.text, sizeof(ev.text), "%s",
             seat == 0 ? tr("你的回合", "Your Turn", "自分のターン")
                       : tr("对手回合", "Rival Turn", "相手のターン"));
    pushEvent(ev);
}

void PulseEngine::drawCard(int seat) {
    if (!deck_[seat].empty()) {
        uint8_t packed = deck_[seat].front();
        deck_[seat].erase(deck_[seat].begin());
        if (static_cast<int>(hand_[seat].size()) < kMaxHandSize) {
            hand_[seat].push_back(packed);
            GameEvent ev;
            ev.type = GameEventType::CARD_DRAWN;
            ev.actor_seat = static_cast<uint8_t>(seat);
            ev.card_id = unpackCardId(packed);
            pushEvent(ev);
        }
    } else {
        fatigue_[seat]++;
        base_hp_[seat] = std::max(0, base_hp_[seat] - fatigue_[seat]);
        checkWin();
    }
}

int PulseEngine::effectiveAttack(int seat, const BoardUnit& u) const {
    const auto& c = getCardDef(u.card_id);
    int atk = c.attack + u.atk_bonus + u.temp_atk;
    if (atk > 0 && aiflow_armed_[seat]) atk += 2;
    return std::max(0, atk);
}

bool PulseEngine::hasEnemyGuard(int seat) const {
    int opp = 1 - seat;
    for (const auto& u : board_[opp]) {
        if (u.guard && u.durability > 0) return true;
    }
    return false;
}

bool PulseEngine::canUnitAttack(int seat, int slot) const {
    if (isGameOver() || seat != seat_) return false;
    if (slot < 0 || slot >= static_cast<int>(board_[seat].size())) return false;
    const auto& u = board_[seat][slot];
    return !u.sick && !u.attacked && !u.frozen && effectiveAttack(seat, u) > 0;
}

bool PulseEngine::canAttackBase(int seat, int slot) const {
    if (!canUnitAttack(seat, slot)) return false;
    return !hasEnemyGuard(seat);
}

bool PulseEngine::canAttackEnemyUnit(int seat, int from_slot, int enemy_slot) const {
    if (!canUnitAttack(seat, from_slot)) return false;
    int opp = 1 - seat;
    if (enemy_slot < 0 || enemy_slot >= static_cast<int>(board_[opp].size())) return false;
    if (hasEnemyGuard(seat) && !board_[opp][enemy_slot].guard) return false;
    return true;
}

bool PulseEngine::cardHasValidTargets(int seat, uint8_t card_id) const {
    const auto& c = getCardDef(card_id);
    int opp = 1 - seat;
    if (c.kind == CardKind::MAIN) return true; // PLAY_DAMAGE works even if enemy board is empty
    if (c.kind == CardKind::ATTACHMENT) return !board_[seat].empty();
    if (c.kind == CardKind::SPELL) {
        switch (c.effect) {
            case CardEffect::DAMAGE:
            case CardEffect::BOUNCE:
                return !board_[opp].empty();
            case CardEffect::SEIZE:
                return !board_[opp].empty() && static_cast<int>(board_[seat].size()) < kMaxBoardUnits;
            case CardEffect::FREEZE:
                for (const auto& u : board_[opp]) if (!u.frozen) return true;
                return false;
            case CardEffect::EXECUTE:
                for (const auto& u : board_[opp]) if (effectiveAttack(opp, u) >= c.amount) return true;
                return false;
            case CardEffect::OVERCLOCK:
                return !board_[seat].empty();
            default:
                return true;
        }
    }
    return true;
}

bool PulseEngine::canPlayCard(int seat, int hand_idx, const char** reason) const {
    auto reject = [&](const char* msg) {
        if (reason) *reason = msg;
        return false;
    };
    if (isGameOver() || seat != seat_) return reject(tr("对手回合", "Rival turn", "相手ターン"));
    if (hand_idx < 0 || hand_idx >= static_cast<int>(hand_[seat].size())) return reject(tr("无手牌", "No card", "手札なし"));
    const auto& c = getCardDef(unpackCardId(hand_[seat][hand_idx]));
    if (supply_[seat] < c.cost) return reject(tr("能量不足", "Low energy", "エナジー不足"));
    if (c.kind == CardKind::MAIN && static_cast<int>(board_[seat].size()) >= kMaxBoardUnits) {
        return reject(tr("战场已满", "Board full", "盤面が満杯"));
    }
    if (!cardHasValidTargets(seat, c.id)) {
        return reject(tr("无可用目标", "No valid target", "対象なし"));
    }
    return true;
}

void PulseEngine::applySeriesAdjacency(int seat) {
    auto& row = board_[seat];
    int n = static_cast<int>(row.size());
    for (int i = 0; i < n; ++i) {
        CardSeries s = getCardDef(row[i].card_id).series;
        bool same_neighbor = false;
        if (s != CardSeries::NONE && s != CardSeries::TACTIC) {
            if (i > 0 && getCardDef(row[i - 1].card_id).series == s) same_neighbor = true;
            if (i + 1 < n && getCardDef(row[i + 1].card_id).series == s) same_neighbor = true;
        }
        int new_bonus = same_neighbor ? 1 : 0;
        int diff = new_bonus - row[i].series_hp_bonus;
        if (diff != 0) {
            row[i].series_hp_bonus = static_cast<int8_t>(new_bonus);
            row[i].max_durability = static_cast<int8_t>(row[i].max_durability + diff);
            row[i].durability = static_cast<int8_t>(std::max<int>(1, row[i].durability + diff));
        }
    }
}

bool PulseEngine::playCard(int seat, int hand_idx, int target_slot) {
    const char* err = nullptr;
    if (!canPlayCard(seat, hand_idx, &err)) {
        GameEvent ev;
        ev.type = GameEventType::ACTION_REJECTED;
        ev.actor_seat = static_cast<uint8_t>(seat);
        snprintf(ev.text, sizeof(ev.text), "%s", err ? err : tr("能量不足", "Low energy", "エナジー不足"));
        pushEvent(ev);
        return false;
    }

    uint8_t packed = hand_[seat][hand_idx];
    uint8_t cid = unpackCardId(packed);
    CardShell sh = unpackCardShell(packed);
    const auto& c = getCardDef(cid);
    int opp = 1 - seat;

    // Validate explicit target when required
    if (c.kind == CardKind::ATTACHMENT) {
        if (target_slot < 0 || target_slot >= static_cast<int>(board_[seat].size())) return false;
    } else if (c.kind == CardKind::SPELL) {
        if (c.effect == CardEffect::OVERCLOCK) {
            if (target_slot < 0 || target_slot >= static_cast<int>(board_[seat].size())) return false;
        } else if (c.effect == CardEffect::DAMAGE || c.effect == CardEffect::FREEZE ||
                   c.effect == CardEffect::BOUNCE || c.effect == CardEffect::EXECUTE ||
                   c.effect == CardEffect::SEIZE) {
            if (target_slot < 0 || target_slot >= static_cast<int>(board_[opp].size())) return false;
            if (c.effect == CardEffect::EXECUTE && effectiveAttack(opp, board_[opp][target_slot]) < c.amount) {
                return false;
            }
        }
    }

    // Pay supply & remove from hand
    supply_[seat] -= c.cost;
    hand_[seat].erase(hand_[seat].begin() + hand_idx);

    // Emit dramatic SLAM event!
    GameEvent slam;
    slam.type = GameEventType::CARD_SLAMMED;
    slam.actor_seat = static_cast<uint8_t>(seat);
    slam.card_id = cid;
    slam.dramatic = (c.cost >= 3 || c.kind == CardKind::SPELL || c.rush || c.guard);
    snprintf(slam.text, sizeof(slam.text), "%s", c.shout());
    pushEvent(slam);

    if (c.kind == CardKind::MAIN) {
        BoardUnit u;
        u.iid = next_iid_++;
        u.card_id = cid;
        u.shell = sh;
        u.atk_bonus = static_cast<int8_t>(shellAtkBonus(sh));
        int hp = c.durability + shellHpBonus(sh);
        u.durability = static_cast<int8_t>(hp);
        u.max_durability = static_cast<int8_t>(hp);
        u.guard = c.guard;
        u.sick = !c.rush;
        board_[seat].push_back(u);
        applySeriesAdjacency(seat);

        if (c.effect == CardEffect::PLAY_DRAW) {
            drawCard(seat);
        } else if (c.effect == CardEffect::PLAY_HEAL) {
            base_hp_[seat] = std::min(kBaseLifeMax, base_hp_[seat] + c.amount);
        } else if (c.effect == CardEffect::PLAY_DAMAGE && !board_[opp].empty()) {
            int t = (target_slot >= 0 && target_slot < static_cast<int>(board_[opp].size())) ? target_slot : 0;
            board_[opp][t].durability = static_cast<int8_t>(std::max(0, board_[opp][t].durability - c.amount));
        }
    } else if (c.kind == CardKind::ATTACHMENT) {
        auto& host = board_[seat][target_slot];
        host.atk_bonus = static_cast<int8_t>(host.atk_bonus + c.atk_bonus);
        if (c.grants_guard) host.guard = true;
        host.attach_count++;
    } else {
        // Spell resolution
        GameEvent sev;
        sev.type = GameEventType::SPELL_CAST;
        sev.actor_seat = static_cast<uint8_t>(seat);
        sev.card_id = cid;
        sev.dramatic = true;

        switch (c.effect) {
            case CardEffect::SUPPLY_BOOST:
                supply_[seat] = std::min(kMaxSupplyCap + 1, supply_[seat] + c.amount);
                sev.value = static_cast<int8_t>(c.amount);
                break;
            case CardEffect::DAMAGE:
                board_[opp][target_slot].durability =
                    static_cast<int8_t>(std::max(0, board_[opp][target_slot].durability - c.amount));
                sev.value = static_cast<int8_t>(c.amount);
                break;
            case CardEffect::DAMAGE_ALL:
                for (auto& u : board_[opp]) {
                    u.durability = static_cast<int8_t>(std::max(0, u.durability - c.amount));
                }
                sev.value = static_cast<int8_t>(c.amount);
                break;
            case CardEffect::FREEZE:
                board_[opp][target_slot].frozen = true;
                if (c.bonus_draw) drawCard(seat);
                break;
            case CardEffect::BOUNCE: {
                uint8_t bounced_packed = packCardByte(board_[opp][target_slot].card_id, board_[opp][target_slot].shell);
                board_[opp].erase(board_[opp].begin() + target_slot);
                applySeriesAdjacency(opp);
                if (static_cast<int>(hand_[opp].size()) < kMaxHandSize) {
                    hand_[opp].push_back(bounced_packed);
                }
                break;
            }
            case CardEffect::EXECUTE:
                board_[opp][target_slot].durability = 0;
                break;
            case CardEffect::HEAL_BASE:
                base_hp_[seat] = std::min(kBaseLifeMax, base_hp_[seat] + c.amount);
                sev.value = static_cast<int8_t>(c.amount);
                if (c.bonus_draw) drawCard(seat);
                break;
            case CardEffect::OVERCLOCK:
                board_[seat][target_slot].temp_atk =
                    static_cast<int8_t>(board_[seat][target_slot].temp_atk + c.amount);
                sev.value = static_cast<int8_t>(c.amount);
                break;
            case CardEffect::DRAW_CARDS:
                for (int i = 0; i < c.amount; ++i) drawCard(seat);
                break;
            case CardEffect::ARM_AIFLOW:
                aiflow_armed_[seat] = true;
                break;
            case CardEffect::SEIZE: {
                BoardUnit stolen = board_[opp][target_slot];
                board_[opp].erase(board_[opp].begin() + target_slot);
                stolen.sick = true;
                stolen.attacked = false;
                board_[seat].push_back(stolen);
                applySeriesAdjacency(opp);
                applySeriesAdjacency(seat);
                break;
            }
            default:
                break;
        }
        pushEvent(sev);
    }

    cleanupDeaths();
    checkWin();
    return true;
}

bool PulseEngine::attackUnit(int seat, int from_slot, int enemy_slot) {
    if (!canAttackEnemyUnit(seat, from_slot, enemy_slot)) {
        GameEvent ev;
        ev.type = GameEventType::ACTION_REJECTED;
        ev.actor_seat = static_cast<uint8_t>(seat);
        snprintf(ev.text, sizeof(ev.text), "%s",
                 hasEnemyGuard(seat) ? tr("只能先打护卫", "Attack Guard first", "ガードを先に攻撃")
                                     : tr("刚上场不能攻击", "Ready next turn", "次ターン攻撃可"));
        pushEvent(ev);
        return false;
    }

    int opp = 1 - seat;
    auto& atk_u = board_[seat][from_slot];
    auto& def_u = board_[opp][enemy_slot];
    int atk_dmg = effectiveAttack(seat, atk_u);
    int def_dmg = effectiveAttack(opp, def_u);
    aiflow_armed_[seat] = false;
    atk_u.attacked = true;

    def_u.durability = static_cast<int8_t>(std::max(0, def_u.durability - atk_dmg));
    atk_u.durability = static_cast<int8_t>(std::max(0, atk_u.durability - def_dmg));

    GameEvent ev;
    ev.type = GameEventType::UNIT_ATTACKED_UNIT;
    ev.actor_seat = static_cast<uint8_t>(seat);
    ev.card_id = atk_u.card_id;
    ev.value = static_cast<int8_t>(atk_dmg);
    ev.dramatic = (atk_dmg >= 4);
    snprintf(ev.text, sizeof(ev.text), "%s ATK %d!", getCardDef(atk_u.card_id).name(), atk_dmg);
    pushEvent(ev);

    cleanupDeaths();
    checkWin();
    return true;
}

bool PulseEngine::attackBase(int seat, int from_slot) {
    if (!canAttackBase(seat, from_slot)) {
        GameEvent ev;
        ev.type = GameEventType::ACTION_REJECTED;
        ev.actor_seat = static_cast<uint8_t>(seat);
        snprintf(ev.text, sizeof(ev.text), "%s",
                 hasEnemyGuard(seat) ? tr("只能先打护卫", "Attack Guard first", "ガードを先に攻撃")
                                     : tr("刚上场不能攻击", "Ready next turn", "次ターン攻撃可"));
        pushEvent(ev);
        return false;
    }

    int opp = 1 - seat;
    auto& atk_u = board_[seat][from_slot];
    int dmg = effectiveAttack(seat, atk_u);
    aiflow_armed_[seat] = false;
    atk_u.attacked = true;
    base_hp_[opp] = std::max(0, base_hp_[opp] - dmg);

    GameEvent ev;
    ev.type = GameEventType::UNIT_ATTACKED_BASE;
    ev.actor_seat = static_cast<uint8_t>(seat);
    ev.card_id = atk_u.card_id;
    ev.value = static_cast<int8_t>(dmg);
    ev.dramatic = true;
    snprintf(ev.text, sizeof(ev.text), tr("直击核心 -%d!!", "Core Hit -%d!!", "コア直撃 -%d!!"), dmg);
    pushEvent(ev);

    checkWin();
    return true;
}

bool PulseEngine::endTurn(int seat) {
    if (isGameOver() || seat != seat_) return false;
    for (auto& u : board_[seat]) {
        u.temp_atk = 0;
        u.attacked = false;
        u.frozen = false; // Unfreeze after skipping own turn
    }
    supply_[seat] = 0;
    aiflow_armed_[seat] = false;
    beginTurn(1 - seat);
    return true;
}

void PulseEngine::cleanupDeaths() {
    for (int s = 0; s < 2; ++s) {
        auto& row = board_[s];
        bool removed = false;
        for (int i = static_cast<int>(row.size()) - 1; i >= 0; --i) {
            if (row[i].durability <= 0) {
                GameEvent ev;
                ev.type = GameEventType::UNIT_DESTROYED;
                ev.actor_seat = static_cast<uint8_t>(s);
                ev.card_id = row[i].card_id;
                pushEvent(ev);
                row.erase(row.begin() + i);
                removed = true;
            }
        }
        if (removed) applySeriesAdjacency(s);
    }
}

void PulseEngine::checkWin() {
    if (winner_ >= 0) return;
    bool d0 = base_hp_[0] <= 0;
    bool d1 = base_hp_[1] <= 0;
    if (!d0 && !d1) return;
    winner_ = (d0 && d1) ? 2 : (d0 ? 1 : 0);

    GameEvent ev;
    ev.type = GameEventType::GAME_OVER;
    ev.actor_seat = static_cast<uint8_t>(winner_);
    ev.dramatic = true;
    snprintf(ev.text, sizeof(ev.text), "%s",
             winner_ == 0 ? tr("胜利!!", "WIN!!", "勝利!!")
                          : (winner_ == 1 ? tr("失败!!", "LOSE!!", "敗北!!")
                                          : tr("平局", "DRAW", "引分")));
    pushEvent(ev);
}

BotAction PulseEngine::planNextBotAction() const {
    BotAction best;
    if (isGameOver() || seat_ != 1) return best;

    const int me = 1;
    const int opp = 0;
    float best_score = 0.0f;

    // Total incoming player danger & bot ready face damage
    int opp_danger = 0;
    for (const auto& u : board_[opp]) {
        if (!u.frozen) opp_danger += effectiveAttack(opp, u);
    }
    int my_ready_dmg = 0;
    for (int i = 0; i < static_cast<int>(board_[me].size()); ++i) {
        if (canUnitAttack(me, i)) my_ready_dmg += effectiveAttack(me, board_[me][i]);
    }
    bool opp_has_guard = hasEnemyGuard(me);

    // 1. Evaluate playable cards in hand
    for (int h = 0; h < static_cast<int>(hand_[me].size()); ++h) {
        if (!canPlayCard(me, h)) continue;
        const auto& c = getCardDef(unpackCardId(hand_[me][h]));
        auto consider = [&](float sc, int target) {
            sc -= c.cost * 0.15f;
            if (sc > best_score) {
                best_score = sc;
                best.op = BotAction::Op::PLAY_CARD;
                best.hand_idx = h;
                best.target_slot = target;
            }
        };

        if (c.kind == CardKind::MAIN) {
            int tgt = -1;
            float sc = 12.0f + c.cost * 1.4f + (c.attack + c.durability) * 0.9f;
            if (c.guard && opp_danger >= base_hp_[me] / 2) sc += 18.0f;
            if (c.rush) sc += 5.0f;
            if (c.effect == CardEffect::PLAY_DAMAGE && !board_[opp].empty()) {
                int best_t = 0;
                int best_t_sc = -999;
                for (int e = 0; e < static_cast<int>(board_[opp].size()); ++e) {
                    const auto& eu = board_[opp][e];
                    int s = (eu.durability <= c.amount ? 25 : 5) + effectiveAttack(opp, eu) * 2;
                    if (s > best_t_sc) { best_t_sc = s; best_t = e; }
                }
                tgt = best_t;
                sc += 8.0f;
            }
            consider(sc, tgt);
        } else if (c.kind == CardKind::ATTACHMENT) {
            for (int f = 0; f < static_cast<int>(board_[me].size()); ++f) {
                if (c.grants_guard && board_[me][f].guard) continue;
                float sc = 9.0f + c.atk_bonus * 4.0f + (canUnitAttack(me, f) ? 5.0f : 0.0f);
                if (c.grants_guard && opp_danger >= 6) sc += 14.0f;
                consider(sc, f);
            }
        } else {
            switch (c.effect) {
                case CardEffect::SUPPLY_BOOST:
                    // Play battery if it unlocks a card in hand!
                    for (int k = 0; k < static_cast<int>(hand_[me].size()); ++k) {
                        if (k != h && getCardDef(unpackCardId(hand_[me][k])).cost == supply_[me] + 1) {
                            consider(36.0f, -1);
                            break;
                        }
                    }
                    break;
                case CardEffect::DAMAGE:
                    for (int e = 0; e < static_cast<int>(board_[opp].size()); ++e) {
                        const auto& eu = board_[opp][e];
                        int ea = effectiveAttack(opp, eu);
                        float sc = 11.0f + std::min<int>(c.amount, eu.durability) * 2.0f
                                 + (eu.durability <= c.amount ? 18.0f + ea * 2.0f : 0.0f);
                        consider(sc, e);
                    }
                    break;
                case CardEffect::DAMAGE_ALL:
                    if (board_[opp].size() >= 2) {
                        float sc = 14.0f;
                        for (const auto& eu : board_[opp]) {
                            sc += std::min<int>(c.amount, eu.durability) * 3.0f +
                                  (eu.durability <= c.amount ? 10.0f : 0.0f);
                        }
                        consider(sc, -1);
                    }
                    break;
                case CardEffect::EXECUTE:
                    for (int e = 0; e < static_cast<int>(board_[opp].size()); ++e) {
                        int ea = effectiveAttack(opp, board_[opp][e]);
                        if (ea >= c.amount) consider(32.0f + ea * 3.0f, e);
                    }
                    break;
                case CardEffect::SEIZE:
                    for (int e = 0; e < static_cast<int>(board_[opp].size()); ++e) {
                        const auto& eu = board_[opp][e];
                        consider(24.0f + (effectiveAttack(opp, eu) + eu.durability) * 2.5f, e);
                    }
                    break;
                case CardEffect::FREEZE:
                    for (int e = 0; e < static_cast<int>(board_[opp].size()); ++e) {
                        const auto& eu = board_[opp][e];
                        if (!eu.frozen && effectiveAttack(opp, eu) >= 2) {
                            consider(12.0f + effectiveAttack(opp, eu) * 2.5f, e);
                        }
                    }
                    break;
                case CardEffect::BOUNCE:
                    for (int e = 0; e < static_cast<int>(board_[opp].size()); ++e) {
                        const auto& eu = board_[opp][e];
                        float sc = 12.0f + getCardDef(eu.card_id).cost * 2.5f +
                                   (eu.guard && !board_[me].empty() ? 16.0f : 0.0f);
                        consider(sc, e);
                    }
                    break;
                case CardEffect::HEAL_BASE:
                    if (base_hp_[me] <= kBaseLifeMax - 4) {
                        consider(base_hp_[me] <= 12 ? 34.0f : 14.0f, -1);
                    }
                    break;
                case CardEffect::OVERCLOCK:
                    for (int f = 0; f < static_cast<int>(board_[me].size()); ++f) {
                        if (canUnitAttack(me, f)) {
                            float sc = (!opp_has_guard && my_ready_dmg + c.amount >= base_hp_[opp]) ? 95.0f : 17.0f;
                            consider(sc, f);
                        }
                    }
                    break;
                case CardEffect::ARM_AIFLOW:
                    if (!aiflow_armed_[me] && my_ready_dmg > 0) {
                        consider((!opp_has_guard && my_ready_dmg + 2 >= base_hp_[opp]) ? 95.0f : 15.0f, -1);
                    }
                    break;
                case CardEffect::DRAW_CARDS:
                    if (hand_[me].size() <= 5) consider(hand_[me].size() <= 2 ? 24.0f : 11.0f, -1);
                    break;
                default:
                    break;
            }
        }
    }

    // 2. Evaluate unit attacks
    for (int f = 0; f < static_cast<int>(board_[me].size()); ++f) {
        if (!canUnitAttack(me, f)) continue;
        const auto& u = board_[me][f];
        int my_atk = effectiveAttack(me, u);

        if (canAttackBase(me, f)) {
            float sc = (my_ready_dmg >= base_hp_[opp]) ? 160.0f : (10.0f + my_atk * 1.4f);
            if (sc > best_score) {
                best_score = sc;
                best.op = BotAction::Op::ATTACK_BASE;
                best.from_slot = f;
                best.target_slot = -1;
            }
        }

        for (int e = 0; e < static_cast<int>(board_[opp].size()); ++e) {
            if (!canAttackEnemyUnit(me, f, e)) continue;
            const auto& eu = board_[opp][e];
            int ea = effectiveAttack(opp, eu);
            bool kills = my_atk >= eu.durability;
            bool survives = u.durability > ea;
            float sc = 8.0f + (kills ? 16.0f + ea * 2.0f : 0.0f) +
                       (survives ? 8.0f : -my_atk * 1.2f) +
                       (eu.guard ? 9.0f : 0.0f) +
                       (opp_danger >= base_hp_[me] && kills ? 22.0f : 0.0f);
            if ((kills || survives || eu.guard) && sc > best_score) {
                best_score = sc;
                best.op = BotAction::Op::ATTACK_UNIT;
                best.from_slot = f;
                best.target_slot = e;
            }
        }
    }

    return best;
}
