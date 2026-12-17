#include "bot_mood.hpp"
#include "audio_synth.hpp"
#include "i18n.hpp"
#include "stackchan_body.hpp"

#include <algorithm>
#include <cstdio>

namespace {

using i18n::TrText;

const TrText kTauntLines[] = {
    { "就这？我还没用力呢！",      "Is that all? Barely trying!",  "それだけ？まだ本気じゃないよ！" },
    { "哈哈哈！你的核心在发抖！",  "Haha! Your core is shaking!",  "ハハッ！コアが震えてるぞ！" },
    { "下回合送你回出厂设置！",    "Factory reset next turn!",     "次のターンで初期化してやる！" },
    { "这点电量也敢跟我打？",      "Low battery already?",         "その電力で僕に勝てるかな？" },
};

const TrText kTenseLines[] = {
    { "不错嘛…来真格的了！",       "Not bad... getting serious!",  "やるね…ここから本番だ！" },
    { "这一回合定胜负！",          "This turn decides it all!",    "このターンで勝負を決める！" },
    { "别眨眼，决胜脉冲！",        "Don't blink! Final pulse!",    "瞬き厳禁、決着のパルス！" },
    { "双方势均力敌，好紧张！",    "Neck and neck... tense!",      "互角の接戦…緊張する！" },
};

const TrText kPanicLines[] = {
    { "等一下！轻点打！",          "Wait! Go easy on me!",         "待って！お手柔らかに！" },
    { "糟了！电路要过载了！",      "Uh oh! Circuits overloading!", "ヤバい！回路が過負荷だ！" },
    { "救命！我的核心要炸了！",    "Help! My core is frying!",     "助けて！コアが限界だよ！" },
    { "别拍脸！求放过！",          "Not the face! Mercy!",         "顔はやめて！勘弁して！" },
};

const TrText kHitLines[] = {
    { "呜哇！！直击核心？！",      "Whoa!! Direct core hit?!",     "うわっ！！コアに直撃！？" },
    { "好痛！这一拍气场太强了！",  "Ouch! That hit hard!",         "痛っ！すごい衝撃だ！" },
    { "竟然打我脸！！",            "Right in my visor!!",          "よくも僕の顔を！！" },
};

const TrText kBotSlamLines[] = {
    { "接招吧！！",                "Take this!!",                  "くらえっ！！" },
    { "拍桌！全功率输出！！",      "Full power output!!",          "フルパワー出力！！" },
    { "看我这招必杀一击！！",      "Behold my signature move!!",   "僕のとっておきだ！！" },
};

const char* pickTr(const TrText* list, int count, uint32_t& counter) {
    return list[(counter++) % count].get();
}

} // namespace

void BotMoodDirector::reset() {
    momentum_ = 0;
    ambient_expr_ = MangaExpr::IDLE_COOL;
    burst_expr_ = MangaExpr::IDLE_COOL;
    burst_until_ms_ = 0;
    speech_[0] = '\0';
    speech_until_ms_ = 0;
    last_heartbeat_ms_ = 0;

    auto& body = StackChanBody::instance();
    body.setAmbientMood(BodyMotion::IDLE);
    body.setAmbientRgb(RgbEffect::IDLE_CYBER);
    body.playMotion(BodyMotion::CARD_PLAY_NOD);
}

const char* BotMoodDirector::pickLine(const char* const* list, int count) {
    return list[(line_counter_++) % count];
}

void BotMoodDirector::setBurst(MangaExpr expr, const char* line, uint32_t duration_ms, uint32_t now_ms) {
    burst_expr_ = expr;
    burst_until_ms_ = now_ms + duration_ms;
    if (line && line[0]) {
        snprintf(speech_, sizeof(speech_), "%s", line);
        speech_until_ms_ = now_ms + std::max<uint32_t>(duration_ms, 2200);
    }
}

void BotMoodDirector::evaluateMomentum(const PulseEngine& eng, uint32_t now_ms) {
    if (eng.isGameOver()) {
        if (eng.winner() == 1) {
            ambient_expr_ = MangaExpr::VICTORY_STAR;
            momentum_ = 100;
            StackChanBody::instance().setAmbientMood(BodyMotion::VICTORY_DANCE);
            StackChanBody::instance().setAmbientRgb(RgbEffect::VICTORY_RAINBOW);
        } else {
            ambient_expr_ = MangaExpr::DEFEAT_KO;
            momentum_ = -100;
            StackChanBody::instance().setAmbientMood(BodyMotion::DEFEAT_SLUMP);
            StackChanBody::instance().setAmbientRgb(RgbEffect::DEFEAT_DIM);
        }
        return;
    }

    int hp_diff = eng.baseHp(1) - eng.baseHp(0);
    int bot_board = 0, plr_board = 0;
    for (const auto& u : eng.board(1)) bot_board += eng.effectiveAttack(1, u) * 2 + u.durability + (u.guard ? 2 : 0);
    for (const auto& u : eng.board(0)) plr_board += eng.effectiveAttack(0, u) * 2 + u.durability + (u.guard ? 2 : 0);

    int raw = hp_diff * 4 + (bot_board - plr_board) * 3;
    momentum_ = std::clamp(raw, -100, 100);

    bool low_hp_clash = (eng.baseHp(0) <= 14 && eng.baseHp(1) <= 14);
    bool tight_game = (std::abs(momentum_) <= 16 && eng.turnNumber() >= 3) || low_hp_clash;

    auto& body = StackChanBody::instance();
    if (momentum_ >= 34) {
        ambient_expr_ = MangaExpr::DOMINATING;
        body.setAmbientMood(BodyMotion::SMUG_SWAY);
        body.setAmbientRgb(RgbEffect::TAUNT_GOLD);
    } else if (momentum_ >= 16) {
        ambient_expr_ = MangaExpr::SMUG_TAUNT;
        body.setAmbientMood(BodyMotion::SMUG_SWAY);
        body.setAmbientRgb(RgbEffect::TAUNT_GOLD);
    } else if (momentum_ <= -18 || eng.baseHp(1) <= 10) {
        ambient_expr_ = MangaExpr::PANIC_SWEAT;
        body.setAmbientMood(BodyMotion::PANIC_TREMBLE);
        body.setAmbientRgb(RgbEffect::PANIC_SIREN);
    } else if (tight_game) {
        ambient_expr_ = MangaExpr::TENSE_FOCUS;
        body.setAmbientMood(BodyMotion::TENSE_LEAN);
        body.setAmbientRgb(RgbEffect::TENSE_HEARTBEAT);
    } else {
        ambient_expr_ = MangaExpr::IDLE_COOL;
        body.setAmbientMood(BodyMotion::IDLE);
        body.setAmbientRgb(RgbEffect::IDLE_CYBER);
    }
    (void)now_ms;
}

void BotMoodDirector::onGameEvent(const GameEvent& ev, const PulseEngine& eng, uint32_t now_ms) {
    evaluateMomentum(eng, now_ms);
    auto& body = StackChanBody::instance();
    auto& sfx  = AudioSynth::instance();

    switch (ev.type) {
        case GameEventType::TURN_START:
            sfx.play(SfxId::TURN_START);
            if (ev.actor_seat == 1) {
                if (momentum_ >= 16) {
                    setBurst(MangaExpr::SMUG_TAUNT, pickTr(kTauntLines, 4, line_counter_), 1700, now_ms);
                    body.playMotion(BodyMotion::TAUNT_LAUGH);
                    sfx.play(SfxId::TAUNT_CHUCKLE);
                } else if (momentum_ <= -18 || eng.baseHp(1) <= 10) {
                    setBurst(MangaExpr::PANIC_SWEAT, pickTr(kPanicLines, 4, line_counter_), 1700, now_ms);
                    body.playMotion(BodyMotion::PANIC_TREMBLE);
                    sfx.play(SfxId::PANIC_GASP);
                } else if (ambient_expr_ == MangaExpr::TENSE_FOCUS) {
                    setBurst(MangaExpr::TENSE_FOCUS, pickTr(kTenseLines, 4, line_counter_), 1600, now_ms);
                }
            } else {
                body.playMotion(BodyMotion::IDLE);
            }
            break;

        case GameEventType::CARD_SLAMMED: {
            const auto& c = getCardDef(ev.card_id);
            sfx.play(SfxId::TABLE_SLAM);
            body.triggerRgbBurst(RgbEffect::SLAM_SHOCKWAVE, 650);
            if (ev.actor_seat == 1) {
                body.playMotion(ev.dramatic ? BodyMotion::SLAM_TABLE : BodyMotion::CARD_PLAY_NOD);
                setBurst(MangaExpr::SLAM_FURY,
                         ev.dramatic ? c.shout() : pickTr(kBotSlamLines, 3, line_counter_), 1300, now_ms);
            } else {
                if (c.cost >= 5 || c.effect == CardEffect::DAMAGE_ALL || c.effect == CardEffect::SEIZE) {
                    body.playMotion(BodyMotion::DIRECT_HIT);
                    setBurst(MangaExpr::PANIC_SWEAT,
                             tr("糟了！好强的气场！", "Whoa! Huge play!", "まずい！強いカードだ！"),
                             1400, now_ms);
                    sfx.play(SfxId::PANIC_GASP);
                } else if (momentum_ >= 20) {
                    body.playMotion(BodyMotion::TAUNT_LAUGH);
                    setBurst(MangaExpr::SMUG_TAUNT,
                             tr("就这？看我反击！", "My turn to counter!", "それだけ？反撃するよ！"),
                             1200, now_ms);
                } else {
                    body.playMotion(BodyMotion::CARD_PLAY_NOD);
                }
            }
            break;
        }

        case GameEventType::SPELL_CAST: {
            const auto& c = getCardDef(ev.card_id);
            switch (c.effect) {
                case CardEffect::DAMAGE:      sfx.play(SfxId::SPELL_BOLT); break;
                case CardEffect::DAMAGE_ALL:  sfx.play(SfxId::SPELL_STORM); break;
                case CardEffect::FREEZE:      sfx.play(SfxId::SPELL_FREEZE); break;
                case CardEffect::HEAL_BASE:   sfx.play(SfxId::SPELL_HEAL); break;
                case CardEffect::OVERCLOCK:
                case CardEffect::ARM_AIFLOW:  sfx.play(SfxId::SPELL_OVERCLOCK); break;
                case CardEffect::SEIZE:       sfx.play(SfxId::SPELL_SEIZE); break;
                default: break;
            }
            break;
        }

        case GameEventType::UNIT_ATTACKED_UNIT:
            sfx.play(SfxId::ATTACK_SLASH);
            body.triggerRgbBurst(RgbEffect::SLAM_SHOCKWAVE, 380);
            if (ev.actor_seat == 1) {
                body.playMotion(BodyMotion::CARD_PLAY_NOD);
            }
            break;

        case GameEventType::UNIT_ATTACKED_BASE:
            sfx.play(SfxId::DIRECT_FACE_HIT);
            if (ev.actor_seat == 0) {
                body.playMotion(BodyMotion::DIRECT_HIT);
                body.triggerRgbBurst(RgbEffect::HIT_STROBE, 750);
                setBurst(MangaExpr::SHOCKED_HIT, pickTr(kHitLines, 3, line_counter_), 1600, now_ms);
            } else {
                body.playMotion(BodyMotion::TAUNT_LAUGH);
                body.triggerRgbBurst(RgbEffect::TAUNT_GOLD, 800);
                setBurst(MangaExpr::DOMINATING, pickTr(kTauntLines, 4, line_counter_), 1600, now_ms);
                sfx.play(SfxId::TAUNT_CHUCKLE);
            }
            break;

        case GameEventType::GAME_OVER:
            if (ev.actor_seat == 1) {
                body.playMotion(BodyMotion::VICTORY_DANCE);
                body.triggerRgbBurst(RgbEffect::VICTORY_RAINBOW, 5000);
                setBurst(MangaExpr::VICTORY_STAR,
                         tr("大胜利！桌宠无敌！！", "Victory! StackChan rules!!", "大勝利！スタックチャン最強！！"),
                         6000, now_ms);
                sfx.play(SfxId::DEFEAT_TROMBONE);
            } else {
                body.playMotion(BodyMotion::DEFEAT_SLUMP);
                body.triggerRgbBurst(RgbEffect::DEFEAT_DIM, 5000);
                setBurst(MangaExpr::DEFEAT_KO,
                         tr("关机…蓝屏了…再来一局！", "BSOD... Rematch!!", "シャットダウン…もう一戦！"),
                         6000, now_ms);
                sfx.play(SfxId::VICTORY_FANFARE);
            }
            break;

        default:
            break;
    }
}

void BotMoodDirector::onHeadPet(uint32_t now_ms) {
    (void)now_ms;
}

void BotMoodDirector::onNfcTap(const char* card_name, bool played, uint32_t now_ms) {
    auto& body = StackChanBody::instance();
    AudioSynth::instance().play(SfxId::NFC_LOCKON);
    body.triggerRgbBurst(RgbEffect::NFC_RING, 700);
    if (played && card_name) {
        char buf[64];
        snprintf(buf, sizeof(buf), tr("刷卡：%s！", "NFC: %s!", "NFC：%s！"), card_name);
        setBurst(MangaExpr::SHOCKED_HIT, buf, 1400, now_ms);
    }
}

void BotMoodDirector::tick(const PulseEngine& eng, uint32_t now_ms) {
    if (eng.isGameOver()) return;
    if (ambient_expr_ == MangaExpr::TENSE_FOCUS && now_ms - last_heartbeat_ms_ >= 4500) {
        last_heartbeat_ms_ = now_ms;
        AudioSynth::instance().play(SfxId::HEARTBEAT);
    }
}

MangaExpr BotMoodDirector::currentExpr(uint32_t now_ms) const {
    if (now_ms < burst_until_ms_) return burst_expr_;
    return ambient_expr_;
}

const char* BotMoodDirector::moodBadge() const {
    switch (ambient_expr_) {
        case MangaExpr::DOMINATING:   return tr("暴走", "MAX",   "絶好調");
        case MangaExpr::SMUG_TAUNT:   return tr("嚣张", "SMUG",  "ドヤ顔");
        case MangaExpr::TENSE_FOCUS:  return tr("焦灼", "TENSE", "接戦");
        case MangaExpr::PANIC_SWEAT:  return tr("慌了", "PANIC", "ピンチ");
        case MangaExpr::VICTORY_STAR: return tr("大胜", "WIN",   "勝利");
        case MangaExpr::DEFEAT_KO:    return tr("关机", "K.O.",  "停止");
        default:                      return tr("待机", "READY", "待機");
    }
}

const char* BotMoodDirector::speechText(uint32_t now_ms) const {
    return (now_ms < speech_until_ms_) ? speech_ : "";
}
