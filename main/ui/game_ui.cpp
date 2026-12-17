#include "game_ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "esp_heap_caps.h"
#include "app_settings.hpp"
#include "assets_gen.hpp"
#include "audio_synth.hpp"
#include "card_db.hpp"
#include "i18n.hpp"
#include "manga_face.hpp"
#include "stackchan_body.hpp"
#include "vector_art.hpp"

namespace {

uint16_t shellColor(CardShell s) {
    switch (s) {
        case CardShell::GREEN:  return Colors::kShellGreen;
        case CardShell::BLUE:   return Colors::kShellBlue;
        case CardShell::PURPLE: return Colors::kShellPurple;
        case CardShell::RED:    return Colors::kShellRed;
    }
    return Colors::kShellGreen;
}

uint16_t kindBgColor(CardKind k) {
    switch (k) {
        case CardKind::MAIN:       return Colors::kCardBgMain;
        case CardKind::ATTACHMENT: return Colors::kCardBgAttach;
        case CardKind::SPELL:      return Colors::kCardBgSpell;
    }
    return Colors::kCardBgMain;
}

// Compute exact byte size of PlayerProfile NDEF TLV on NTAG215
int estimateProfileNdefBytes(const PlayerProfile& p) {
    char tmp[240];
    int n = encodePlayerNdefJson(p, tmp, sizeof(tmp));
    if (n <= 0) return 188;
    int total = 2 + 3 + 33 + n + 1; // TLV(2) + NDEF hdr(3) + MIME(33) + json + 0xFE
    return ((total + 3) / 4) * 4;
}

const char* namePreset(int i) {
    static const i18n::TrText kPresets[4] = {
        { "M5极客",  "M5GEEK",  "M5ギーク" },
        { "脉冲王",  "PULSER",  "パルス王" },
        { "硬件侠",  "MAKER",   "メカ師" },
        { "STACKER", "STACKER", "STACKER" },
    };
    return kPresets[std::clamp(i, 0, 3)].get();
}

Rect titleGearBtn(const UiLayout& L) {
    return L.compact ? Rect{ L.w - 46, 6, 40, 24 } : Rect{ L.w - 66, 10, 54, 38 };
}

Rect titleLangBtn(const UiLayout& L) {
    return L.compact ? Rect{ L.w - 116, 6, 64, 24 } : Rect{ L.w - 160, 10, 86, 38 };
}

struct SettingsGeom {
    int pw, ph, px, py;
    int pad_x, row_h, gap;
    int bright_lbl_y;
    int row_aud_y, row_srv_y, row_tmr_y, row_lang_y;
    int lv_x, lv_w, sm_w, tmr_x, tmr_w, lang_x, lang_w;
    Rect modal_box, close_btn, bright_track;
    Rect aud_toggle, srv_toggle;
    Rect btn_back, btn_save;

    static SettingsGeom make(const UiLayout& L) {
        SettingsGeom G = {};
        const bool c = L.compact;
        G.pw    = c ? 308 : 440;
        G.ph    = c ? 232 : 420;
        G.px    = (L.w - G.pw) / 2;
        G.py    = (L.h - G.ph) / 2;
        G.pad_x = c ? 10 : 20;
        G.row_h = c ? 24 : 44;
        G.gap   = c ? 4 : 6;

        G.modal_box = { G.px, G.py, G.pw, G.ph };
        G.close_btn = c ? Rect{ G.px + G.pw - 34, G.py + 3, 28, 20 }
                        : Rect{ G.px + G.pw - 52, G.py + 8, 42, 34 };

        G.bright_lbl_y = c ? (G.py + 29) : (G.py + 54);
        G.bright_track = c ? Rect{ G.px + G.pad_x, G.py + 46, G.pw - G.pad_x * 2, 16 }
                           : Rect{ G.px + G.pad_x, G.py + 80, G.pw - G.pad_x * 2, 28 };

        G.row_aud_y  = c ? (G.py + 68)  : (G.py + 120);
        G.row_srv_y  = c ? (G.py + 97)  : (G.py + 174);
        G.row_tmr_y  = c ? (G.py + 126) : (G.py + 228);
        G.row_lang_y = c ? (G.py + 155) : (G.py + 282);

        G.aud_toggle = c ? Rect{ G.px + 76,  G.row_aud_y, 54, G.row_h }
                         : Rect{ G.px + 120, G.row_aud_y, 84, G.row_h };
        G.srv_toggle = c ? Rect{ G.px + 76,  G.row_srv_y, 54, G.row_h }
                         : Rect{ G.px + 120, G.row_srv_y, 84, G.row_h };

        const int right_edge = G.px + G.pw - G.pad_x;
        G.lv_x   = G.aud_toggle.x + G.aud_toggle.w + (c ? 6 : 8);
        G.lv_w   = (right_edge - G.lv_x - G.gap * 2) / 3;
        G.sm_w   = (right_edge - G.lv_x - G.gap) / 2;

        G.tmr_x  = c ? (G.px + 108) : (G.px + 152);
        G.tmr_w  = (right_edge - G.tmr_x - G.gap * 2) / 3;

        G.lang_x = c ? (G.px + 76) : (G.px + 120);
        G.lang_w = (right_edge - G.lang_x - G.gap * 2) / 3;

        const int b_y   = c ? (G.py + 188) : (G.py + 346);
        const int b_h   = c ? 32 : 54;
        const int b_gap = c ? 8 : 14;
        const int bw    = (G.pw - G.pad_x * 2 - b_gap) / 2;
        G.btn_back = { G.px + G.pad_x, b_y, bw, b_h };
        G.btn_save = { G.px + G.pad_x + bw + b_gap, b_y, G.pw - G.pad_x * 2 - bw - b_gap, b_h };
        return G;
    }

    Rect volBtn(int i)  const { return { lv_x + i * (lv_w + gap), row_aud_y, lv_w, row_h }; }
    Rect srvBtn(int i)  const { return { lv_x + i * (sm_w + gap), row_srv_y, sm_w, row_h }; }
    Rect tmrBtn(int i)  const { return { tmr_x + i * (tmr_w + gap), row_tmr_y, tmr_w, row_h }; }
    Rect langBtn(int i) const { return { lang_x + i * (lang_w + gap), row_lang_y, lang_w, row_h }; }
};

struct ExitMenuGeom {
    Rect modal_box;
    Rect btn_restart;
    Rect btn_exit;
    Rect btn_back;

    static ExitMenuGeom make(const UiLayout& L) {
        ExitMenuGeom G = {};
        const bool c = L.compact;
        int pw = c ? 216 : 308;
        int ph = c ? 186 : 292;
        int px = (L.w - pw) / 2;
        int py = (L.h - ph) / 2;
        int pad = c ? 14 : 24;
        int bh  = c ? 38 : 56;
        int gap = c ? 8  : 14;
        int y0  = py + (c ? 36 : 66);

        G.modal_box   = { px, py, pw, ph };
        G.btn_restart = { px + pad, y0, pw - pad * 2, bh };
        G.btn_exit    = { px + pad, y0 + bh + gap, pw - pad * 2, bh };
        G.btn_back    = { px + pad, y0 + (bh + gap) * 2, pw - pad * 2, bh };
        return G;
    }
};

} // namespace

void PulseClashUi::init(int screen_w, int screen_h) {
    L_ = UiLayout::forScreen(screen_w, screen_h);
    screen_ = ScreenMode::TITLE;
    settings_open_ = false;
    settings_consumed_press_ = false;
    snprintf(nfc_status_line_, sizeof(nfc_status_line_), "%s",
             tr("将卡片贴近顶部感应区", "Hold NFC card to top reader", "カードを上部NFCに近づけて"));
    nfc_status_col_ = Colors::kCyan;
    mood_.reset();

    // Cache 480x480 RGB565 backdrops from Flash into 200MHz X16 PSRAM once at boot!
    arena_bg_ram_ = g_arena_bg;
    title_bg_ram_ = g_title_bg;
    if (!L_.compact) {
        size_t sz = static_cast<size_t>(g_arena_bg.w) * g_arena_bg.h * sizeof(uint16_t);
        if (uint16_t* p = static_cast<uint16_t*>(heap_caps_aligned_alloc(64, sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT))) {
            std::memcpy(p, g_arena_bg.pixels, sz);
            arena_bg_ram_.pixels = p;
        }
        if (uint16_t* p = static_cast<uint16_t*>(heap_caps_aligned_alloc(64, sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT))) {
            std::memcpy(p, g_title_bg.pixels, sz);
            title_bg_ram_.pixels = p;
        }
    }
}

void PulseClashUi::startNewDuel(uint32_t now_ms) {
    NfcSt25r3916::instance().disarmWrite();
    settings_open_ = false;
    log_open_ = false;
    exit_menu_open_ = false;
    battle_log_count_ = 0;
    log_scroll_ = 0;
    turn_badge_pulse_until_ms_ = 0;
    eng_.startMatch(now_ms ^ 0xA55A1234u, active_profile_.loaded ? &active_profile_ : nullptr);
    mood_.reset();
    screen_ = ScreenMode::DUEL;
    drag_hand_idx_ = -1;
    drag_hand_dy_ = 0;
    hold_fired_ = false;
    inspect_hand_idx_ = -1;
    last_tap_hand_idx_ = -1;
    drag_unit_slot_ = -1;
    drag_unit_dy_ = 0;
    last_tap_unit_slot_ = -1;
    hand_scroll_x_ = 0;
    board_scroll_x_[0] = 0;
    board_scroll_x_[1] = 0;
    scroll_zone_ = ScrollZone::NONE;
    drag_axis_ = DragAxis::NONE;
    pending_card_hand_idx_ = -1;
    selected_attacker_slot_ = -1;
    play_banner_.active = false;
    next_bot_step_ms_ = now_ms + 750;
    player_turn_start_ms_ = now_ms;
    last_timer_beep_sec_ = -1;
    lockInputs(now_ms, 280);
    drainEngineEvents(now_ms);
    if (active_profile_.loaded) {
        char msg[96];
        snprintf(msg, sizeof(msg), tr("%s 的专属卡组出战！", "%s's custom deck ready!", "%s のデッキで出撃！"),
                 active_profile_.name);
        showToast(msg, Colors::kCyan, now_ms, 1800);
    }
}

void PulseClashUi::openSettings(uint32_t now_ms) {
    settings_backup_ = AppSettings::instance();
    settings_open_ = true;
    exit_menu_open_ = false;
    log_open_ = false;
    settings_open_ms_ = now_ms;
    lockInputs(now_ms, 220);
    AudioSynth::instance().play(SfxId::CARD_SELECT);
}

void PulseClashUi::enterMyDeckView(uint32_t now_ms) {
    NfcSt25r3916::instance().disarmWrite();
    settings_open_ = false;
    exit_menu_open_ = false;
    log_open_ = false;
    deck_view_page_ = 0;
    deck_view_sel_ = -1;
    screen_ = ScreenMode::DECK_VIEW;
    lockInputs(now_ms, 240);
}

void PulseClashUi::beginPlayerInitWizard(uint32_t now_ms, bool skip_ask) {
    NfcSt25r3916::instance().disarmWrite();
    settings_open_ = false;
    exit_menu_open_ = false;
    log_open_ = false;
    draft_profile_ = PlayerProfile();
    snprintf(draft_profile_.name, sizeof(draft_profile_.name), "M5HERO");
    opened_packs_mask_ = 0;
    view_pack_idx_ = 0;
    deck_page_ = 0;
    write_done_ok_ = false;
    screen_ = skip_ask ? ScreenMode::NAME_INPUT : ScreenMode::NFC_INIT_ASK;
    lockInputs(now_ms, 280);
}

void PulseClashUi::enterDeckBuilderForActive(uint32_t now_ms) {
    NfcSt25r3916::instance().disarmWrite();
    settings_open_ = false;
    exit_menu_open_ = false;
    log_open_ = false;
    draft_profile_ = active_profile_;
    deck_page_ = 0;
    write_done_ok_ = false;
    screen_ = ScreenMode::DECK_BUILD;
    lockInputs(now_ms, 280);
}

void PulseClashUi::lockInputs(uint32_t now_ms, uint32_t duration_ms) {
    input_lock_until_ms_ = now_ms + duration_ms;
    was_pressed_ = false;
    settings_consumed_press_ = false;
    log_consumed_press_ = false;
    exit_menu_consumed_press_ = false;
    drag_hand_idx_ = -1;
    drag_hand_dy_ = 0;
    hold_fired_ = false;
    drag_unit_slot_ = -1;
    drag_unit_dy_ = 0;
    last_tap_hand_idx_ = -1;
    last_tap_unit_slot_ = -1;
    scroll_zone_ = ScrollZone::NONE;
    drag_axis_ = DragAxis::NONE;
}

void PulseClashUi::pushBattleLog(int seat, int card_id, CardShell shell, const char* text) {
    if (!text || !text[0]) return;
    if (battle_log_count_ >= kMaxBattleLog) {
        for (int i = 0; i + 1 < kMaxBattleLog; ++i) {
            battle_log_[i] = battle_log_[i + 1];
        }
        battle_log_count_ = kMaxBattleLog - 1;
    }
    BattleLogEntry& e = battle_log_[battle_log_count_++];
    e.turn = static_cast<uint16_t>(std::max(1, eng_.turnNumber()));
    e.seat = static_cast<uint8_t>(std::clamp(seat, 0, 2));
    e.card_id = static_cast<int8_t>(card_id);
    e.shell = shell;
    snprintf(e.text, sizeof(e.text), "%s", text);
}

void PulseClashUi::showToast(const char* text, uint16_t color, uint32_t now_ms, uint32_t dur_ms) {
    if (!text) return;
    snprintf(toast_.text, sizeof(toast_.text), "%s", text);
    toast_.color = color;
    toast_.until_ms = now_ms + dur_ms;
}

void PulseClashUi::triggerPlayBanner(int card_id, CardShell shell, int actor_seat, bool via_nfc,
                                     const char* text, uint32_t now_ms) {
    play_banner_.active = true;
    play_banner_.card_id = card_id;
    play_banner_.shell = shell;
    play_banner_.actor_seat = actor_seat;
    play_banner_.via_nfc = via_nfc;
    snprintf(play_banner_.text, sizeof(play_banner_.text), "%s", text ? text : "");
    play_banner_.start_ms = now_ms;
    play_banner_.hold_ms = 520; // Hold centered ~0.52s so user reads cleanly
    play_banner_.fly_ms  = 115; // Shrink-fly into top-left L_.turn_badge in ~3-4 frames!

    shake_until_ms_ = now_ms + 120;
    shake_amp_ = 3;
}

void PulseClashUi::drainEngineEvents(uint32_t now_ms) {
    auto evs = eng_.drainEvents();
    for (const auto& ev : evs) {
        mood_.onGameEvent(ev, eng_, now_ms);
        if (ev.type == GameEventType::TURN_START) {
            if (ev.actor_seat == 0) {
                player_turn_start_ms_ = now_ms;
                last_timer_beep_sec_ = -1;
            }
            char tline[96];
            snprintf(tline, sizeof(tline),
                     ev.actor_seat == 0 ? tr("我方回合开始 (能量 %d)", "Your Turn (Energy %d)", "自分ターン開始 (EN %d)")
                                        : tr("对手回合开始 (能量 %d)", "Rival Turn (Energy %d)", "相手ターン開始 (EN %d)"),
                     eng_.maxSupply(ev.actor_seat));
            pushBattleLog(ev.actor_seat, -1, CardShell::GREEN, tline);
        } else if (ev.type == GameEventType::CARD_SLAMMED) {
            CardShell sh = CardShell::GREEN;
            const auto& brd = eng_.board(ev.actor_seat);
            if (!brd.empty() && brd.back().card_id == ev.card_id) sh = brd.back().shell;
            const auto& c = getCardDef(ev.card_id);
            char line[112];
            snprintf(line, sizeof(line), "%s%s",
                     ev.actor_seat == 0 ? tr("出牌：", "Play: ", "出す：")
                                        : tr("对手出牌：", "Rival: ", "相手："),
                     c.name());
            pushBattleLog(ev.actor_seat, ev.card_id, sh, line);
            triggerPlayBanner(ev.card_id, sh, ev.actor_seat, false, line, now_ms);
            // Auto-scroll board to reveal newly summoned unit at the right end
            if (ev.actor_seat == 0 || ev.actor_seat == 1) {
                const Rect& barea = (ev.actor_seat == 0) ? L_.player_board : L_.enemy_board;
                board_scroll_x_[ev.actor_seat] = boardMaxScroll(barea, static_cast<int>(brd.size()));
            }
        } else if (ev.type == GameEventType::UNIT_ATTACKED_BASE) {
            shake_until_ms_ = now_ms + 160;
            shake_amp_ = 4;
            char line[112];
            if (ev.text[0]) {
                snprintf(line, sizeof(line), "%s", ev.text);
            } else {
                snprintf(line, sizeof(line),
                         ev.actor_seat == 0 ? tr("直击 StackChan 核心 -%d", "Direct hit StackChan -%d", "スタックチャン直撃 -%d")
                                            : tr("StackChan 直击我方 -%d", "StackChan hits You -%d", "相手が直撃 -%d"),
                         ev.value);
            }
            pushBattleLog(ev.actor_seat, ev.card_id, CardShell::RED, line);
            triggerPlayBanner(ev.card_id, CardShell::RED, ev.actor_seat, false, line, now_ms);
        } else if (ev.type == GameEventType::UNIT_ATTACKED_UNIT) {
            shake_until_ms_ = now_ms + 110;
            shake_amp_ = 2;
            if (ev.text[0]) {
                pushBattleLog(ev.actor_seat, ev.card_id, CardShell::BLUE, ev.text);
                triggerPlayBanner(ev.card_id, CardShell::BLUE, ev.actor_seat, false, ev.text, now_ms);
            }
        } else if (ev.type == GameEventType::GAME_OVER) {
            pushBattleLog(2, -1, CardShell::GREEN,
                          eng_.winner() == 0 ? tr("对决胜利！", "Victory!", "バトル勝利！")
                                             : tr("对决落败…", "Defeat...", "バトル敗北…"));
            if (active_profile_.loaded) {
                if (eng_.winner() == 0) active_profile_.wins++;
                else if (eng_.winner() == 1) active_profile_.losses++;
            }
            log_open_ = false;
            screen_ = ScreenMode::GAME_OVER;
            // Lock touches for 950ms so the finishing tap/swipe can NEVER accidentally skip Game Over!
            lockInputs(now_ms, 950);
        }
    }
    clampScrollOffsets();
}

int PulseClashUi::handMaxScroll(int count) const {
    if (count <= 0) return 0;
    const int gap = L_.compact ? 3 : 6;
    const int total_w = count * L_.hand_card_w + (count - 1) * gap;
    return std::max(0, total_w - L_.hand_area.w);
}

int PulseClashUi::boardMaxScroll(const Rect& area, int count) const {
    if (count <= 0) return 0;
    const int gap = L_.compact ? 3 : 6;
    const int uw  = L_.compact ? 96 : 144;
    const int total_w = count * uw + (count - 1) * gap;
    return std::max(0, total_w - area.w);
}

void PulseClashUi::clampScrollOffsets() {
    hand_scroll_x_     = std::clamp(hand_scroll_x_,     0, handMaxScroll(static_cast<int>(eng_.hand(0).size())));
    board_scroll_x_[0] = std::clamp(board_scroll_x_[0], 0, boardMaxScroll(L_.player_board, static_cast<int>(eng_.board(0).size())));
    board_scroll_x_[1] = std::clamp(board_scroll_x_[1], 0, boardMaxScroll(L_.enemy_board,  static_cast<int>(eng_.board(1).size())));
}

Rect PulseClashUi::handCardRect(int idx, int count) const {
    if (count <= 0) return {};
    const int gap = L_.compact ? 3 : 6;
    const int cw  = L_.hand_card_w; // Fixed full width — NEVER shrinks!
    const int total_w = count * cw + (count - 1) * gap;
    const int max_s = std::max(0, total_w - L_.hand_area.w);
    const int start_x = (max_s == 0)
        ? (L_.hand_area.x + (L_.hand_area.w - total_w) / 2)
        : (L_.hand_area.x - std::clamp(hand_scroll_x_, 0, max_s));
    return {
        start_x + idx * (cw + gap),
        L_.hand_area.y + (L_.hand_area.h - L_.hand_card_h) / 2,
        cw,
        L_.hand_card_h
    };
}

Rect PulseClashUi::boardUnitRect(const Rect& area, int seat, int idx, int count) const {
    if (count <= 0) return {};
    const int gap = L_.compact ? 3 : 6;
    const int uw  = L_.compact ? 96 : 144; // Fixed full width — NEVER shrinks!
    const int total_w = count * uw + (count - 1) * gap;
    const int max_s = std::max(0, total_w - area.w);
    const int sx = (max_s == 0)
        ? (area.x + (area.w - total_w) / 2)
        : (area.x - std::clamp(board_scroll_x_[seat & 1], 0, max_s));
    return { sx + idx * (uw + gap), area.y, uw, area.h };
}

bool PulseClashUi::tryPlayHandCard(int hand_idx, bool via_nfc, uint32_t now_ms, int direct_target_slot) {
    if (eng_.currentSeat() != 0 || eng_.isGameOver()) return false;
    const auto& h = eng_.hand(0);
    if (hand_idx < 0 || hand_idx >= static_cast<int>(h.size())) return false;

    const uint8_t cid = unpackCardId(h[hand_idx]);
    const CardShell sh = unpackCardShell(h[hand_idx]);
    const auto& c = getCardDef(cid);
    const char* reason = nullptr;
    if (!eng_.canPlayCard(0, hand_idx, &reason)) {
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        showToast(reason ? reason : tr("当前无法打出", "Cannot play now", "今は出せません"),
                  Colors::kOrange, now_ms, 1300);
        return false;
    }

    const bool needs_enemy = cardNeedsEnemyTarget(c);
    const bool needs_ally  = cardNeedsFriendlyTarget(c);

    if (needs_enemy || needs_ally) {
        if (direct_target_slot >= 0 && eng_.playCard(0, hand_idx, direct_target_slot)) {
            pending_card_hand_idx_ = -1;
            inspect_hand_idx_ = -1;
            if (via_nfc) mood_.onNfcTap(c.name(), true, now_ms);
            drainEngineEvents(now_ms);
            if (play_banner_.active) { play_banner_.shell = sh; play_banner_.via_nfc = via_nfc; }
            return true;
        }

        // Smart auto-pick if there is only one valid target
        int smart_slot = -1;
        if (needs_ally) {
            if (eng_.board(0).size() == 1) smart_slot = 0;
        } else if (needs_enemy) {
            if (c.effect == CardEffect::EXECUTE) {
                int cnt = 0, match = -1;
                for (int i = 0; i < static_cast<int>(eng_.board(1).size()); ++i) {
                    if (eng_.effectiveAttack(1, eng_.board(1)[i]) >= c.amount) { match = i; ++cnt; }
                }
                if (cnt == 1) smart_slot = match;
            } else if (eng_.board(1).size() == 1) {
                smart_slot = 0;
            }
        }
        if (smart_slot >= 0 && eng_.playCard(0, hand_idx, smart_slot)) {
            pending_card_hand_idx_ = -1;
            inspect_hand_idx_ = -1;
            if (via_nfc) mood_.onNfcTap(c.name(), true, now_ms);
            drainEngineEvents(now_ms);
            if (play_banner_.active) { play_banner_.shell = sh; play_banner_.via_nfc = via_nfc; }
            return true;
        }

        pending_card_hand_idx_ = hand_idx;
        selected_attacker_slot_ = -1;
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        showToast(needs_ally ? tr("点选己方目标", "Pick an ally target", "味方を選択")
                             : tr("点选敌方目标", "Pick an enemy target", "敵を選択"),
                  needs_ally ? Colors::kCyan : Colors::kOrange, now_ms, 2000);
        return false;
    }

    if (eng_.playCard(0, hand_idx, -1)) {
        pending_card_hand_idx_ = -1;
        selected_attacker_slot_ = -1;
        inspect_hand_idx_ = -1;
        if (via_nfc) mood_.onNfcTap(c.name(), true, now_ms);
        drainEngineEvents(now_ms);
        if (play_banner_.active) { play_banner_.shell = sh; play_banner_.via_nfc = via_nfc; }
        return true;
    }
    return false;
}

// ============================================================================
// NFC Event Handling (Player Profile Cards + Blank Card Initialization Wizard!)
// ============================================================================
void PulseClashUi::onNfcTag(const NfcTagEvent& tag, uint32_t now_ms) {
    if (!tag.valid) return;
    last_nfc_ev_ = tag;
    last_nfc_seen_ms_ = now_ms;

    StackChanBody::instance().triggerRgbBurst(RgbEffect::NFC_RING, 650);
    AudioSynth::instance().play(SfxId::NFC_LOCKON);

    // 1. Step 4 of Wizard: Armed write confirmation & verification!
    if (screen_ == ScreenMode::NFC_WRITE_CONFIRM) {
        if (tag.write_status == NfcWriteStatus::WRITTEN_VERIFIED) {
            active_profile_ = tag.profile;
            active_profile_.loaded = true;
            write_done_ok_ = true;
            snprintf(nfc_status_line_, sizeof(nfc_status_line_),
                     tr("NTAG215 写入并校验成功！(%s · 50卡)",
                        "NTAG215 Verified! (%s · 50 cards)",
                        "NTAG215 書込・検証完了！(%s·50枚)"),
                     active_profile_.name);
            nfc_status_col_ = Colors::kGreen;
            AudioSynth::instance().play(SfxId::VICTORY_FANFARE);
            StackChanBody::instance().playMotion(BodyMotion::CARD_PLAY_NOD);
            StackChanBody::instance().triggerRgbBurst(RgbEffect::VICTORY_RAINBOW, 1200);
            showToast(tr("玩家卡写入校验成功！", "Player card verified!", "プレイヤーカード検証完了！"),
                      Colors::kGreen, now_ms, 2400);
        } else if (tag.write_status == NfcWriteStatus::BOUND_IN_NVS) {
            active_profile_ = tag.profile;
            active_profile_.loaded = true;
            write_done_ok_ = true;
            snprintf(nfc_status_line_, sizeof(nfc_status_line_), "%s",
                     tr("卡片已通过 UID 绑定完整 50 卡档案！",
                        "50-card profile bound via UID!",
                        "UIDで50枚データを紐付け完了！"));
            nfc_status_col_ = Colors::kCyan;
            AudioSynth::instance().play(SfxId::VICTORY_FANFARE);
            StackChanBody::instance().playMotion(BodyMotion::CARD_PLAY_NOD);
            showToast(tr("已绑定 50 卡玩家档案！", "50-card profile bound!", "50枚プロフィール連携完了！"),
                      Colors::kCyan, now_ms, 2400);
        } else if (tag.write_status == NfcWriteStatus::WRITE_FAILED) {
            snprintf(nfc_status_line_, sizeof(nfc_status_line_), "%s",
                     tr("写入失败，请重新贴紧卡片重试",
                        "Write failed — hold card steady",
                        "書込失敗・カードを近づけて再試行"));
            nfc_status_col_ = Colors::kRed;
            NfcSt25r3916::instance().armWritePlayerProfile(draft_profile_);
            showToast(tr("写入失败，请保持贴紧重试", "Write failed — retry steady", "書込失敗・そのまま再試行"),
                      Colors::kRed, now_ms, 2000);
        }
        return;
    }

    // 2. Any initialized Player Profile Card tapped outside write screen -> LOAD PROFILE!
    if (tag.kind == NfcCardKind::PLAYER_CARD && tag.has_player_profile) {
        active_profile_ = tag.profile;
        active_profile_.loaded = true;
        deck_view_page_ = 0;
        deck_view_sel_ = -1;
        char msg[96];
        snprintf(msg, sizeof(msg),
                 tr("欢迎回来，%s！(50卡/12出战)", "Welcome back, %s! (50/12)", "おかえり %s！(50枚/12編成)"),
                 active_profile_.name);
        AudioSynth::instance().play(SfxId::TURN_START);
        StackChanBody::instance().playMotion(BodyMotion::CARD_PLAY_NOD);
        showToast(msg, Colors::kGreen, now_ms, 2400);
        if (screen_ == ScreenMode::NFC_INIT_ASK || screen_ == ScreenMode::GAME_OVER) {
            screen_ = ScreenMode::TITLE;
        }
        return;
    }

    // 3. Blank or uninitialized NFC card -> ASK user whether to initialize!
    if (tag.kind == NfcCardKind::BLANK || tag.kind == NfcCardKind::OTHER_DATA || tag.kind == NfcCardKind::READ_ONLY) {
        if (screen_ == ScreenMode::TITLE || screen_ == ScreenMode::GAME_OVER || screen_ == ScreenMode::DUEL) {
            return_screen_ = screen_;
            beginPlayerInitWizard(now_ms, false);
            return;
        }
    }

    // 4. Legacy single-card PulseClash NFC card during DUEL -> play exact card in hand!
    if (screen_ == ScreenMode::DUEL && tag.kind == NfcCardKind::PULSE_CARD && tag.has_pulse_card) {
        if (eng_.currentSeat() != 0 || eng_.isGameOver()) {
            showToast(tr("对手回合中，请稍候", "Opponent's turn — wait", "相手のターンです"),
                      Colors::kOrange, now_ms, 1200);
            return;
        }
        int matched_cid = findCardByRidOrTpl(tag.pulse_card_id);
        if (matched_cid >= 0) {
            const auto& h = eng_.hand(0);
            for (int i = 0; i < static_cast<int>(h.size()); ++i) {
                if (unpackCardId(h[i]) == matched_cid) {
                    tryPlayHandCard(i, true, now_ms);
                    return;
                }
            }
            char msg[96];
            snprintf(msg, sizeof(msg), tr("手里没有【%s】", "Not in hand: %s", "手札に【%s】がない"),
                     getCardDef(matched_cid).name());
            showToast(msg, Colors::kOrange, now_ms, 1500);
        }
    }
}

void PulseClashUi::onHeadPet(uint32_t) {}
void PulseClashUi::onImuShake(uint32_t) {}

// ============================================================================
// Unified 4-Way Touch Input (Swipe Up / Hold / Double-Tap / Tap Card + Tap Table)
// ============================================================================
void PulseClashUi::onTouch(const TouchPoint& pt, uint32_t now_ms) {
    // Respect post-transition input lockout (prevents accidental double-fire / auto-restart)
    if (now_ms < input_lock_until_ms_) {
        if (!pt.pressed) was_pressed_ = false;
        return;
    }

    if (pt.pressed) {
        gaze_x_ = (static_cast<float>(pt.x) / L_.w) * 2.0f - 1.0f;
        gaze_y_ = (static_cast<float>(pt.y) / L_.h) * 2.0f - 1.0f;

        if (!was_pressed_) {
            was_pressed_ = true;
            press_x_ = last_x_ = pt.x;
            press_y_ = last_y_ = pt.y;
            press_ms_ = now_ms;
            hold_fired_ = false;

            if (settings_open_) {
                settings_consumed_press_ = true;
                if (now_ms >= settings_open_ms_ + 320) {
                    handleSettingsTouch(pt.x, pt.y, false, now_ms);
                }
                return;
            }
            settings_consumed_press_ = false;

            if (exit_menu_open_) {
                exit_menu_consumed_press_ = true;
                if (now_ms >= exit_menu_open_ms_ + 280) {
                    handleExitMenuTap(pt.x, pt.y, now_ms);
                }
                return;
            }
            exit_menu_consumed_press_ = false;

            if (log_open_) {
                log_consumed_press_ = true;
                if (now_ms >= log_open_ms_ + 300) {
                    handleLogTouch(pt.x, pt.y, false, now_ms);
                }
                return;
            }
            log_consumed_press_ = false;

            // In DUEL: arm horizontal scroll on overflowing hand/board rows (works anytime!)
            // plus vertical drag/hold tracking on hand cards or ready units during player's turn.
            scroll_zone_ = ScrollZone::NONE;
            drag_axis_ = DragAxis::NONE;
            if (screen_ == ScreenMode::DUEL && !eng_.isGameOver()) {
                clampScrollOffsets();
                const auto& h  = eng_.hand(0);
                const auto& pb = eng_.board(0);
                const auto& eb = eng_.board(1);

                if (L_.hand_dock.contains(pt.x, pt.y) || L_.hand_area.contains(pt.x, pt.y)) {
                    if (handMaxScroll(static_cast<int>(h.size())) > 0) {
                        scroll_zone_ = ScrollZone::HAND;
                        scroll_start_offset_ = hand_scroll_x_;
                    }
                    if (eng_.currentSeat() == 0 && pending_card_hand_idx_ < 0 && L_.hand_area.contains(pt.x, pt.y)) {
                        for (int i = 0; i < static_cast<int>(h.size()); ++i) {
                            if (handCardRect(i, static_cast<int>(h.size())).contains(pt.x, pt.y)) {
                                drag_hand_idx_ = i;
                                drag_hand_dy_ = 0;
                                selected_attacker_slot_ = -1;
                                return;
                            }
                        }
                    }
                    return;
                }

                if (L_.player_board.contains(pt.x, pt.y)) {
                    if (boardMaxScroll(L_.player_board, static_cast<int>(pb.size())) > 0) {
                        scroll_zone_ = ScrollZone::PLAYER_BOARD;
                        scroll_start_offset_ = board_scroll_x_[0];
                    }
                    if (eng_.currentSeat() == 0 && pending_card_hand_idx_ < 0) {
                        for (int i = 0; i < static_cast<int>(pb.size()); ++i) {
                            if (boardUnitRect(L_.player_board, 0, i, static_cast<int>(pb.size())).contains(pt.x, pt.y)) {
                                if (eng_.canUnitAttack(0, i) && inspect_hand_idx_ < 0) {
                                    drag_unit_slot_ = i;
                                    drag_unit_dy_ = 0;
                                }
                                return;
                            }
                        }
                    }
                    return;
                }

                if (L_.enemy_board.contains(pt.x, pt.y)) {
                    if (boardMaxScroll(L_.enemy_board, static_cast<int>(eb.size())) > 0) {
                        scroll_zone_ = ScrollZone::ENEMY_BOARD;
                        scroll_start_offset_ = board_scroll_x_[1];
                    }
                    return;
                }
            }
        } else {
            last_x_ = pt.x;
            last_y_ = pt.y;

            if (settings_consumed_press_) {
                if (settings_open_ && now_ms >= settings_open_ms_ + 320) {
                    handleSettingsTouch(pt.x, pt.y, true, now_ms);
                }
                return;
            }
            if (exit_menu_consumed_press_) {
                return;
            }
            if (log_consumed_press_) {
                if (log_open_ && now_ms >= log_open_ms_ + 300) {
                    handleLogTouch(pt.x, pt.y, true, now_ms);
                }
                return;
            }

            // Disambiguate Horizontal Row Scrolling vs Vertical Swipe-Up Play/Attack!
            int dx = pt.x - press_x_;
            int dy = pt.y - press_y_;
            int adx = std::abs(dx);
            int ady = std::abs(dy);

            if (drag_axis_ == DragAxis::NONE) {
                if (scroll_zone_ != ScrollZone::NONE && adx >= 12 && adx > ady) {
                    drag_axis_ = DragAxis::HORIZONTAL;
                    drag_hand_idx_ = -1;
                    drag_hand_dy_ = 0;
                    drag_unit_slot_ = -1;
                    drag_unit_dy_ = 0;
                } else if ((drag_hand_idx_ >= 0 || drag_unit_slot_ >= 0) && dy <= -14 && ady >= adx) {
                    drag_axis_ = DragAxis::VERTICAL;
                }
            }

            if (drag_axis_ == DragAxis::HORIZONTAL) {
                if (scroll_zone_ == ScrollZone::HAND) {
                    int max_s = handMaxScroll(static_cast<int>(eng_.hand(0).size()));
                    hand_scroll_x_ = std::clamp(scroll_start_offset_ - dx, 0, max_s);
                } else if (scroll_zone_ == ScrollZone::PLAYER_BOARD) {
                    int max_s = boardMaxScroll(L_.player_board, static_cast<int>(eng_.board(0).size()));
                    board_scroll_x_[0] = std::clamp(scroll_start_offset_ - dx, 0, max_s);
                } else if (scroll_zone_ == ScrollZone::ENEMY_BOARD) {
                    int max_s = boardMaxScroll(L_.enemy_board, static_cast<int>(eng_.board(1).size()));
                    board_scroll_x_[1] = std::clamp(scroll_start_offset_ - dx, 0, max_s);
                }
                return;
            }

            if (drag_hand_idx_ >= 0 && !hold_fired_) {
                if (drag_axis_ == DragAxis::VERTICAL || dy <= -8) {
                    drag_hand_dy_ = std::clamp(dy, -150, 12);
                }
            } else if (drag_unit_slot_ >= 0) {
                if (drag_axis_ == DragAxis::VERTICAL || dy <= -8) {
                    drag_unit_dy_ = std::clamp(dy, -90, 10);
                }
            }
        }
    } else if (was_pressed_) {
        was_pressed_ = false;
        int dy = last_y_ - press_y_;

        if (settings_consumed_press_) {
            settings_consumed_press_ = false;
            return;
        }
        if (exit_menu_consumed_press_) {
            exit_menu_consumed_press_ = false;
            return;
        }
        if (log_consumed_press_) {
            log_consumed_press_ = false;
            return;
        }

        if (drag_axis_ == DragAxis::HORIZONTAL) {
            drag_axis_ = DragAxis::NONE;
            scroll_zone_ = ScrollZone::NONE;
            return;
        }
        drag_axis_ = DragAxis::NONE;
        scroll_zone_ = ScrollZone::NONE;

        if (hold_fired_) {
            hold_fired_ = false;
            drag_hand_idx_ = -1;
            drag_hand_dy_ = 0;
            return;
        }

        // 1. Hand Card Release: Swipe-Up OR Double-Tap OR Single-Tap Select!
        if (drag_hand_idx_ >= 0) {
            int idx = drag_hand_idx_;
            drag_hand_idx_ = -1;
            drag_hand_dy_ = 0;

            bool swiped_up = (dy <= -L_.swipe_threshold) || (last_y_ < L_.hand_dock.y);
            if (swiped_up) {
                const auto& h = eng_.hand(0);
                int direct_slot = -1;
                if (idx < static_cast<int>(h.size())) {
                    const auto& c = getCardDef(unpackCardId(h[idx]));
                    if (cardNeedsEnemyTarget(c) && L_.enemy_board.contains(last_x_, last_y_)) {
                        const auto& eb = eng_.board(1);
                        for (int i = 0; i < static_cast<int>(eb.size()); ++i) {
                            if (boardUnitRect(L_.enemy_board, 1, i, static_cast<int>(eb.size())).contains(last_x_, last_y_)) {
                                direct_slot = i;
                                break;
                            }
                        }
                    } else if (cardNeedsFriendlyTarget(c) && L_.player_board.contains(last_x_, last_y_)) {
                        const auto& pb = eng_.board(0);
                        for (int i = 0; i < static_cast<int>(pb.size()); ++i) {
                            if (boardUnitRect(L_.player_board, 0, i, static_cast<int>(pb.size())).contains(last_x_, last_y_)) {
                                direct_slot = i;
                                break;
                            }
                        }
                    }
                }
                last_tap_hand_idx_ = -1;
                tryPlayHandCard(idx, false, now_ms, direct_slot);
            } else {
                // Check DOUBLE-TAP (<= 420ms on same hand card) -> PLAY INSTANTLY!
                if (idx == last_tap_hand_idx_ && (now_ms - last_tap_hand_ms_ <= 420)) {
                    last_tap_hand_idx_ = -1;
                    tryPlayHandCard(idx, false, now_ms);
                } else {
                    // Single tap -> select & raise card (ready for Tap-Table-to-Play or Double-Tap!)
                    AudioSynth::instance().play(SfxId::CARD_SELECT);
                    inspect_hand_idx_ = idx;
                    last_tap_hand_idx_ = idx;
                    last_tap_hand_ms_ = now_ms;
                }
            }
            return;
        }

        // 2. Ready Board Unit Release: Swipe-Up Attack OR Double-Tap Attack!
        if (drag_unit_slot_ >= 0) {
            int slot = drag_unit_slot_;
            drag_unit_slot_ = -1;
            drag_unit_dy_ = 0;

            bool swiped_attack = (dy <= -26);
            bool double_tapped = (!swiped_attack && slot == last_tap_unit_slot_ && (now_ms - last_tap_unit_ms_ <= 420));

            if (swiped_attack || double_tapped) {
                const auto& eb = eng_.board(1);
                int enemy_slot = -1;
                if (swiped_attack && L_.enemy_board.contains(last_x_, last_y_)) {
                    for (int i = 0; i < static_cast<int>(eb.size()); ++i) {
                        if (boardUnitRect(L_.enemy_board, 1, i, static_cast<int>(eb.size())).contains(last_x_, last_y_)) {
                            enemy_slot = i;
                            break;
                        }
                    }
                }
                if (enemy_slot < 0 && eng_.hasEnemyGuard(0)) {
                    for (int i = 0; i < static_cast<int>(eb.size()); ++i) {
                        if (eb[i].guard) { enemy_slot = i; break; }
                    }
                }
                bool attacked = (enemy_slot >= 0) ? eng_.attackUnit(0, slot, enemy_slot)
                                                  : eng_.attackBase(0, slot);
                last_tap_unit_slot_ = -1;
                if (attacked) {
                    selected_attacker_slot_ = -1;
                    drainEngineEvents(now_ms);
                } else {
                    showToast(tr("必须先攻击护卫！", "Must attack Guard first!", "まずガードを攻撃！"),
                              Colors::kOrange, now_ms, 1400);
                }
                return;
            }
            last_tap_unit_slot_ = slot;
            last_tap_unit_ms_ = now_ms;
        }

        // Only fire a click if the finger didn't drag far across the screen
        if (std::abs(last_x_ - press_x_) <= 36 && std::abs(last_y_ - press_y_) <= 36) {
            handleTapAt(press_x_, press_y_, now_ms);
        }
    }
}

void PulseClashUi::handleSettingsTouch(int x, int y, bool is_drag, uint32_t now_ms) {
    auto& cfg = AppSettings::instance();
    const SettingsGeom G = SettingsGeom::make(L_);

    if (G.bright_track.contains(x, y) ||
        (is_drag && y >= G.bright_track.y - 16 && y <= G.bright_track.y + G.bright_track.h + 16)) {
        float t = static_cast<float>(x - G.bright_track.x) / std::max(1, G.bright_track.w);
        t = std::clamp(t, 0.0f, 1.0f);
        uint8_t next_b = static_cast<uint8_t>(12 + static_cast<int>(t * 80.0f));
        if (std::abs(static_cast<int>(next_b) - static_cast<int>(cfg.brightness)) >= 2) {
            cfg.brightness = next_b;
            BoardHal::instance().setBacklight(cfg.brightness);
        }
        return;
    }

    if (is_drag) return;

    // Save button -> commit & persist to NVS!
    if (G.btn_save.contains(x, y)) {
        cfg.applyAll();
        cfg.save();
        settings_open_ = false;
        lockInputs(now_ms, 260);
        AudioSynth::instance().play(SfxId::TURN_START);
        showToast(tr("设置已保存", "Settings saved", "設定を保存しました"), Colors::kCozyMint, now_ms, 1300);
        return;
    }

    // Back / Close / Tap outside -> restore backup settings cleanly!
    if (!G.modal_box.contains(x, y) || G.close_btn.contains(x, y) || G.btn_back.contains(x, y)) {
        cfg = settings_backup_;
        cfg.applyAll();
        settings_open_ = false;
        lockInputs(now_ms, 260);
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        return;
    }

    if (G.aud_toggle.contains(x, y)) {
        cfg.audio_enabled = !cfg.audio_enabled;
        cfg.applyAll();
        if (cfg.audio_enabled) AudioSynth::instance().play(SfxId::TURN_START);
        return;
    }
    for (int i = 0; i < 3; ++i) {
        if (G.volBtn(i).contains(x, y)) {
            cfg.audio_enabled = true;
            cfg.volume_level = static_cast<uint8_t>(i + 1);
            cfg.applyAll();
            AudioSynth::instance().play(SfxId::TURN_START);
            return;
        }
    }

    if (G.srv_toggle.contains(x, y)) {
        cfg.servo_enabled = !cfg.servo_enabled;
        cfg.applyAll();
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        if (cfg.servo_enabled) StackChanBody::instance().playMotion(BodyMotion::CARD_PLAY_NOD);
        return;
    }
    for (int i = 0; i < 2; ++i) {
        if (G.srvBtn(i).contains(x, y)) {
            cfg.servo_enabled = true;
            cfg.servo_level = static_cast<uint8_t>(i + 1);
            cfg.applyAll();
            AudioSynth::instance().play(SfxId::CARD_SELECT);
            StackChanBody::instance().playMotion(BodyMotion::CARD_PLAY_NOD);
            return;
        }
    }

    static constexpr uint8_t kTimerOpts[3] = { 0, 15, 30 };
    for (int i = 0; i < 3; ++i) {
        if (G.tmrBtn(i).contains(x, y)) {
            cfg.turn_timer_sec = kTimerOpts[i];
            player_turn_start_ms_ = now_ms;
            last_timer_beep_sec_ = -1;
            AudioSynth::instance().play(SfxId::CARD_SELECT);
            return;
        }
    }

    for (int i = 0; i < kLangCount; ++i) {
        if (G.langBtn(i).contains(x, y)) {
            cfg.language = static_cast<Lang>(i);
            cfg.applyAll();
            AudioSynth::instance().play(SfxId::CARD_SELECT);
            return;
        }
    }
}

void PulseClashUi::handleExitMenuTap(int x, int y, uint32_t now_ms) {
    const ExitMenuGeom G = ExitMenuGeom::make(L_);
    if (G.btn_restart.contains(x, y)) {
        exit_menu_open_ = false;
        startNewDuel(now_ms);
        return;
    }
    if (G.btn_exit.contains(x, y)) {
        exit_menu_open_ = false;
        screen_ = ScreenMode::TITLE;
        lockInputs(now_ms, 280);
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        return;
    }
    if (!G.modal_box.contains(x, y) || G.btn_back.contains(x, y)) {
        exit_menu_open_ = false;
        lockInputs(now_ms, 240);
        AudioSynth::instance().play(SfxId::CARD_SELECT);
    }
}

void PulseClashUi::handleDeckViewTap(int x, int y, uint32_t now_ms) {
    Rect btn_back = L_.compact ? Rect{ 4, 2, 58, 20 } : Rect{ 10, 6, 84, 34 };
    if (btn_back.contains(x, y)) {
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        screen_ = return_screen_;
        lockInputs(now_ms, 240);
        return;
    }

    // Build current card list (12-card active NFC deck OR current match default deck)
    int total_cards = 0;
    if (active_profile_.loaded && active_profile_.deck_count > 0) {
        total_cards = active_profile_.deck_count;
    } else if (!eng_.initialDeck(0).empty()) {
        total_cards = static_cast<int>(eng_.initialDeck(0).size());
    } else {
        total_cards = 12;
    }

    const int cols = L_.compact ? 4 : 4;
    const int rows = L_.compact ? 2 : 3;
    const int per_page = cols * rows;
    const int total_pages = std::max(1, (total_cards + per_page - 1) / per_page);
    deck_view_page_ = std::clamp(deck_view_page_, 0, total_pages - 1);

    int gx0 = L_.compact ? 6 : 12;
    int gy0 = L_.compact ? 26 : 52;
    int gap = L_.compact ? 4 : 6;
    int cw  = (L_.w - gx0 * 2 - (cols - 1) * gap) / cols;
    int ch  = L_.compact ? 82 : 104;

    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < cols; ++col) {
            int idx = deck_view_page_ * per_page + row * cols + col;
            if (idx >= total_cards) continue;
            Rect r = { gx0 + col * (cw + gap), gy0 + row * (ch + gap), cw, ch };
            if (r.contains(x, y)) {
                deck_view_sel_ = (deck_view_sel_ == idx) ? -1 : idx;
                AudioSynth::instance().play(SfxId::CARD_SELECT);
                return;
            }
        }
    }

    // Bottom action bar
    int by = L_.compact ? 204 : 414;
    int bh = L_.compact ? 30 : 54;
    if (active_profile_.loaded) {
        if (total_pages > 1) {
            Rect btn_prev = L_.compact ? Rect{ 6, by, 38, bh } : Rect{ 12, by, 54, bh };
            Rect btn_next = L_.compact ? Rect{ 48, by, 38, bh } : Rect{ 72, by, 54, bh };
            Rect btn_edit = L_.compact ? Rect{ 92, by, 114, bh } : Rect{ 134, by, 168, bh };
            Rect btn_new  = L_.compact ? Rect{ 212, by, 102, bh } : Rect{ 310, by, 158, bh };
            if (btn_prev.contains(x, y)) { deck_view_page_ = (deck_view_page_ + total_pages - 1) % total_pages; AudioSynth::instance().play(SfxId::UI_TAP); return; }
            if (btn_next.contains(x, y)) { deck_view_page_ = (deck_view_page_ + 1) % total_pages; AudioSynth::instance().play(SfxId::UI_TAP); return; }
            if (btn_edit.contains(x, y)) { AudioSynth::instance().play(SfxId::CARD_SELECT); enterDeckBuilderForActive(now_ms); return; }
            if (btn_new.contains(x, y))  { AudioSynth::instance().play(SfxId::CARD_SELECT); beginPlayerInitWizard(now_ms, true); return; }
        } else {
            Rect btn_edit = L_.compact ? Rect{ 8, by, 154, bh } : Rect{ 12, by, 224, bh };
            Rect btn_new  = L_.compact ? Rect{ 168, by, 144, bh } : Rect{ 246, by, 222, bh };
            if (btn_edit.contains(x, y)) { AudioSynth::instance().play(SfxId::CARD_SELECT); enterDeckBuilderForActive(now_ms); return; }
            if (btn_new.contains(x, y))  { AudioSynth::instance().play(SfxId::CARD_SELECT); beginPlayerInitWizard(now_ms, true); return; }
        }
    } else {
        if (total_pages > 1) {
            Rect btn_prev  = L_.compact ? Rect{ 6, by, 42, bh } : Rect{ 12, by, 62, bh };
            Rect btn_next  = L_.compact ? Rect{ 52, by, 42, bh } : Rect{ 80, by, 62, bh };
            Rect btn_forge = L_.compact ? Rect{ 100, by, 214, bh } : Rect{ 150, by, 318, bh };
            if (btn_prev.contains(x, y)) { deck_view_page_ = (deck_view_page_ + total_pages - 1) % total_pages; AudioSynth::instance().play(SfxId::UI_TAP); return; }
            if (btn_next.contains(x, y)) { deck_view_page_ = (deck_view_page_ + 1) % total_pages; AudioSynth::instance().play(SfxId::UI_TAP); return; }
            if (btn_forge.contains(x, y)) { AudioSynth::instance().play(SfxId::CARD_SELECT); beginPlayerInitWizard(now_ms, true); return; }
        } else {
            Rect btn_forge = L_.compact ? Rect{ 8, by, L_.w - 16, bh } : Rect{ 12, by, L_.w - 24, bh };
            if (btn_forge.contains(x, y)) { AudioSynth::instance().play(SfxId::CARD_SELECT); beginPlayerInitWizard(now_ms, true); return; }
        }
    }
}

// ============================================================================
// NFC Player Card Initialization Wizard Handlers
// ============================================================================
void PulseClashUi::handleInitAskTap(int x, int y, uint32_t now_ms) {
    Rect btn_yes = L_.compact ? Rect{ 24, 148, 272, 38 } : Rect{ 44, 306, 392, 66 };
    Rect btn_no  = L_.compact ? Rect{ 24, 194, 272, 32 } : Rect{ 44, 388, 392, 54 };
    if (btn_yes.contains(x, y)) {
        AudioSynth::instance().play(SfxId::TURN_START);
        screen_ = ScreenMode::NAME_INPUT;
        return;
    }
    if (btn_no.contains(x, y)) {
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        screen_ = return_screen_;
        (void)now_ms;
    }
}

void PulseClashUi::handleNameInputTap(int x, int y, uint32_t now_ms) {
    // Quick presets row
    int py = L_.compact ? 64 : 132;
    int ph = L_.compact ? 24 : 40;
    int pw = (L_.w - (L_.compact ? 24 : 36) - 3 * 6) / 4;
    int px0 = L_.compact ? 12 : 18;
    for (int i = 0; i < 4; ++i) {
        Rect r = { px0 + i * (pw + 6), py, pw, ph };
        if (r.contains(x, y)) {
            snprintf(draft_profile_.name, sizeof(draft_profile_.name), "%s", namePreset(i));
            AudioSynth::instance().play(SfxId::CARD_SELECT);
            return;
        }
    }

    // Touch keyboard (3 rows of alphanumeric keys + Backspace)
    static const char* kRows[3] = {
        "ABCDEFGHIJ",
        "KLMNOPQRST",
        "UVWXYZ0123"
    };
    int ky0 = L_.compact ? 94 : 188;
    int kh  = L_.compact ? 28 : 48;
    int kgap = L_.compact ? 3 : 5;
    int kw  = (L_.w - (L_.compact ? 16 : 24) - 9 * kgap) / 10;
    int kx0 = (L_.w - (10 * kw + 9 * kgap)) / 2;

    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 10; ++col) {
            Rect r = { kx0 + col * (kw + kgap), ky0 + row * (kh + kgap), kw, kh };
            if (r.contains(x, y)) {
                size_t len = strlen(draft_profile_.name);
                if (len + 1 < kPlayerNameMaxLen) {
                    draft_profile_.name[len] = kRows[row][col];
                    draft_profile_.name[len + 1] = '\0';
                    AudioSynth::instance().play(SfxId::UI_TAP);
                }
                return;
            }
        }
    }

    // Extra row: 4 5 6 7 8 9 - _ [清] [删]
    static const char kRow4[8] = { '4', '5', '6', '7', '8', '9', '-', '_' };
    int r4y = ky0 + 3 * (kh + kgap);
    for (int col = 0; col < 8; ++col) {
        Rect r = { kx0 + col * (kw + kgap), r4y, kw, kh };
        if (r.contains(x, y)) {
            size_t len = strlen(draft_profile_.name);
            if (len + 1 < kPlayerNameMaxLen) {
                draft_profile_.name[len] = kRow4[col];
                draft_profile_.name[len + 1] = '\0';
                AudioSynth::instance().play(SfxId::UI_TAP);
            }
            return;
        }
    }
    Rect btn_clr = { kx0 + 8 * (kw + kgap), r4y, kw, kh };
    Rect btn_del = { kx0 + 9 * (kw + kgap), r4y, kw, kh };
    if (btn_clr.contains(x, y)) {
        draft_profile_.name[0] = '\0';
        AudioSynth::instance().play(SfxId::UI_TAP);
        return;
    }
    if (btn_del.contains(x, y)) {
        size_t len = strlen(draft_profile_.name);
        if (len > 0) {
            // Trim full UTF-8 char
            do { len--; } while (len > 0 && (static_cast<uint8_t>(draft_profile_.name[len]) & 0xC0) == 0x80);
            draft_profile_.name[len] = '\0';
            AudioSynth::instance().play(SfxId::UI_TAP);
        }
        return;
    }

    // Bottom actions: Back | Next (Generate 5 gift packs!)
    Rect btn_back = L_.compact ? Rect{ 8, 212, 86, 24 } : Rect{ 14, 412, 128, 56 };
    Rect btn_next = L_.compact ? Rect{ 102, 212, 210, 24 } : Rect{ 154, 412, 312, 56 };
    if (btn_back.contains(x, y)) {
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        screen_ = return_screen_;
        return;
    }
    if (btn_next.contains(x, y)) {
        if (draft_profile_.name[0] == '\0') {
            snprintf(draft_profile_.name, sizeof(draft_profile_.name), "M5HERO");
        }
        generateStarter5Packs(draft_profile_, now_ms ^ last_nfc_ev_.uid_hash ^ 0x57AC8888u);
        opened_packs_mask_ = 0;
        view_pack_idx_ = 0;
        AudioSynth::instance().play(SfxId::TURN_START);
        screen_ = ScreenMode::PACK_OPEN;
    }
}

void PulseClashUi::handlePackOpenTap(int x, int y, uint32_t now_ms) {
    // 5 Pack selector tabs across the top
    int ty = L_.compact ? 28 : 54;
    int th = L_.compact ? 24 : 42;
    int gap = L_.compact ? 4 : 6;
    int tw = (L_.w - (L_.compact ? 16 : 24) - 4 * gap) / 5;
    int tx0 = (L_.w - (5 * tw + 4 * gap)) / 2;
    for (int i = 0; i < kPacksPerInit; ++i) {
        Rect r = { tx0 + i * (tw + gap), ty, tw, th };
        if (r.contains(x, y)) {
            view_pack_idx_ = i;
            if ((opened_packs_mask_ & (1u << i)) == 0) {
                opened_packs_mask_ |= (1u << i);
                bool has_high = false;
                for (int k = 0; k < kCardsPerPack; ++k) {
                    CardShell sh = unpackCardShell(draft_profile_.collection[i * kCardsPerPack + k]);
                    if (sh == CardShell::RED || sh == CardShell::PURPLE) has_high = true;
                }
                AudioSynth::instance().play(has_high ? SfxId::VICTORY_FANFARE : SfxId::TABLE_SLAM);
                StackChanBody::instance().playMotion(BodyMotion::CARD_PLAY_NOD);
                StackChanBody::instance().triggerRgbBurst(has_high ? RgbEffect::TAUNT_GOLD : RgbEffect::SLAM_SHOCKWAVE, 700);
            } else {
                AudioSynth::instance().play(SfxId::CARD_SELECT);
            }
            return;
        }
    }

    bool all_open = (opened_packs_mask_ == 0x1Fu);
    bool cur_open = (opened_packs_mask_ & (1u << view_pack_idx_)) != 0;

    // Tap big sealed pack in center to tear it open!
    Rect stage = L_.compact ? Rect{ 12, 56, L_.w - 24, 146 } : Rect{ 14, 106, L_.w - 28, 294 };
    if (!cur_open && stage.contains(x, y)) {
        opened_packs_mask_ |= (1u << view_pack_idx_);
        bool has_high = false;
        for (int k = 0; k < kCardsPerPack; ++k) {
            CardShell sh = unpackCardShell(draft_profile_.collection[view_pack_idx_ * kCardsPerPack + k]);
            if (sh == CardShell::RED || sh == CardShell::PURPLE) has_high = true;
        }
        AudioSynth::instance().play(has_high ? SfxId::VICTORY_FANFARE : SfxId::TABLE_SLAM);
        StackChanBody::instance().playMotion(BodyMotion::CARD_PLAY_NOD);
        StackChanBody::instance().triggerRgbBurst(has_high ? RgbEffect::TAUNT_GOLD : RgbEffect::SLAM_SHOCKWAVE, 750);
        return;
    }

    // Bottom buttons
    Rect btn_left  = L_.compact ? Rect{ 8, 208, 146, 26 } : Rect{ 14, 412, 216, 56 };
    Rect btn_right = L_.compact ? Rect{ 162, 208, 150, 26 } : Rect{ 244, 412, 222, 56 };
    if (btn_left.contains(x, y)) {
        if (!all_open) {
            // Open all 5 packs at once!
            opened_packs_mask_ = 0x1Fu;
            AudioSynth::instance().play(SfxId::VICTORY_FANFARE);
            StackChanBody::instance().playMotion(BodyMotion::CARD_PLAY_NOD);
            StackChanBody::instance().triggerRgbBurst(RgbEffect::VICTORY_RAINBOW, 900);
        } else {
            // Re-roll 5 packs for fun!
            generateStarter5Packs(draft_profile_, now_ms ^ 0xBEEF1234u);
            opened_packs_mask_ = 0x1Fu;
            AudioSynth::instance().play(SfxId::TABLE_SLAM);
        }
        return;
    }
    if (btn_right.contains(x, y)) {
        if (!all_open) {
            // Open next unopened pack
            for (int i = 0; i < kPacksPerInit; ++i) {
                if ((opened_packs_mask_ & (1u << i)) == 0) {
                    view_pack_idx_ = i;
                    opened_packs_mask_ |= (1u << i);
                    AudioSynth::instance().play(SfxId::TABLE_SLAM);
                    StackChanBody::instance().playMotion(BodyMotion::CARD_PLAY_NOD);
                    break;
                }
            }
        } else {
            // Proceed to 50-to-12 Deck Builder!
            if (draft_profile_.deck_count == 0) {
                autoBuildSmartDeck(draft_profile_);
            }
            deck_page_ = 0;
            AudioSynth::instance().play(SfxId::TURN_START);
            screen_ = ScreenMode::DECK_BUILD;
        }
    }
}

void PulseClashUi::handleDeckBuildTap(int x, int y, uint32_t now_ms) {
    // Top-left Back
    Rect btn_back = L_.compact ? Rect{ 4, 2, 58, 20 } : Rect{ 8, 6, 84, 34 };
    if (btn_back.contains(x, y)) {
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        screen_ = active_profile_.loaded ? ScreenMode::DECK_VIEW : ScreenMode::PACK_OPEN;
        lockInputs(now_ms, 220);
        return;
    }

    // 5x2 card grid (10 cards per page x 5 pages = 50 cards)
    int gx0 = L_.compact ? 6 : 12;
    int gy0 = L_.compact ? 26 : 54;
    int gap = L_.compact ? 3 : 6;
    int cw  = (L_.w - gx0 * 2 - 4 * gap) / 5;
    int ch  = L_.compact ? 84 : 168;
    for (int row = 0; row < 2; ++row) {
        for (int col = 0; col < 5; ++col) {
            int idx = deck_page_ * 10 + row * 5 + col;
            if (idx >= draft_profile_.collection_count) continue;
            Rect r = { gx0 + col * (cw + gap), gy0 + row * (ch + gap), cw, ch };
            if (r.contains(x, y)) {
                bool was_in = draft_profile_.isInDeck(idx);
                if (draft_profile_.toggleDeckCard(idx)) {
                    AudioSynth::instance().play(was_in ? SfxId::UI_TAP : SfxId::CARD_SELECT);
                } else {
                    showToast(tr("已选满 12 张，先点已选卡取消",
                                 "12 cards full — tap one to remove",
                                 "12枚選択済・タップで解除"),
                              Colors::kOrange, now_ms, 1300);
                }
                return;
            }
        }
    }

    // Bottom navigation & write bar
    int by = L_.compact ? 204 : 412;
    int bh = L_.compact ? 30 : 56;
    Rect btn_prev  = L_.compact ? Rect{ 6, by, 44, bh }   : Rect{ 10, by, 68, bh };
    Rect btn_next  = L_.compact ? Rect{ 54, by, 44, bh }  : Rect{ 84, by, 68, bh };
    Rect btn_auto  = L_.compact ? Rect{ 104, by, 92, bh } : Rect{ 160, by, 132, bh };
    Rect btn_write = L_.compact ? Rect{ 202, by, 112, bh } : Rect{ 300, by, 170, bh };

    if (btn_prev.contains(x, y)) {
        deck_page_ = (deck_page_ + 4) % 5;
        AudioSynth::instance().play(SfxId::UI_TAP);
        return;
    }
    if (btn_next.contains(x, y)) {
        deck_page_ = (deck_page_ + 1) % 5;
        AudioSynth::instance().play(SfxId::UI_TAP);
        return;
    }
    if (btn_auto.contains(x, y)) {
        autoBuildSmartDeck(draft_profile_);
        AudioSynth::instance().play(SfxId::TURN_START);
        showToast(tr("已智能配好 12 张均衡卡组！",
                     "Auto-built balanced 12-card deck!",
                     "バランス良い12枚を自動編成！"),
                  Colors::kCyan, now_ms, 1500);
        return;
    }
    if (btn_write.contains(x, y)) {
        if (draft_profile_.deck_count < kPlayerDeckSize) {
            char msg[96];
            snprintf(msg, sizeof(msg),
                     tr("请选满 12 张卡 (当前 %u/12)",
                        "Pick 12 cards (%u/12 selected)",
                        "12枚選んでください (%u/12)"),
                     draft_profile_.deck_count);
            showToast(msg, Colors::kOrange, now_ms, 1500);
            return;
        }
        write_done_ok_ = false;
        NfcSt25r3916::instance().armWritePlayerProfile(draft_profile_);
        snprintf(nfc_status_line_, sizeof(nfc_status_line_), "%s",
                 tr("请再刷一次 NFC 卡完成写入与校验",
                    "Tap NFC card again to write & verify",
                    "もう一度NFCカードをかざして書込"));
        nfc_status_col_ = Colors::kOrange;
        AudioSynth::instance().play(SfxId::NFC_LOCKON);
        StackChanBody::instance().triggerRgbBurst(RgbEffect::NFC_RING, 1200);
        screen_ = ScreenMode::NFC_WRITE_CONFIRM;
    }
}

void PulseClashUi::handleWriteConfirmTap(int x, int y, uint32_t now_ms) {
    Rect btn_left  = L_.compact ? Rect{ 10, 202, 138, 30 } : Rect{ 16, 410, 196, 56 };
    Rect btn_right = L_.compact ? Rect{ 158, 202, 152, 30 } : Rect{ 226, 410, 238, 56 };
    if (btn_left.contains(x, y)) {
        NfcSt25r3916::instance().disarmWrite();
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        screen_ = ScreenMode::DECK_BUILD;
        return;
    }
    if (btn_right.contains(x, y)) {
        NfcSt25r3916::instance().disarmWrite();
        if (write_done_ok_) {
            startNewDuel(now_ms);
        } else {
            // Re-arm write or start duel directly with this deck in memory
            active_profile_ = draft_profile_;
            active_profile_.loaded = true;
            startNewDuel(now_ms);
        }
    }
}

// ============================================================================
// Main Screen Tap Dispatcher
// ============================================================================
void PulseClashUi::handleTapAt(int x, int y, uint32_t now_ms) {
    switch (screen_) {
        case ScreenMode::DECK_VIEW:         handleDeckViewTap(x, y, now_ms); return;
        case ScreenMode::NFC_INIT_ASK:      handleInitAskTap(x, y, now_ms); return;
        case ScreenMode::NAME_INPUT:        handleNameInputTap(x, y, now_ms); return;
        case ScreenMode::PACK_OPEN:         handlePackOpenTap(x, y, now_ms); return;
        case ScreenMode::DECK_BUILD:        handleDeckBuildTap(x, y, now_ms); return;
        case ScreenMode::NFC_WRITE_CONFIRM: handleWriteConfirmTap(x, y, now_ms); return;
        default: break;
    }

    if (screen_ == ScreenMode::TITLE) {
        if (titleLangBtn(L_).contains(x, y)) {
            auto& cfg = AppSettings::instance();
            i18n::cycleNext();
            cfg.language = i18n::current();
            cfg.applyAll();
            cfg.save();
            AudioSynth::instance().play(SfxId::CARD_SELECT);
            return;
        }
        if (titleGearBtn(L_).contains(x, y)) {
            openSettings(now_ms);
            return;
        }
        Rect btn_start = L_.compact ? Rect{ 30, 152, 260, 38 } : Rect{ 56, 314, 368, 62 };
        Rect btn_nfc   = L_.compact ? Rect{ 30, 196, 260, 34 } : Rect{ 56, 390, 368, 56 };
        if (btn_nfc.contains(x, y)) {
            return_screen_ = ScreenMode::TITLE;
            if (active_profile_.loaded) {
                enterMyDeckView(now_ms);
            } else {
                beginPlayerInitWizard(now_ms, true);
            }
            AudioSynth::instance().play(SfxId::CARD_SELECT);
            return;
        }
        if (btn_start.contains(x, y)) {
            startNewDuel(now_ms);
        }
        return;
    }

    if (screen_ == ScreenMode::GAME_OVER) {
        Rect btn_again = L_.compact ? Rect{ 24, 178, 152, 42 } : Rect{ 44, 364, 210, 62 };
        Rect btn_home  = L_.compact ? Rect{ 184, 178, 112, 42 } : Rect{ 270, 364, 166, 62 };
        if (btn_home.contains(x, y)) {
            screen_ = ScreenMode::TITLE;
            lockInputs(now_ms, 280);
            AudioSynth::instance().play(SfxId::CARD_SELECT);
        } else if (btn_again.contains(x, y)) {
            startNewDuel(now_ms);
        }
        return;
    }

    if (L_.turn_badge.contains(x, y)) {
        log_open_ = true;
        log_open_ms_ = now_ms;
        log_scroll_ = 0;
        lockInputs(now_ms, 220);
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        return;
    }

    // Duel Top Bar Buttons
    if (L_.btn_settings.contains(x, y)) {
        openSettings(now_ms);
        return;
    }
    if (L_.btn_exit.contains(x, y)) {
        exit_menu_open_ = true;
        exit_menu_open_ms_ = now_ms;
        lockInputs(now_ms, 220);
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        return;
    }
    if (L_.nfc_pill.contains(x, y)) {
        return_screen_ = ScreenMode::DUEL;
        enterMyDeckView(now_ms);
        AudioSynth::instance().play(SfxId::CARD_SELECT);
        return;
    }

    if (eng_.currentSeat() != 0 || eng_.isGameOver()) return;

    // End Turn / Cancel Targeting
    if (L_.btn_end_turn.contains(x, y)) {
        if (pending_card_hand_idx_ >= 0 || selected_attacker_slot_ >= 0) {
            pending_card_hand_idx_ = -1;
            selected_attacker_slot_ = -1;
            AudioSynth::instance().play(SfxId::CARD_SELECT);
            return;
        }
        inspect_hand_idx_ = -1;
        eng_.endTurn(0);
        drainEngineEvents(now_ms);
        next_bot_step_ms_ = now_ms + 700;
        return;
    }

    // Pending targeted spell / attachment
    if (pending_card_hand_idx_ >= 0) {
        const auto& h = eng_.hand(0);
        if (pending_card_hand_idx_ >= static_cast<int>(h.size())) {
            pending_card_hand_idx_ = -1;
            return;
        }
        const auto& c = getCardDef(unpackCardId(h[pending_card_hand_idx_]));
        int chosen_slot = -1;
        if (cardNeedsFriendlyTarget(c)) {
            if (L_.player_board.contains(x, y)) {
                const auto& pb = eng_.board(0);
                for (int i = 0; i < static_cast<int>(pb.size()); ++i) {
                    if (boardUnitRect(L_.player_board, 0, i, static_cast<int>(pb.size())).contains(x, y)) {
                        chosen_slot = i;
                        break;
                    }
                }
            }
        } else {
            if (L_.enemy_board.contains(x, y)) {
                const auto& eb = eng_.board(1);
                for (int i = 0; i < static_cast<int>(eb.size()); ++i) {
                    if (boardUnitRect(L_.enemy_board, 1, i, static_cast<int>(eb.size())).contains(x, y)) {
                        chosen_slot = i;
                        break;
                    }
                }
            }
        }

        if (chosen_slot >= 0) {
            if (eng_.playCard(0, pending_card_hand_idx_, chosen_slot)) {
                pending_card_hand_idx_ = -1;
                inspect_hand_idx_ = -1;
                drainEngineEvents(now_ms);
            } else {
                showToast(tr("目标不符合条件", "Invalid target", "対象が条件外です"),
                          Colors::kRed, now_ms, 1200);
            }
        } else {
            pending_card_hand_idx_ = -1;
        }
        return;
    }

    // WAY 4 TO PLAY: Tap Card, then Tap Table (battlefield stage)!
    if (inspect_hand_idx_ >= 0 && L_.stage_box.contains(x, y) && !L_.player_plate.contains(x, y)) {
        const auto& h = eng_.hand(0);
        if (inspect_hand_idx_ < static_cast<int>(h.size())) {
            const auto& c = getCardDef(unpackCardId(h[inspect_hand_idx_]));
            int direct_slot = -1;
            if (cardNeedsEnemyTarget(c) && L_.enemy_board.contains(x, y)) {
                const auto& eb = eng_.board(1);
                for (int i = 0; i < static_cast<int>(eb.size()); ++i) {
                    if (boardUnitRect(L_.enemy_board, 1, i, static_cast<int>(eb.size())).contains(x, y)) {
                        direct_slot = i;
                        break;
                    }
                }
            } else if (cardNeedsFriendlyTarget(c) && L_.player_board.contains(x, y)) {
                const auto& pb = eng_.board(0);
                for (int i = 0; i < static_cast<int>(pb.size()); ++i) {
                    if (boardUnitRect(L_.player_board, 0, i, static_cast<int>(pb.size())).contains(x, y)) {
                        direct_slot = i;
                        break;
                    }
                }
            }
            tryPlayHandCard(inspect_hand_idx_, false, now_ms, direct_slot);
            return;
        }
        inspect_hand_idx_ = -1;
    }

    // Attack enemy unit or StackChan face when attacker is selected
    if (selected_attacker_slot_ >= 0) {
        if (L_.enemy_board.contains(x, y)) {
            const auto& eb = eng_.board(1);
            for (int i = 0; i < static_cast<int>(eb.size()); ++i) {
                if (boardUnitRect(L_.enemy_board, 1, i, static_cast<int>(eb.size())).contains(x, y)) {
                    if (eng_.attackUnit(0, selected_attacker_slot_, i)) {
                        selected_attacker_slot_ = -1;
                        drainEngineEvents(now_ms);
                    } else {
                        showToast(tr("必须先攻击护卫！", "Must attack Guard first!", "まずガードを攻撃！"),
                                  Colors::kOrange, now_ms, 1300);
                    }
                    return;
                }
            }
        }
        if (L_.enemy_avatar.contains(x, y) || L_.enemy_plate.contains(x, y)) {
            if (eng_.attackBase(0, selected_attacker_slot_)) {
                selected_attacker_slot_ = -1;
                drainEngineEvents(now_ms);
            } else {
                showToast(tr("对方有护卫挡在前面！", "Blocked by enemy Guard!", "敵ガードが守っている！"),
                          Colors::kOrange, now_ms, 1300);
            }
            return;
        }
    }

    // Tap player unit to select attacker
    if (L_.player_board.contains(x, y)) {
        const auto& pb = eng_.board(0);
        for (int i = 0; i < static_cast<int>(pb.size()); ++i) {
            if (boardUnitRect(L_.player_board, 0, i, static_cast<int>(pb.size())).contains(x, y)) {
                if (!eng_.canUnitAttack(0, i)) {
                    showToast(pb[i].frozen ? tr("已冰冻", "Frozen", "凍結中")
                              : (pb[i].attacked ? tr("已攻击", "Already attacked", "攻撃済み")
                                                : tr("下回合可攻击", "Ready next turn", "次ターン攻撃可")),
                              Colors::kGray, now_ms, 1100);
                    return;
                }
                if (selected_attacker_slot_ == i && eng_.board(1).empty()) {
                    if (eng_.attackBase(0, i)) {
                        selected_attacker_slot_ = -1;
                        drainEngineEvents(now_ms);
                    }
                    return;
                }
                selected_attacker_slot_ = i;
                inspect_hand_idx_ = -1;
                AudioSynth::instance().play(SfxId::CARD_SELECT);
                return;
            }
        }
    }

    selected_attacker_slot_ = -1;
    inspect_hand_idx_ = -1;
}

// ============================================================================
// Frame Update (Hold-to-Play, Optional Countdown, Bot AI)
// ============================================================================
void PulseClashUi::handleLogTouch(int x, int y, bool is_drag, uint32_t now_ms) {
    const int pad = L_.compact ? 6 : 12;
    const int pw  = L_.w - pad * 2;
    const int ph  = L_.h - pad * 2;
    const int px  = pad;
    const int py  = pad;

    const int visible_rows = L_.compact ? 4 : 6;
    const int row_h = L_.compact ? 38 : 56;
    const int max_scroll = std::max(0, battle_log_count_ - visible_rows);

    Rect list_area = L_.compact
        ? Rect{ px + 6, py + 30, pw - 12, ph - 66 }
        : Rect{ px + 14, py + 56, pw - 28, ph - 116 };

    if (!is_drag) {
        log_drag_start_y_ = y;
        log_drag_start_scroll_ = log_scroll_;

        Rect close_btn = L_.compact
            ? Rect{ px + pw - 36, py + 4, 30, 22 }
            : Rect{ px + pw - 54, py + 10, 44, 36 };
        Rect btn_up   = L_.compact ? Rect{ px + 8, py + ph - 30, 62, 24 }  : Rect{ px + 14, py + ph - 52, 86, 42 };
        Rect btn_down = L_.compact ? Rect{ px + 76, py + ph - 30, 62, 24 } : Rect{ px + 108, py + ph - 52, 86, 42 };
        Rect btn_ok   = L_.compact ? Rect{ px + pw - 96, py + ph - 30, 88, 24 }
                                   : Rect{ px + pw - 148, py + ph - 52, 134, 42 };

        if (close_btn.contains(x, y) || btn_ok.contains(x, y)) {
            log_open_ = false;
            lockInputs(now_ms, 260);
            AudioSynth::instance().play(SfxId::CARD_SELECT);
            return;
        }
        if (btn_up.contains(x, y)) {
            log_scroll_ = std::max(0, log_scroll_ - 2);
            AudioSynth::instance().play(SfxId::UI_TAP);
            return;
        }
        if (btn_down.contains(x, y)) {
            log_scroll_ = std::min(max_scroll, log_scroll_ + 2);
            AudioSynth::instance().play(SfxId::UI_TAP);
            return;
        }
    } else if (list_area.contains(x, y) && max_scroll > 0) {
        // Natural touch drag scrolling: drag up to inspect older entries
        int delta_rows = (log_drag_start_y_ - y) / std::max(24, row_h / 2);
        log_scroll_ = std::clamp(log_drag_start_scroll_ + delta_rows, 0, max_scroll);
    }
}

void PulseClashUi::update(uint32_t now_ms) {
    uint32_t dt_ms = (last_update_ms_ > 0 && now_ms >= last_update_ms_) ? (now_ms - last_update_ms_) : 0;
    last_update_ms_ = now_ms;

    if (play_banner_.active &&
        now_ms - play_banner_.start_ms >= (play_banner_.hold_ms + play_banner_.fly_ms)) {
        play_banner_.active = false;
        turn_badge_pulse_until_ms_ = now_ms + 300;
    }

    // Pause turn countdown cleanly while any overlay or deck viewer is open!
    if (settings_open_ || log_open_ || exit_menu_open_ ||
        (screen_ != ScreenMode::DUEL && return_screen_ == ScreenMode::DUEL)) {
        if (dt_ms > 0 && dt_ms < 2000) {
            player_turn_start_ms_ += dt_ms;
        }
        return;
    }
    if (screen_ != ScreenMode::DUEL) return;

    mood_.tick(eng_, now_ms);

    // WAY 2 TO PLAY: Hold-to-Play (按住手牌 >= 380ms 自动出牌 — NEVER triggers while horizontal scrolling!)
    if (was_pressed_ && drag_hand_idx_ >= 0 && !hold_fired_ &&
        drag_axis_ == DragAxis::NONE &&
        eng_.currentSeat() == 0 && !eng_.isGameOver() &&
        std::abs(last_x_ - press_x_) < 12 && std::abs(last_y_ - press_y_) < 14 &&
        (now_ms - press_ms_ >= 380)) {
        int idx = drag_hand_idx_;
        hold_fired_ = true;
        drag_hand_idx_ = -1;
        drag_hand_dy_ = 0;
        last_tap_hand_idx_ = -1;
        tryPlayHandCard(idx, false, now_ms);
        return;
    }

    // Optional player turn countdown (0=OFF, 15=15s, 30=30s)
    const uint8_t limit_sec = AppSettings::instance().turn_timer_sec;
    if (limit_sec > 0 && eng_.currentSeat() == 0 && !eng_.isGameOver()) {
        uint32_t elapsed_ms = (now_ms >= player_turn_start_ms_) ? (now_ms - player_turn_start_ms_) : 0u;
        uint32_t limit_ms = static_cast<uint32_t>(limit_sec) * 1000u;
        int rem = (elapsed_ms >= limit_ms) ? 0 : static_cast<int>((limit_ms - elapsed_ms + 999u) / 1000u);
        if (rem <= 5 && rem >= 1 && rem != last_timer_beep_sec_) {
            last_timer_beep_sec_ = rem;
            AudioSynth::instance().play(SfxId::UI_TAP);
        }
        if (elapsed_ms >= limit_ms) {
            drag_hand_idx_ = -1;
            drag_unit_slot_ = -1;
            pending_card_hand_idx_ = -1;
            selected_attacker_slot_ = -1;
            inspect_hand_idx_ = -1;
            AudioSynth::instance().play(SfxId::PANIC_GASP);
            pushBattleLog(2, -1, CardShell::GREEN,
                          tr("回合倒计时结束，自动切换对手回合", "Turn timer expired — rival's turn", "時間切れ・相手ターンへ"));
            eng_.endTurn(0);
            drainEngineEvents(now_ms);
            next_bot_step_ms_ = now_ms + 750;
            showToast(tr("倒计时结束，切换对手回合", "Time's up — rival's turn", "時間切れ・相手ターンへ"),
                      Colors::kOrange, now_ms, 1600);
            return;
        }
    }

    // Step Bot AI cleanly one action at a time (ONLY on opponent's turn!)
    if (eng_.currentSeat() == 1 && !eng_.isGameOver() && !play_banner_.active) {
        if (now_ms >= next_bot_step_ms_) {
            BotAction act = eng_.planNextBotAction();
            bool did_more = true;
            switch (act.op) {
                case BotAction::Op::PLAY_CARD:
                    eng_.playCard(1, act.hand_idx, act.target_slot);
                    break;
                case BotAction::Op::ATTACK_UNIT:
                    eng_.attackUnit(1, act.from_slot, act.target_slot);
                    break;
                case BotAction::Op::ATTACK_BASE:
                    eng_.attackBase(1, act.from_slot);
                    break;
                case BotAction::Op::END_TURN:
                default:
                    eng_.endTurn(1);
                    did_more = false;
                    break;
            }
            drainEngineEvents(now_ms);
            next_bot_step_ms_ = now_ms + (did_more ? 780 : 500);
        }
    }
}

void PulseClashUi::render(GfxCanvas& g, uint32_t now_ms) {
    int ox = 0, oy = 0;
    if (now_ms < shake_until_ms_ && shake_amp_ > 0) {
        uint32_t s = now_ms * 1103515245u + 12345u;
        ox = static_cast<int>((s >> 16) % (shake_amp_ * 2 + 1)) - shake_amp_;
        oy = static_cast<int>((s >> 24) % (shake_amp_ * 2 + 1)) - shake_amp_;
    }
    g.setOriginOffset(ox, oy);

    switch (screen_) {
        case ScreenMode::TITLE:             renderTitle(g, now_ms); break;
        case ScreenMode::DUEL:              renderDuel(g, now_ms); break;
        case ScreenMode::GAME_OVER:         renderGameOver(g, now_ms); break;
        case ScreenMode::DECK_VIEW:         renderDeckView(g, now_ms); break;
        case ScreenMode::NFC_INIT_ASK:      renderInitAsk(g, now_ms); break;
        case ScreenMode::NAME_INPUT:        renderNameInput(g, now_ms); break;
        case ScreenMode::PACK_OPEN:         renderPackOpen(g, now_ms); break;
        case ScreenMode::DECK_BUILD:        renderDeckBuild(g, now_ms); break;
        case ScreenMode::NFC_WRITE_CONFIRM: renderWriteConfirm(g, now_ms); break;
    }

    if (settings_open_) {
        g.setOriginOffset(0, 0);
        renderSettingsOverlay(g, now_ms);
    } else if (exit_menu_open_) {
        g.setOriginOffset(0, 0);
        renderExitMenuOverlay(g, now_ms);
    } else if (log_open_) {
        g.setOriginOffset(0, 0);
        renderBattleLogOverlay(g, now_ms);
    }

    if (now_ms < toast_.until_ms && toast_.text[0]) {
        g.setOriginOffset(0, 0);
        const BitmapFont& f = L_.compact ? g_font16 : g_font20;
        int tw = g.measureText(f, toast_.text);
        int bw = std::min(L_.w - 20, tw + 28);
        int bh = L_.compact ? 26 : 36;
        int bx = (L_.w - bw) / 2;
        int by = L_.compact ? 26 : 46;
        g.drawHardShadowPanel(bx, by, bw, bh, 10, Colors::kPanelDark, toast_.color, Colors::kShadow, 2, 3);
        g.drawTextCenteredXY(f, L_.w / 2, by + bh / 2, toast_.text, Colors::kWhite, false);
    }

    g.setOriginOffset(0, 0);
}

// ============================================================================
// Concept C Cozy Tabletop Molded-Plastic Collectible Card Renderer
// - Outer shell = CardputerZero Green / Blue / Purple / Red molded plastic!
// - Interior = Warm pastel cream by card kind (high contrast on 2.64" LCD!)
// - Center = Baked HD 3D toy M5 hardware / skill sprite
// - Corners = Gold Coin Cost (TL), Gold ATK (BL), Coral HP (BR)
// ============================================================================
void PulseClashUi::drawCollectibleCard(GfxCanvas& g, const Rect& r, uint8_t card_id, CardShell shell,
                                       bool playable, bool highlighted, bool selected_check,
                                       float hold_progress, bool compact_tile) const {
    const auto& c = getCardDef(card_id);
    uint16_t sc = shellColor(shell);
    uint16_t shell_col = playable ? sc : GfxCanvas::blend(Colors::kCozyTray, sc, 115);
    uint16_t bg_col    = playable ? kindBgColor(c.kind) : rgb565(202, 206, 204);

    const bool sleek_h = (r.h <= 106);
    const int rad = compact_tile ? 8 : 11;
    const int shell_thick = compact_tile ? 3 : 5;

    // Radiant golden aura around lifted / selected / collector cards
    if (highlighted || selected_check) {
        g.fillRoundRectAlpha(r.x - 3, r.y - 3, r.w + 6, r.h + 6, rad + 3, Colors::kCozyGold, 150);
    }

    // 1. Molded plastic outer casing with soft Switch drop shadow & subtle 3D bottom lip
    g.drawSoftShadowPanel(r.x, r.y, r.w, r.h, rad,
                          shell_col,
                          (highlighted || selected_check) ? Colors::kCozyGold : GfxCanvas::blend(shell_col, Colors::kBlack, 65),
                          (highlighted || selected_check) ? 2 : 1,
                          highlighted ? 5 : 3);

    // Soft glossy top plastic rim highlight
    g.fillRect(r.x + rad, r.y + 2, std::max(0, r.w - rad * 2), 2, GfxCanvas::blend(shell_col, Colors::kWhite, 95));

    // 2. Warm pastel-cream recessed card face (zero "主控/配件/技能" text clutter!)
    Rect in = { r.x + shell_thick, r.y + shell_thick, r.w - shell_thick * 2, r.h - shell_thick * 2 };
    g.fillRoundRect(in.x, in.y, in.w, in.h, compact_tile ? 5 : 7, bg_col);

    // 3. Adaptive vertical layout tuned for CoreP4X 2.64" (+2px larger card typography!)
    const char* cname = c.name();
    const bool tiny_card = (r.h <= 70 || r.w < 72);
    const BitmapFont& fn = (!tiny_card && r.h >= 128 && g.measureText(g_font20, cname) <= in.w - 4)
                         ? g_font20
                         : ((!tiny_card && g.measureText(g_font18, cname) <= in.w - 4) ? g_font18 : g_font16);
    int sh = tiny_card ? 14 : (r.h >= 94 ? 21 : 19);
    int sw = tiny_card ? 18 : (r.w >= 86 ? 26 : 23);
    int bottom_res = (c.kind == CardKind::MAIN) ? (sh + 2) : (sleek_h ? 5 : 7);
    int name_cy = r.y + r.h - bottom_res - fn.px_size / 2 - 1;
    int name_top = name_cy - fn.px_size / 2;

    int icon_top = in.y + 1;
    int icon_bot = name_top - 1;
    int avail_h  = std::max(14, icon_bot - icon_top);
    int max_icon = compact_tile ? 46 : (sleek_h ? 48 : 56);
    int icon_sz  = std::clamp(std::min(avail_h - 2, in.w - 8), 14, max_icon);
    int icon_cy  = icon_top + avail_h / 2;
    VectorArt::drawCardGadgetIcon(g, in.cx(), icon_cy, icon_sz, c, shell_col);

    // 4. Crisp dark-charcoal card name optically centered on warm cream face!
    uint16_t name_col = playable ? Colors::kCozyInk : Colors::kGrayDark;
    int nw = g.measureText(fn, cname);
    if (nw <= in.w - 4) {
        g.drawTextCenteredXY(fn, in.cx(), name_cy, cname, name_col, false);
    } else {
        g.drawTextVCenteredClipped(fn, in.x + 2, name_cy, in.w - 4, cname, name_col, false);
    }

    // 5. Concept C Gold Coin Cost Badge (Top-Left, +2px bold high-legibility!)
    int coin_r = tiny_card ? 9 : (r.w >= 86 ? 11 : 10);
    int coin_cx = r.x + coin_r - 1;
    int coin_cy = r.y + coin_r - 1;
    uint16_t coin_fill = playable ? Colors::kCozyGold : Colors::kGray;
    uint16_t coin_rim  = playable ? Colors::kCozyGoldDk : Colors::kGrayDark;
    g.fillCircle(coin_cx + 1, coin_cy + 2, coin_r, Colors::kShadow);
    g.fillCircle(coin_cx, coin_cy, coin_r, coin_fill);
    g.drawCircle(coin_cx, coin_cy, coin_r, coin_rim, 2);
    char num[8];
    snprintf(num, sizeof(num), "%d", c.cost);
    const BitmapFont& f_cost = (coin_r >= 11) ? g_font20 : (tiny_card ? g_font16 : g_font18);
    g.drawTextCenteredXY(f_cost, coin_cx, coin_cy, num, Colors::kCozyInk, false);

    // Top-right: Deck check badge OR Guard shield icon
    if (selected_check) {
        g.fillCircle(r.x + r.w - 11, r.y + 11, 9, Colors::kCozyGold);
        g.drawCircle(r.x + r.w - 11, r.y + 11, 9, Colors::kCozyGoldDk, 1);
        g.drawTextCenteredXY(g_font16, r.x + r.w - 11, r.y + 11, "✓", Colors::kCozyInk, false);
    } else if (c.guard) {
        VectorArt::drawShieldIcon(g, r.x + r.w - 12, r.y + 12, (compact_tile || sleek_h) ? 5 : 6, Colors::kBlue);
    }

    // Bottom-left (Yellow ATK) & Bottom-right (Coral HP) badges ONLY for Main units!
    if (c.kind == CardKind::MAIN) {
        int atk = c.attack + shellAtkBonus(shell);
        int hp  = c.durability + shellHpBonus(shell);
        uint16_t atk_bg = (shellAtkBonus(shell) > 0) ? Colors::kCozyOrange : Colors::kCozyGold;
        uint16_t hp_bg  = (shellHpBonus(shell) > 0)  ? Colors::kCozyMint   : Colors::kCozyCoral;
        const BitmapFont& f_stat = tiny_card ? g_font16 : g_font18;
        int chip_y = r.y + r.h - sh - 2;

        // Bottom-left: Attack chip
        g.fillRoundRect(r.x + 2, chip_y, sw, sh, 5, atk_bg);
        g.drawRoundRect(r.x + 2, chip_y, sw, sh, 5, GfxCanvas::blend(atk_bg, Colors::kBlack, 70), 1);
        snprintf(num, sizeof(num), "%d", atk);
        g.drawTextCenteredXY(f_stat, r.x + 2 + sw / 2, chip_y + sh / 2, num, Colors::kCozyInk, false);

        // Bottom-right: HP chip
        g.fillRoundRect(r.x + r.w - sw - 2, chip_y, sw, sh, 5, hp_bg);
        g.drawRoundRect(r.x + r.w - sw - 2, chip_y, sw, sh, 5, GfxCanvas::blend(hp_bg, Colors::kBlack, 70), 1);
        snprintf(num, sizeof(num), "%d", hp);
        g.drawTextCenteredXY(f_stat, r.x + r.w - sw / 2 - 2, chip_y + sh / 2, num, Colors::kCozyInk, false);
    }

    // 6. Hold-to-Play live charge bar along top rim
    if (hold_progress > 0.06f) {
        int pw = static_cast<int>((r.w - 14) * std::clamp(hold_progress, 0.0f, 1.0f));
        g.fillRoundRect(r.x + 7, r.y + 1, pw, 4, 2, Colors::kCozyMint);
    }
}

// ============================================================================
// Title Screen (Concept C Cozy Cutting-Mat Tabletop + 3D Toy StackChan!)
// ============================================================================
void PulseClashUi::renderTitle(GfxCanvas& g, uint32_t now_ms) {
    if (!L_.compact) {
        g.blitRgb565(title_bg_ram_);
    } else {
        g.clear(Colors::kCozyMat);
        g.drawDotGrid(0, 0, L_.w, L_.h, 18, Colors::kCozyMatGrid);
    }

    Rect btn_lang = titleLangBtn(L_);
    g.drawSoftShadowPanel(btn_lang.x, btn_lang.y, btn_lang.w, btn_lang.h, 12,
                          Colors::kCozyIvory, Colors::kCozyMint, 2, 3);
    const BitmapFont& fl = L_.compact ? g_font16 : g_font20;
    g.drawTextCenteredXY(fl, btn_lang.cx(), btn_lang.cy(), i18n::codeShort(), Colors::kCozyInk, false);

    Rect btn_gear = titleGearBtn(L_);
    g.drawSoftShadowPanel(btn_gear.x, btn_gear.y, btn_gear.w, btn_gear.h, 12,
                          Colors::kCozyIvory, Colors::kPlateSub, 1, 3);
    VectorArt::drawGearIcon(g, btn_gear.cx(), btn_gear.cy(), L_.compact ? 7 : 10, Colors::kCozyInk);

    const int max_top_w = btn_lang.x - 26;
    if (active_profile_.loaded) {
        char pbuf[64];
        snprintf(pbuf, sizeof(pbuf), tr("玩家：%s", "PLAYER: %s", "プレイヤー: %s"), active_profile_.name);
        int pill_y = L_.compact ? 6 : 12;
        int pill_h = L_.compact ? 24 : 34;
        g.fillRoundRectAlpha(12, pill_y, std::min(max_top_w, g.measureText(fl, pbuf) + 20),
                             pill_h, 10, Colors::kCozyTray, 200);
        g.drawTextVCenteredClipped(fl, 22, pill_y + pill_h / 2, max_top_w - 16, pbuf, Colors::kCozyMint, false);
    } else {
        g.drawTextVCenteredClipped(fl, 22, L_.compact ? 18 : 29,
                                   max_top_w, L_.compact ? "CORES3" : "M5 · COREP4X", Colors::kCozyIvory, true);
    }

    // High-contrast Switch die-cut sticker main title (pops cleanly over the top spotlight!)
    g.drawTextOutlinedCentered(L_.compact ? g_font26 : g_font34, L_.w / 2, L_.compact ? 28 : 50,
                               tr("脉冲对决", "PULSE CLASH", "パルス対決"),
                               Colors::kWhite, rgb565(18, 30, 36), L_.compact ? 2 : 3,
                               Colors::kBlack, L_.compact ? 2 : 4);

    // Sleek subordinate dark-slate capsule pill for subtitle (clear visual hierarchy!)
    const char* sub_txt = tr("PULSE CLASH · STACKCHAN", "TABLETOP DUEL · STACKCHAN", "PULSE CLASH · スタックチャン");
    const BitmapFont& f_sub = g_font16;
    int sub_w = std::min(L_.w - 32, g.measureText(f_sub, sub_txt) + 24);
    int sub_h = L_.compact ? 18 : 24;
    int sub_y = L_.compact ? 60 : 96;
    g.fillRoundRectAlpha((L_.w - sub_w) / 2, sub_y, sub_w, sub_h, sub_h / 2, Colors::kCozyTray, 178);
    g.drawTextCenteredXY(f_sub, L_.w / 2, sub_y + sub_h / 2, sub_txt, Colors::kCozyGold, false);

    if (L_.compact) {
        int pad_cx = L_.w / 2, pad_cy = 132;
        g.fillEllipse(pad_cx, pad_cy, 64, 12, Colors::kCozyCoral);
        g.drawEllipse(pad_cx, pad_cy, 54, 9, Colors::kCozyMint, 2);
    }

    // 3D Toy StackChan standing right on the baked coral-mint coaster!
    Rect face = L_.compact
        ? Rect{ L_.w / 2 - 44, 80, 88, 56 }
        : Rect{ L_.w / 2 - 60, 134, 120, 112 };
    MangaFaceRenderer::draw(g, face, MangaExpr::IDLE_COOL, now_ms, gaze_x_, gaze_y_, false);

    // Tactile tangerine silicone Start button
    Rect btn_start = L_.compact ? Rect{ 30, 152, 260, 38 } : Rect{ 56, 314, 368, 62 };
    g.drawSoftShadowPanel(btn_start.x, btn_start.y, btn_start.w, btn_start.h, 16,
                          Colors::kCozyOrange, Colors::kCozyOrangeDk, 2, 4);
    g.fillRect(btn_start.x + 18, btn_start.y + 3, btn_start.w - 36, 3, GfxCanvas::blend(Colors::kCozyOrange, Colors::kWhite, 90));
    const BitmapFont& fs = L_.compact ? g_font20 : g_font26;
    g.drawTextCenteredXY(fs, btn_start.cx(), btn_start.cy(),
                         active_profile_.loaded
                             ? tr("用我的卡组开战", "Play My Deck", "マイデッキ対戦")
                             : tr("开始对战", "Start Duel", "対戦スタート"),
                         Colors::kWhite, true);

    // Warm cream ivory NFC Player Card / My Deck button (shows tapped user's name!)
    Rect btn_nfc = L_.compact ? Rect{ 30, 196, 260, 34 } : Rect{ 56, 390, 368, 56 };
    g.drawSoftShadowPanel(btn_nfc.x, btn_nfc.y, btn_nfc.w, btn_nfc.h, 16,
                          Colors::kCozyIvory, Colors::kCozyMint, 2, 4);
    VectorArt::drawNfcWaveIcon(g, btn_nfc.x + (L_.compact ? 26 : 38), btn_nfc.cy(), L_.compact ? 8 : 11, Colors::kCozyMat);
    char nfc_lbl[80];
    if (active_profile_.loaded) {
        snprintf(nfc_lbl, sizeof(nfc_lbl),
                 tr("%s · 查看我的牌组", "%s · My Deck", "%s · マイデッキ"),
                 active_profile_.name);
    } else {
        snprintf(nfc_lbl, sizeof(nfc_lbl), "%s",
                 tr("玩家制卡 (刷卡/送50张卡)", "NFC Card Studio (50 Free)", "NFCカード作成 (50枚進呈)"));
    }
    const BitmapFont& fn = (!L_.compact && g.measureText(g_font20, nfc_lbl) <= btn_nfc.w - 64) ? g_font20 : g_font16;
    g.drawTextCenteredXY(fn, btn_nfc.cx() + 14, btn_nfc.cy(), nfc_lbl, Colors::kCozyInk, false);
}

// ============================================================================
// Duel Arena (Concept C Cozy Cutting-Mat Tabletop — Tuned for 2.64" Readability)
// ============================================================================
void PulseClashUi::renderTopBar(GfxCanvas& g, uint32_t now_ms) {
    if (!L_.compact) {
        // Sleek floating dark-slate pill bar nestled over the walnut top bezel
        g.fillRoundRectAlpha(6, 3, L_.w - 12, 38, 19, Colors::kCozyTray, 224);
        g.drawRoundRect(6, 3, L_.w - 12, 38, 19, rgb565(64, 88, 96), 1);
    } else {
        g.fillRect(L_.top_bar.x, L_.top_bar.y, L_.top_bar.w, L_.top_bar.h, Colors::kCozyTray);
    }

    const BitmapFont& f = L_.compact ? g_font16 : g_font20;
    const int pill_r = L_.compact ? 9 : 15;

    bool my_turn = (eng_.currentSeat() == 0);
    uint16_t tfill = my_turn ? Colors::kCozyMint : Colors::kCozyCoral;
    char tbuf[48];
    const uint8_t limit_sec = AppSettings::instance().turn_timer_sec;
    bool timer_active = (my_turn && limit_sec > 0 && !eng_.isGameOver());
    float timer_frac = 1.0f;
    uint16_t txt_col = Colors::kCozyInk;
    if (timer_active) {
        uint32_t elapsed_ms = (now_ms >= player_turn_start_ms_) ? (now_ms - player_turn_start_ms_) : 0u;
        uint32_t limit_ms = static_cast<uint32_t>(limit_sec) * 1000u;
        uint32_t rem_ms = (elapsed_ms >= limit_ms) ? 0u : (limit_ms - elapsed_ms);
        timer_frac = static_cast<float>(rem_ms) / static_cast<float>(limit_ms);
        int rem = static_cast<int>((rem_ms + 999u) / 1000u);
        if (rem <= 5) {
            tfill = (((now_ms / 220) & 1) == 0) ? Colors::kRed : Colors::kCozyCoral;
            txt_col = Colors::kWhite;
        } else if (rem <= 10) {
            tfill = Colors::kCozyGold;
        }
        snprintf(tbuf, sizeof(tbuf),
                 L_.compact ? tr("我方 %ds", "You %ds", "自分 %ds")
                            : tr("我方 %ds", "You %ds", "自分 %ds"), rem);
    } else if (my_turn) {
        snprintf(tbuf, sizeof(tbuf),
                 L_.compact ? tr("我方 T%d", "You T%d", "自分 T%d")
                            : tr("我方回合 T%d", "Your Turn T%d", "自分ターン T%d"),
                 eng_.turnNumber());
    } else {
        snprintf(tbuf, sizeof(tbuf),
                 L_.compact ? tr("对手 T%d", "Rival T%d", "相手 T%d")
                            : tr("对手回合 T%d", "Rival T%d", "相手ターン T%d"),
                 eng_.turnNumber());
    }
    if (timer_active) {
        // Live draining countdown progress pill!
        g.fillRoundRect(L_.turn_badge.x, L_.turn_badge.y, L_.turn_badge.w, L_.turn_badge.h, pill_r, rgb565(34, 52, 58));
        int fill_w = static_cast<int>(L_.turn_badge.w * std::clamp(timer_frac, 0.0f, 1.0f));
        if (fill_w > 6) {
            g.fillRoundRect(L_.turn_badge.x, L_.turn_badge.y, fill_w, L_.turn_badge.h,
                            std::min(pill_r, fill_w / 2), tfill);
        }
        g.drawRoundRect(L_.turn_badge.x, L_.turn_badge.y, L_.turn_badge.w, L_.turn_badge.h, pill_r, tfill, 2);
        if (timer_frac < 0.48f) txt_col = Colors::kCozyIvoryHi;
    } else {
        g.fillRoundRect(L_.turn_badge.x, L_.turn_badge.y, L_.turn_badge.w, L_.turn_badge.h, pill_r, tfill);
    }
    const BitmapFont& ft = (g.measureText(f, tbuf) <= L_.turn_badge.w - 18) ? f : g_font16;
    g.drawTextCenteredXY(ft, L_.turn_badge.cx() - (battle_log_count_ > 0 ? 4 : 0),
                         L_.turn_badge.cy(), tbuf, txt_col, timer_active && txt_col != Colors::kCozyInk);
    // Subtle Battle Log dot + landing pulse ring on top-left Turn pill!
    if (battle_log_count_ > 0) {
        bool landing = (now_ms < turn_badge_pulse_until_ms_);
        if (landing) {
            g.drawRoundRect(L_.turn_badge.x - 2, L_.turn_badge.y - 2,
                            L_.turn_badge.w + 4, L_.turn_badge.h + 4, pill_r + 2, Colors::kCozyGold, 3);
        }
        g.fillCircle(L_.turn_badge.x + L_.turn_badge.w - 10, L_.turn_badge.cy(),
                     landing ? 5 : 3, landing ? Colors::kCozyGold : Colors::kCozyIvory);
    }

    bool nfc_hot = (now_ms - last_nfc_seen_ms_ < 2000 && last_nfc_seen_ms_ > 0);
    uint16_t ncol = (active_profile_.loaded || nfc_hot) ? Colors::kCozyMint
                  : (NfcSt25r3916::instance().isReady() ? Colors::kCozyIvory : Colors::kGray);
    g.fillRoundRect(L_.nfc_pill.x, L_.nfc_pill.y, L_.nfc_pill.w, L_.nfc_pill.h, pill_r, rgb565(46, 64, 72));
    g.drawRoundRect(L_.nfc_pill.x, L_.nfc_pill.y, L_.nfc_pill.w, L_.nfc_pill.h, pill_r,
                    (active_profile_.loaded || nfc_hot) ? Colors::kCozyMint : rgb565(84, 106, 114),
                    active_profile_.loaded ? 2 : 1);
    VectorArt::drawNfcWaveIcon(g, L_.nfc_pill.x + (L_.compact ? 14 : 20), L_.nfc_pill.cy(), L_.compact ? 6 : 8, ncol);
    const char* nfc_txt = active_profile_.loaded
        ? active_profile_.name
        : (nfc_hot ? tr("已刷卡!", "NFC OK!", "読取OK!")
                   : tr("玩家制卡", "NFC Card", "NFC作成"));
    const BitmapFont& fnfc = (!L_.compact && g.measureText(g_font20, nfc_txt) <= L_.nfc_pill.w - 42) ? g_font20 : g_font16;
    g.drawTextVCenteredClipped(fnfc, L_.nfc_pill.x + (L_.compact ? 26 : 36), L_.nfc_pill.cy(),
                               L_.nfc_pill.w - (L_.compact ? 30 : 42), nfc_txt,
                               active_profile_.loaded ? Colors::kCozyMint : Colors::kCozyIvory, false);

    // Tactile round Exit & Settings buttons
    g.fillRoundRect(L_.btn_exit.x, L_.btn_exit.y, L_.btn_exit.w, L_.btn_exit.h, pill_r, rgb565(54, 72, 82));
    VectorArt::drawExitIcon(g, L_.btn_exit.cx(), L_.btn_exit.cy(), L_.compact ? 6 : 8, Colors::kCozyIvory);

    g.fillRoundRect(L_.btn_settings.x, L_.btn_settings.y, L_.btn_settings.w, L_.btn_settings.h, pill_r, rgb565(54, 72, 82));
    VectorArt::drawGearIcon(g, L_.btn_settings.cx(), L_.btn_settings.cy(), L_.compact ? 6 : 8, Colors::kCozyIvory);
}

void PulseClashUi::renderStatusPlate(GfxCanvas& g, const Rect& r, const char* name,
                                     int hp, int max_hp, int energy, int max_energy,
                                     const char* badge, uint16_t accent, bool is_enemy) {
    (void)badge;
    (void)accent;
    // Concept C warm cream-ivory rounded Switch status plaque — unified sleek 2-row layout!
    // Row 1: Name (left) + Rechargeable Battery Meter & Energy count (right)
    // Row 2: HP badge + Plump rounded HP bar + HP/MaxHP count (right)
    g.drawSoftShadowPanel(r.x, r.y, r.w, r.h, L_.compact ? 8 : 13, Colors::kCozyIvory, Colors::kPlateSub, 1, L_.compact ? 2 : 4);
    if (!L_.compact) {
        g.fillRect(r.x + 14, r.y + 1, r.w - 28, 2, Colors::kCozyIvoryHi);
    }

    const int pad_x = L_.compact ? 6 : 12;
    const int row1_cy = r.y + r.h * 28 / 100;
    const int row2_cy = r.y + r.h * 73 / 100;
    const BitmapFont& f_num  = L_.compact ? g_font16 : g_font18;
    const BitmapFont& f_name = L_.compact ? g_font16 : g_font18;

    // ---- Row 1: Character Name + Battery Energy ----
    char ebuf[16];
    snprintf(ebuf, sizeof(ebuf), "%d/%d", energy, max_energy);
    int ebuf_w = g.measureText(f_num, ebuf);
    int ebuf_x = r.x + r.w - pad_x - ebuf_w;
    g.drawTextVCentered(f_num, ebuf_x, row1_cy, ebuf, is_enemy ? Colors::kCozyInk : Colors::kCozyOrangeDk, false);

    int name_raw_w = g.measureText(f_name, name);
    int max_name_w = std::min(name_raw_w, r.w * 46 / 100);
    int batt_gap = L_.compact ? 4 : 6;
    int batt_avail = ebuf_x - batt_gap - (r.x + pad_x + max_name_w + batt_gap);
    int batt_w = std::clamp(batt_avail, L_.compact ? 36 : 56, L_.compact ? 58 : 96);
    int batt_h = L_.compact ? 12 : 18;
    int batt_x = ebuf_x - batt_gap - batt_w;
    VectorArt::drawBatteryMeter(g, batt_x, row1_cy - batt_h / 2, batt_w, batt_h, energy, max_energy);

    int name_clip_w = std::max(24, batt_x - batt_gap - (r.x + pad_x));
    g.drawTextVCenteredClipped(f_name, r.x + pad_x, row1_cy, name_clip_w, name, Colors::kCozyInk, false);

    // ---- Row 2: HP Badge + Rounded HP Bar + HP Value ----
    char hbuf[16];
    snprintf(hbuf, sizeof(hbuf), "%d/%d", hp, max_hp);
    int hbuf_w = g.measureText(f_num, hbuf);
    int hbuf_x = r.x + r.w - pad_x - hbuf_w;
    g.drawTextVCentered(f_num, hbuf_x, row2_cy, hbuf, Colors::kCozyInk, false);

    int hp_tag_w = L_.compact ? 22 : 30;
    int hp_tag_h = L_.compact ? 12 : 18;
    g.fillRoundRect(r.x + pad_x, row2_cy - hp_tag_h / 2, hp_tag_w, hp_tag_h, hp_tag_h / 2, Colors::kCozyCoral);
    g.drawTextCenteredXY(g_font16, r.x + pad_x + hp_tag_w / 2, row2_cy, "HP", Colors::kWhite, false);

    int bx = r.x + pad_x + hp_tag_w + (L_.compact ? 4 : 6);
    int bw = std::max(24, hbuf_x - (L_.compact ? 5 : 8) - bx);
    int bh = L_.compact ? 11 : 18;
    int by = row2_cy - bh / 2;
    int rr = bh / 2;
    g.fillRoundRect(bx, by, bw, bh, rr, rgb565(220, 224, 222));
    int fw = (max_hp > 0) ? (bw * std::clamp(hp, 0, max_hp)) / max_hp : 0;
    if (fw > 4) {
        uint16_t hc = (hp * 100 / std::max(1, max_hp) > 50) ? Colors::kCozyMint
                    : (hp * 100 / std::max(1, max_hp) > 25) ? Colors::kCozyGold : Colors::kCozyCoral;
        g.fillRoundRect(bx, by, fw, bh, rr, hc);
        g.fillRect(bx + rr, by + 2, std::max(0, fw - rr * 2), 3, GfxCanvas::blend(hc, Colors::kWhite, 85));
    }
}

void PulseClashUi::renderBoardRow(GfxCanvas& g, const Rect& area, int seat, uint32_t now_ms) {
    const auto& units = eng_.board(seat);
    const int n = static_cast<int>(units.size());
    if (n == 0) return;

    const int max_s = boardMaxScroll(area, n);
    board_scroll_x_[seat & 1] = std::clamp(board_scroll_x_[seat & 1], 0, max_s);
    const int cur_s = board_scroll_x_[seat & 1];

    bool enemy_targetable = (seat == 1) && (
        (selected_attacker_slot_ >= 0) ||
        (pending_card_hand_idx_ >= 0 &&
         cardNeedsEnemyTarget(getCardDef(unpackCardId(eng_.hand(0)[pending_card_hand_idx_])))) ||
        (inspect_hand_idx_ >= 0 && inspect_hand_idx_ < static_cast<int>(eng_.hand(0).size()) &&
         cardNeedsEnemyTarget(getCardDef(unpackCardId(eng_.hand(0)[inspect_hand_idx_]))))
    );
    bool ally_targetable = (seat == 0) && (
        (pending_card_hand_idx_ >= 0 &&
         cardNeedsFriendlyTarget(getCardDef(unpackCardId(eng_.hand(0)[pending_card_hand_idx_])))) ||
        (inspect_hand_idx_ >= 0 && inspect_hand_idx_ < static_cast<int>(eng_.hand(0).size()) &&
         cardNeedsFriendlyTarget(getCardDef(unpackCardId(eng_.hand(0)[inspect_hand_idx_]))))
    );

    auto drawUnit = [&](int i, bool lifted) {
        const auto& u = units[i];
        const auto& c = getCardDef(u.card_id);
        Rect r = boardUnitRect(area, seat, i, n);
        if (!lifted && (r.x + r.w < area.x - 4 || r.x > area.x + area.w + 4)) return;

        if (lifted) {
            r.y += drag_unit_dy_ / 2;
        }

        bool ready = (seat == 0) && eng_.canUnitAttack(0, i);
        bool selected = (seat == 0) && (selected_attacker_slot_ == i || drag_unit_slot_ == i);
        uint16_t sc = shellColor(u.shell);

        // Concept C chunky warm-cream ceramic unit tile (always full fixed width!)
        uint16_t fill = (seat == 0) ? Colors::kCozyIvory : rgb565(248, 236, 232);
        uint16_t border = sc;
        int bthick = 2;
        if (u.frozen)           { border = Colors::kIce;        bthick = 3; }
        else if (selected)      { border = Colors::kCozyGold;   bthick = 3; }
        else if (enemy_targetable) { border = Colors::kCozyOrange; bthick = 3; }
        else if (ally_targetable)  { border = Colors::kCozyMint;   bthick = 3; }
        else if (ready)         { border = Colors::kCozyMint;   bthick = 3; }

        g.drawSoftShadowPanel(r.x, r.y, r.w, r.h, L_.compact ? 7 : 12, fill, border, bthick, L_.compact ? 2 : 4);

        if (ready) {
            g.fillCircle(r.x + 8, r.y + 8, 4, Colors::kCozyMint);
        }

        int icon_sz = L_.compact ? 24 : 46;
        VectorArt::drawCardGadgetIcon(g, r.x + icon_sz / 2 + (L_.compact ? 5 : 8), r.cy(), icon_sz, c, sc);

        int tx = r.x + icon_sz + (L_.compact ? 8 : 13);
        int tw = r.w - icon_sz - (L_.compact ? 11 : 17);
        const BitmapFont& fn = L_.compact ? g_font16 : (g.measureText(g_font20, c.name()) <= tw ? g_font20 : g_font18);
        g.drawTextVCenteredClipped(fn, tx, r.y + (L_.compact ? 8 : 18), tw, c.name(), Colors::kCozyInk, false);

        int atk = eng_.effectiveAttack(seat, u);
        char abuf[8], hbuf[8];
        snprintf(abuf, sizeof(abuf), "%d", atk);
        snprintf(hbuf, sizeof(hbuf), "%d", u.durability);
        int bw = L_.compact ? 20 : 32;
        int bh = L_.compact ? 14 : 24;
        int sy = r.y + r.h - bh - (L_.compact ? 2 : 6);
        const BitmapFont& fs = L_.compact ? g_font16 : g_font20;

        uint16_t atk_bg = (u.temp_atk > 0) ? Colors::kCozyOrange : Colors::kCozyGold;
        uint16_t hp_bg  = (u.durability < u.max_durability) ? Colors::kRed : Colors::kCozyCoral;
        uint16_t hp_ink = (u.durability < u.max_durability) ? Colors::kWhite : Colors::kCozyInk;

        g.fillRoundRect(tx, sy, bw, bh, 6, atk_bg);
        g.drawTextCenteredXY(fs, tx + bw / 2, sy + bh / 2, abuf, Colors::kCozyInk, false);

        g.fillRoundRect(tx + bw + 5, sy, bw, bh, 6, hp_bg);
        g.drawTextCenteredXY(fs, tx + bw + 5 + bw / 2, sy + bh / 2, hbuf, hp_ink, false);

        if (u.guard) {
            VectorArt::drawShieldIcon(g, r.x + r.w - 12, r.y + 12, 6, Colors::kBlue);
        }
        if (u.frozen) {
            VectorArt::drawSnowflakeIcon(g, r.x + r.w - 12, r.y + r.h - 12, 6, Colors::kIce);
        }
    };

    // Clip scrolled units cleanly at horizontal row boundaries
    g.setClipRect(area.x - 2, area.y - 6, area.w + 4, area.h + 14);
    for (int i = 0; i < n; ++i) {
        if (seat == 0 && drag_unit_slot_ == i) continue;
        drawUnit(i, false);
    }
    g.resetClipRect();

    // Draw actively dragged unit unclipped so it can swoop cleanly toward target!
    if (seat == 0 && drag_unit_slot_ >= 0 && drag_unit_slot_ < n) {
        drawUnit(drag_unit_slot_, true);
    }

    // Subtle horizontal scroll cues when board has >3 units
    if (max_s > 0) {
        const int bar_w = area.w / 3;
        const int bar_x = area.x + (area.w - bar_w) / 2;
        const int bar_y = area.y + area.h + 1;
        const int thumb_w = std::max(24, (bar_w * area.w) / (area.w + max_s));
        const int thumb_x = bar_x + ((bar_w - thumb_w) * cur_s) / max_s;
        g.fillRoundRectAlpha(bar_x, bar_y, bar_w, 3, 1, Colors::kBlack, 110);
        g.fillRoundRect(thumb_x, bar_y, thumb_w, 3, 1, (seat == 0) ? Colors::kCozyMint : Colors::kCozyCoral);

        if (cur_s > 4) {
            g.fillRoundRectAlpha(area.x - 2, area.cy() - 12, 16, 24, 6, Colors::kCozyTray, 185);
            g.drawTextCenteredXY(g_font16, area.x + 6, area.cy(), "◀", Colors::kCozyIvory, false);
        }
        if (cur_s < max_s - 4) {
            g.fillRoundRectAlpha(area.x + area.w - 14, area.cy() - 12, 16, 24, 6, Colors::kCozyTray, 185);
            g.drawTextCenteredXY(g_font16, area.x + area.w - 6, area.cy(), "▶", Colors::kCozyIvory, false);
        }
    }
    (void)now_ms;
}

void PulseClashUi::renderHandDeck(GfxCanvas& g, uint32_t now_ms) {
    if (L_.compact) {
        g.fillRect(L_.hand_dock.x, L_.hand_dock.y, L_.hand_dock.w, L_.hand_dock.h, Colors::kCozyTray);
        g.fillRect(0, L_.hand_dock.y, L_.w, 2, Colors::kCozyMatGrid);
    }

    const auto& h = eng_.hand(0);
    const int n = static_cast<int>(h.size());
    const int max_s = handMaxScroll(n);
    hand_scroll_x_ = std::clamp(hand_scroll_x_, 0, max_s);
    const int cur_s = hand_scroll_x_;

    auto drawOne = [&](int i, int lift_y, bool is_dragging) {
        uint8_t cid = unpackCardId(h[i]);
        CardShell sh = unpackCardShell(h[i]);
        Rect r = handCardRect(i, n);
        if (!is_dragging && (r.x + r.w < L_.hand_area.x - 4 || r.x > L_.hand_area.x + L_.hand_area.w + 4)) return;
        r.y += lift_y;

        bool can_play = (eng_.currentSeat() == 0) && eng_.canPlayCard(0, i);
        bool armed_release = is_dragging && (lift_y <= -L_.swipe_threshold);
        bool highlighted = armed_release || is_dragging || (i == inspect_hand_idx_);

        float hold_prog = 0.0f;
        if (is_dragging && !hold_fired_ && can_play &&
            drag_axis_ == DragAxis::NONE && std::abs(last_x_ - press_x_) < 12 && std::abs(last_y_ - press_y_) < 14) {
            uint32_t held = (now_ms >= press_ms_) ? (now_ms - press_ms_) : 0;
            hold_prog = std::clamp(static_cast<float>(held) / 380.0f, 0.0f, 1.0f);
        }

        drawCollectibleCard(g, r, cid, sh, can_play, highlighted, false, hold_prog, L_.compact);
    };

    // Clip resting / inspected hand cards cleanly inside tray horizontally (allow upward peek!)
    g.setClipRect(L_.hand_area.x - 2, L_.hand_area.y - 22, L_.hand_area.w + 4, L_.hand_area.h + 30);
    for (int i = 0; i < n; ++i) {
        if (i == drag_hand_idx_) continue;
        int lift = (i == inspect_hand_idx_) ? (L_.compact ? -6 : -12) : 0;
        drawOne(i, lift, false);
    }
    g.resetClipRect();

    // Actively dragged card renders unclipped so it glides freely up onto the tabletop!
    if (drag_hand_idx_ >= 0 && drag_hand_idx_ < n) {
        drawOne(drag_hand_idx_, drag_hand_dy_, true);
    }

    // Subtle horizontal scroll cues when hand overflows visible width
    if (max_s > 0) {
        const int bar_w = L_.hand_area.w / 3;
        const int bar_x = L_.hand_area.x + (L_.hand_area.w - bar_w) / 2;
        const int bar_y = L_.h - 4;
        const int thumb_w = std::max(26, (bar_w * L_.hand_area.w) / (L_.hand_area.w + max_s));
        const int thumb_x = bar_x + ((bar_w - thumb_w) * cur_s) / max_s;
        g.fillRoundRect(bar_x, bar_y, bar_w, 3, 1, rgb565(44, 58, 66));
        g.fillRoundRect(thumb_x, bar_y, thumb_w, 3, 1, Colors::kCozyGold);

        if (cur_s > 4) {
            g.fillRoundRectAlpha(2, L_.hand_area.cy() - 14, 18, 28, 7, Colors::kCozyTray, 200);
            g.drawTextCenteredXY(g_font16, 11, L_.hand_area.cy(), "◀", Colors::kCozyGold, false);
        }
        if (cur_s < max_s - 4) {
            g.fillRoundRectAlpha(L_.w - 20, L_.hand_area.cy() - 14, 18, 28, 7, Colors::kCozyTray, 200);
            g.drawTextCenteredXY(g_font16, L_.w - 11, L_.hand_area.cy(), "▶", Colors::kCozyGold, false);
        }
    }

    // Floating warm-cream card-detail pill ONLY while a card is tapped/inspected!
    int info_idx = (drag_hand_idx_ >= 0 && drag_hand_idx_ < n) ? drag_hand_idx_
                 : (inspect_hand_idx_ >= 0 && inspect_hand_idx_ < n) ? inspect_hand_idx_ : -1;
    if (info_idx >= 0 && !L_.compact) {
        uint8_t cid = unpackCardId(h[info_idx]);
        CardShell sh = unpackCardShell(h[info_idx]);
        const auto& c = getCardDef(cid);
        char ibuf[160];
        snprintf(ibuf, sizeof(ibuf), "%s [%s] · %s", c.name(), shellName(sh), c.desc());
        int bw = std::min(L_.w - 24, g.measureText(g_font18, ibuf) + 26);
        int bx = (L_.w - bw) / 2;
        int by = L_.hand_dock.y - 32;
        g.drawSoftShadowPanel(bx, by, bw, 30, 10, Colors::kCozyIvory, shellColor(sh), 2, 3);
        g.drawTextVCenteredClipped(g_font18, bx + 12, by + 15, bw - 24, ibuf, Colors::kCozyInk, false);
    }
}

void PulseClashUi::renderDuel(GfxCanvas& g, uint32_t now_ms) {
    bool drop_hot = (drag_hand_idx_ >= 0 && drag_hand_dy_ <= -L_.swipe_threshold) || (inspect_hand_idx_ >= 0);
    if (!L_.compact) {
        g.blitRgb565(arena_bg_ram_);
        if (drop_hot) {
            int pulse = static_cast<int>(3.0f * sinf(now_ms * 0.009f));
            g.drawEllipse(L_.player_pad_cx, L_.player_pad_cy, L_.player_pad_rx + 5 + pulse,
                          L_.player_pad_ry + 4 + pulse / 2, Colors::kCozyMint, 3);
        }
    } else {
        VectorArt::drawPokemonDigitalArena(
            g,
            L_.stage_box.y, L_.stage_box.h,
            L_.enemy_pad_cx, L_.enemy_pad_cy, L_.enemy_pad_rx, L_.enemy_pad_ry,
            L_.player_pad_cx, L_.player_pad_cy, L_.player_pad_rx, L_.player_pad_ry,
            drop_hot, now_ms);
    }

    renderTopBar(g, now_ms);

    renderStatusPlate(g, L_.enemy_plate, "STACKCHAN",
                      eng_.baseHp(1), kBaseLifeMax,
                      eng_.supply(1), eng_.maxSupply(1),
                      mood_.moodBadge(), Colors::kCozyOrange, true);

    bool face_targetable = (selected_attacker_slot_ >= 0 && !eng_.hasEnemyGuard(0));
    MangaFaceRenderer::draw(g, L_.enemy_avatar, mood_.currentExpr(now_ms),
                            now_ms, gaze_x_, gaze_y_, face_targetable);
    // Floating StackChan mood tag cleanly under right end of enemy_plate (no avatar overlap!)
    if (!L_.compact) {
        const char* mb = mood_.moodBadge();
        if (mb && mb[0]) {
            int mw = std::min(72, g.measureText(g_font16, mb) + 16);
            int mx = L_.enemy_plate.x + L_.enemy_plate.w - mw;
            int my = L_.enemy_plate.y + L_.enemy_plate.h + 3;
            g.fillRoundRect(mx, my, mw, 22, 11, Colors::kCozyOrange);
            g.drawTextCenteredXY(g_font16, mx + mw / 2, my + 11, mb, Colors::kWhite, false);
        }
    }

    renderBoardRow(g, L_.enemy_board, 1, now_ms);
    const char* speech = mood_.speechText(now_ms);
    if (speech && speech[0] && (eng_.board(1).empty() || eng_.currentSeat() == 1)) {
        MangaFaceRenderer::drawSpeechBubble(g, L_.dialogue_bar, speech, mood_.currentExpr(now_ms), L_.compact);
    }

    renderBoardRow(g, L_.player_board, 0, now_ms);

    // Concept C chunky tangerine silicone END TURN button!
    bool my_turn = (eng_.currentSeat() == 0);
    bool targeting = (pending_card_hand_idx_ >= 0 || selected_attacker_slot_ >= 0);
    uint16_t bfill = targeting ? Colors::kCozyCoral : (my_turn ? Colors::kCozyOrange : rgb565(64, 86, 92));
    uint16_t brim  = targeting ? Colors::kRed : (my_turn ? Colors::kCozyOrangeDk : Colors::kCozyTray);
    uint16_t bink  = (targeting || my_turn) ? Colors::kWhite : Colors::kGray;
    g.drawSoftShadowPanel(L_.btn_end_turn.x, L_.btn_end_turn.y, L_.btn_end_turn.w, L_.btn_end_turn.h,
                          L_.compact ? 8 : 14, bfill, brim, 2, L_.compact ? 2 : 4);
    if (!L_.compact && (my_turn || targeting)) {
        g.fillRect(L_.btn_end_turn.x + 14, L_.btn_end_turn.y + 3, L_.btn_end_turn.w - 28, 3,
                   GfxCanvas::blend(bfill, Colors::kWhite, 90));
    }
    const char* end_lbl = targeting
        ? tr("取消", "Cancel", "取消")
        : (my_turn ? tr("结束回合", "End Turn", "ターン終了")
                   : tr("对手回合", "Rival", "相手ターン"));
    const BitmapFont& fb = L_.compact
        ? g_font16
        : (g.measureText(g_font26, end_lbl) <= L_.btn_end_turn.w - 12 ? g_font26 : g_font20);
    g.drawTextCenteredXY(fb, L_.btn_end_turn.cx(), L_.btn_end_turn.cy(), end_lbl, bink, my_turn || targeting);

    renderStatusPlate(g, L_.player_plate, active_profile_.loaded ? active_profile_.name : tr("我方", "YOU", "自分"),
                      eng_.baseHp(0), kBaseLifeMax,
                      eng_.supply(0), eng_.maxSupply(0),
                      nullptr, Colors::kCozyMint, false);

    renderHandDeck(g, now_ms);

    if (play_banner_.active) {
        const int src_w = L_.compact ? 240 : 344;
        const int src_h = L_.compact ? 42 : 62;
        const int src_x = (L_.w - src_w) / 2;
        const int src_y = L_.stage_box.y + L_.stage_box.h / 2 - src_h / 2;

        uint32_t el = (now_ms >= play_banner_.start_ms) ? (now_ms - play_banner_.start_ms) : 0u;
        int bx = src_x, by = src_y, bw = src_w, bh = src_h;
        bool flying = (el >= play_banner_.hold_ms);
        float fly_p = 0.0f;

        if (flying) {
            fly_p = std::clamp(static_cast<float>(el - play_banner_.hold_ms) /
                               static_cast<float>(std::max<uint32_t>(1, play_banner_.fly_ms)), 0.0f, 1.0f);
            // Smooth 3-4 frame shrink-fly easing directly into top-left L_.turn_badge!
            float e = fly_p * (2.0f - fly_p); // ease-out snappy flight
            bx = src_x + static_cast<int>((L_.turn_badge.x - src_x) * e);
            by = src_y + static_cast<int>((L_.turn_badge.y - src_y) * e);
            bw = src_w + static_cast<int>((L_.turn_badge.w - src_w) * e);
            bh = src_h + static_cast<int>((L_.turn_badge.h - src_h) * e);
        }

        uint16_t acc = flying ? Colors::kCozyGold
                     : ((play_banner_.actor_seat == 0) ? shellColor(play_banner_.shell) : Colors::kCozyOrange);
        int rad = std::min(14, bh / 2);
        g.drawSoftShadowPanel(bx, by, bw, bh, rad, Colors::kCozyIvory, acc, flying ? 2 : 3, flying ? 2 : 5);

        int icon_sz = std::clamp(bh - 12, 18, L_.compact ? 28 : 48);
        int text_x = bx + 14;
        if (play_banner_.card_id >= 0 && play_banner_.card_id < kCardCount) {
            const auto& c = getCardDef(static_cast<uint8_t>(play_banner_.card_id));
            VectorArt::drawCardGadgetIcon(g, bx + icon_sz / 2 + 10, by + bh / 2, icon_sz, c, acc);
            text_x = bx + icon_sz + 18;
        }

        if (!flying || bw >= 165) {
            const BitmapFont& fp = (L_.compact || flying) ? g_font16 : g_font26;
            const BitmapFont& fp_fit = (g.measureText(fp, play_banner_.text) <= bw - (text_x - bx) - 10) ? fp : g_font16;
            g.drawTextVCenteredClipped(fp_fit, text_x, by + bh / 2,
                                       std::max(10, bw - (text_x - bx) - 10), play_banner_.text, Colors::kCozyInk, false);
        }
    }
}

// ============================================================================
// Fullscreen Scrollable Battle History Log (Opened by Tapping Top-Left Turn Pill)
// ============================================================================
void PulseClashUi::renderBattleLogOverlay(GfxCanvas& g, uint32_t) {
    g.fillRectAlpha(0, 0, L_.w, L_.h, Colors::kBlack, 195);

    const int pad = L_.compact ? 6 : 12;
    const int pw  = L_.w - pad * 2;
    const int ph  = L_.h - pad * 2;
    const int px  = pad;
    const int py  = pad;

    g.drawSoftShadowPanel(px, py, pw, ph, 16, Colors::kCozyMat, Colors::kCozyMint, 2, 6);

    const BitmapFont& fh = L_.compact ? g_font20 : g_font26;
    const BitmapFont& fb = L_.compact ? g_font16 : g_font20;

    char title_buf[64];
    snprintf(title_buf, sizeof(title_buf), "%s (%d)",
             tr("战斗记录", "Battle Log", "バトル履歴"), battle_log_count_);
    g.drawTextVCentered(fh, px + (L_.compact ? 10 : 16), py + (L_.compact ? 15 : 28), title_buf, Colors::kCozyIvoryHi, false);

    Rect close_btn = L_.compact
        ? Rect{ px + pw - 36, py + 4, 30, 22 }
        : Rect{ px + pw - 54, py + 10, 44, 36 };
    g.fillRoundRect(close_btn.x, close_btn.y, close_btn.w, close_btn.h, 10, Colors::kCozyTray);
    g.drawRoundRect(close_btn.x, close_btn.y, close_btn.w, close_btn.h, 10, Colors::kCozyMatGrid, 1);
    g.drawTextCenteredXY(fb, close_btn.cx(), close_btn.cy(), "✕", Colors::kCozyIvory, false);

    g.fillRect(px + 12, py + (L_.compact ? 29 : 52), pw - 24, 2, Colors::kCozyMatGrid);

    const int visible_rows = L_.compact ? 4 : 6;
    const int row_h = L_.compact ? 36 : 52;
    const int gap   = L_.compact ? 4 : 6;
    const int ly0   = py + (L_.compact ? 34 : 60);
    const int lx    = px + (L_.compact ? 8 : 14);
    const int lw    = pw - (L_.compact ? 16 : 28);

    if (battle_log_count_ == 0) {
        g.drawTextCenteredXY(fb, px + pw / 2, py + ph / 2,
                             tr("暂无战斗记录", "No battle events yet", "履歴はまだありません"),
                             Colors::kGray, false);
    } else {
        int max_scroll = std::max(0, battle_log_count_ - visible_rows);
        int sc = std::clamp(log_scroll_, 0, max_scroll);
        for (int row = 0; row < visible_rows; ++row) {
            // Newest entries at top!
            int idx = battle_log_count_ - 1 - sc - row;
            if (idx < 0 || idx >= battle_log_count_) break;
            const auto& e = battle_log_[idx];
            int ry = ly0 + row * (row_h + gap);

            uint16_t stripe = (e.seat == 0) ? Colors::kCozyMint
                            : (e.seat == 1) ? Colors::kCozyCoral : Colors::kCozyGold;
            g.drawSoftShadowPanel(lx, ry, lw, row_h, 10, Colors::kCozyIvory, Colors::kPlateSub, 1, 2);
            g.fillRoundRect(lx + 4, ry + 5, 6, row_h - 10, 3, stripe);

            // Turn pill
            char ttag[12];
            snprintf(ttag, sizeof(ttag), "T%u", e.turn);
            int tw = L_.compact ? 32 : 42;
            int th = L_.compact ? 20 : 26;
            g.fillRoundRect(lx + 15, ry + (row_h - th) / 2, tw, th, 6, stripe);
            g.drawTextCenteredXY(g_font16, lx + 15 + tw / 2, ry + row_h / 2, ttag, Colors::kCozyInk, false);

            int tx = lx + 15 + tw + 8;
            if (e.card_id >= 0 && e.card_id < kCardCount) {
                int isz = L_.compact ? 26 : 38;
                VectorArt::drawCardGadgetIcon(g, tx + isz / 2, ry + row_h / 2, isz,
                                              getCardDef(static_cast<uint8_t>(e.card_id)), stripe);
                tx += isz + 8;
            }
            int avail_w = lx + lw - tx - 10;
            const BitmapFont& ftxt = (!L_.compact && g.measureText(g_font20, e.text) <= avail_w) ? g_font20 : g_font16;
            g.drawTextVCenteredClipped(ftxt, tx, ry + row_h / 2, avail_w, e.text, Colors::kCozyInk, false);
        }
    }

    // Bottom scroll & close bar
    Rect btn_up   = L_.compact ? Rect{ px + 8, py + ph - 30, 62, 24 }  : Rect{ px + 14, py + ph - 52, 86, 42 };
    Rect btn_down = L_.compact ? Rect{ px + 76, py + ph - 30, 62, 24 } : Rect{ px + 108, py + ph - 52, 86, 42 };
    Rect btn_ok   = L_.compact ? Rect{ px + pw - 96, py + ph - 30, 88, 24 }
                               : Rect{ px + pw - 148, py + ph - 52, 134, 42 };

    int max_scroll = std::max(0, battle_log_count_ - visible_rows);
    g.fillRoundRect(btn_up.x, btn_up.y, btn_up.w, btn_up.h, 10, log_scroll_ > 0 ? Colors::kCozyIvory : Colors::kCozyTray);
    g.drawTextCenteredXY(fb, btn_up.cx(), btn_up.cy(), "▲",
                         log_scroll_ > 0 ? Colors::kCozyInk : Colors::kGrayDark, false);

    g.fillRoundRect(btn_down.x, btn_down.y, btn_down.w, btn_down.h, 10, log_scroll_ < max_scroll ? Colors::kCozyIvory : Colors::kCozyTray);
    g.drawTextCenteredXY(fb, btn_down.cx(), btn_down.cy(), "▼",
                         log_scroll_ < max_scroll ? Colors::kCozyInk : Colors::kGrayDark, false);

    g.drawSoftShadowPanel(btn_ok.x, btn_ok.y, btn_ok.w, btn_ok.h, 12, Colors::kCozyOrange, Colors::kCozyOrangeDk, 2, 3);
    g.drawTextCenteredXY(fb, btn_ok.cx(), btn_ok.cy(), tr("关闭", "Close", "閉じる"), Colors::kWhite, true);
}

// ============================================================================
// Match Exit Menu Overlay (Restart / Exit to Title / Back to Duel)
// ============================================================================
void PulseClashUi::renderExitMenuOverlay(GfxCanvas& g, uint32_t) {
    g.fillRectAlpha(0, 0, L_.w, L_.h, Colors::kBlack, 185);
    const ExitMenuGeom G = ExitMenuGeom::make(L_);

    g.drawSoftShadowPanel(G.modal_box.x, G.modal_box.y, G.modal_box.w, G.modal_box.h,
                          16, Colors::kCozyTray, Colors::kCozyMatGrid, 2, 6);

    const BitmapFont& fh = L_.compact ? g_font20 : g_font26;
    const BitmapFont& fb = L_.compact ? g_font18 : g_font26;
    int hdr_h = L_.compact ? 32 : 56;
    g.drawTextCenteredXY(fh, G.modal_box.cx(), G.modal_box.y + hdr_h / 2,
                         tr("对局菜单", "Match Menu", "対戦メニュー"), Colors::kCozyIvoryHi, false);
    g.fillRect(G.modal_box.x + 16, G.modal_box.y + hdr_h, G.modal_box.w - 32, 2, Colors::kCozyMatGrid);

    // 1. 重开 (Restart)
    g.drawSoftShadowPanel(G.btn_restart.x, G.btn_restart.y, G.btn_restart.w, G.btn_restart.h,
                          12, Colors::kCozyOrange, Colors::kCozyOrangeDk, 2, 3);
    g.drawTextCenteredXY(fb, G.btn_restart.cx(), G.btn_restart.cy(),
                         tr("重开", "Restart", "やり直す"), Colors::kWhite, true);

    // 2. 退出 (Exit to Title)
    g.drawSoftShadowPanel(G.btn_exit.x, G.btn_exit.y, G.btn_exit.w, G.btn_exit.h,
                          12, Colors::kCozyCoral, Colors::kRed, 2, 3);
    g.drawTextCenteredXY(fb, G.btn_exit.cx(), G.btn_exit.cy(),
                         tr("退出", "Exit", "終了する"), Colors::kWhite, true);

    // 3. 返回 (Resume Duel)
    g.drawSoftShadowPanel(G.btn_back.x, G.btn_back.y, G.btn_back.w, G.btn_back.h,
                          12, Colors::kCozyIvory, Colors::kCozyMint, 2, 3);
    g.drawTextCenteredXY(fb, G.btn_back.cx(), G.btn_back.cy(),
                         tr("返回", "Back", "戻る"), Colors::kCozyInk, false);
}

// ============================================================================
// Settings Overlay (Brightness + Sound + Motion + Countdown + Language + Save/Back)
// ============================================================================
void PulseClashUi::renderSettingsOverlay(GfxCanvas& g, uint32_t) {
    g.fillRectAlpha(0, 0, L_.w, L_.h, Colors::kBlack, 178);

    auto& cfg = AppSettings::instance();
    const SettingsGeom G = SettingsGeom::make(L_);

    g.drawSoftShadowPanel(G.px, G.py, G.pw, G.ph, 16, Colors::kCozyTray, Colors::kCozyMatGrid, 2, 6);

    const BitmapFont& fh = L_.compact ? g_font20 : g_font26;
    const BitmapFont& fb = L_.compact ? g_font16 : g_font20;
    int hdr_h = L_.compact ? 26 : 48;
    g.drawTextVCentered(fh, G.px + G.pad_x, G.py + hdr_h / 2,
                        tr("系统设置", "Settings", "システム設定"), Colors::kPlateLight, false);

    g.fillRoundRect(G.close_btn.x, G.close_btn.y, G.close_btn.w, G.close_btn.h, 8, Colors::kPanelMid);
    g.drawRoundRect(G.close_btn.x, G.close_btn.y, G.close_btn.w, G.close_btn.h, 8, Colors::kGray, 2);
    g.drawTextCenteredXY(fb, G.close_btn.cx(), G.close_btn.cy(), "✕", Colors::kPlateLight, false);
    g.fillRect(G.px + 10, G.py + hdr_h, G.pw - 20, 2, Colors::kGrayDark);

    // 1. Brightness slider
    int bright_cy = G.bright_lbl_y + (L_.compact ? 8 : 10);
    VectorArt::drawBrightnessIcon(g, G.px + (L_.compact ? 18 : 30), bright_cy,
                                  L_.compact ? 5 : 8, Colors::kGold);
    char bbuf[48];
    snprintf(bbuf, sizeof(bbuf), tr("屏幕亮度  %d%%", "Brightness  %d%%", "画面の明るさ  %d%%"), cfg.brightness);
    g.drawTextVCentered(fb, G.px + (L_.compact ? 30 : 48), bright_cy, bbuf, Colors::kPlateLight, false);
    g.drawSegmentedBar(G.bright_track.x, G.bright_track.y, G.bright_track.w, G.bright_track.h,
                       cfg.brightness - 12, 80, Colors::kOrange, Colors::kBgDark, Colors::kPlateSub, 10);

    auto drawToggle = [&](const Rect& r, bool on, uint16_t on_col) {
        g.fillRoundRect(r.x, r.y, r.w, r.h, r.h / 2, on ? on_col : Colors::kBgDark);
        g.drawRoundRect(r.x, r.y, r.w, r.h, r.h / 2, on ? Colors::kWhite : Colors::kGrayDark, 2);
        int knob_r = r.h / 2 - (L_.compact ? 4 : 5);
        int knob_x = on ? (r.x + r.w - r.h / 2) : (r.x + r.h / 2);
        g.fillCircle(knob_x, r.cy(), knob_r, on ? Colors::kInkDark : Colors::kGray);
        int txt_x = on ? (r.x + r.w / 2 - (L_.compact ? 8 : 13)) : (r.x + r.w / 2 + (L_.compact ? 8 : 13));
        g.drawTextCenteredXY(g_font16, txt_x, r.cy(),
                             on ? tr("开", "ON", "オン") : tr("关", "OFF", "オフ"),
                             on ? Colors::kInkDark : Colors::kGray, false);
    };

    // 2. Audio row
    VectorArt::drawSpeakerIcon(g, G.px + (L_.compact ? 18 : 30), G.row_aud_y + G.row_h / 2, L_.compact ? 6 : 9,
                               cfg.audio_enabled ? Colors::kCyan : Colors::kGrayDark, !cfg.audio_enabled);
    g.drawTextVCentered(fb, G.px + (L_.compact ? 30 : 48), G.row_aud_y + G.row_h / 2,
                        tr("音效", "SFX", "効果音"), Colors::kPlateLight, false);
    drawToggle(G.aud_toggle, cfg.audio_enabled, Colors::kCyan);

    const char* vol_labels[3] = {
        tr("轻", "Lo", "小"),
        tr("中", "Md", "中"),
        tr("强", "Hi", "大"),
    };
    for (int i = 0; i < 3; ++i) {
        Rect r = G.volBtn(i);
        bool active = cfg.audio_enabled && (cfg.volume_level == i + 1);
        g.fillRoundRect(r.x, r.y, r.w, r.h, 8, active ? Colors::kCyan : Colors::kBgDark);
        g.drawRoundRect(r.x, r.y, r.w, r.h, 8, active ? Colors::kWhite : Colors::kGrayDark, 2);
        g.drawTextCenteredXY(fb, r.cx(), r.cy(), vol_labels[i],
                             active ? Colors::kInkDark : (cfg.audio_enabled ? Colors::kPlateLight : Colors::kGrayDark), false);
    }

    // 3. Servo motion row
    VectorArt::drawServoIcon(g, G.px + (L_.compact ? 18 : 30), G.row_srv_y + G.row_h / 2, L_.compact ? 6 : 9,
                             cfg.servo_enabled ? Colors::kOrange : Colors::kGrayDark);
    g.drawTextVCentered(fb, G.px + (L_.compact ? 30 : 48), G.row_srv_y + G.row_h / 2,
                        tr("动作", "Body", "動作"), Colors::kPlateLight, false);
    drawToggle(G.srv_toggle, cfg.servo_enabled, Colors::kOrange);

    const char* srv_labels[2] = {
        tr("轻柔", "Calm", "穏やか"),
        tr("活力", "Live", "元気"),
    };
    for (int i = 0; i < 2; ++i) {
        Rect r = G.srvBtn(i);
        bool active = cfg.servo_enabled && (cfg.servo_level == i + 1);
        g.fillRoundRect(r.x, r.y, r.w, r.h, 8, active ? Colors::kOrange : Colors::kBgDark);
        g.drawRoundRect(r.x, r.y, r.w, r.h, 8, active ? Colors::kWhite : Colors::kGrayDark, 2);
        const BitmapFont& fsrv = (g.measureText(fb, srv_labels[i]) <= r.w - 6) ? fb : g_font16;
        g.drawTextCenteredXY(fsrv, r.cx(), r.cy(), srv_labels[i],
                             active ? Colors::kInkDark : (cfg.servo_enabled ? Colors::kPlateLight : Colors::kGrayDark), false);
    }

    // 4. Turn countdown row (OFF / 15s / 30s)
    g.drawTextVCentered(fb, G.px + G.pad_x, G.row_tmr_y + G.row_h / 2,
                        tr("回合倒计时", "Turn Timer", "ターン制限"), Colors::kPlateLight, false);
    static constexpr uint8_t kTimerOpts[3] = { 0, 15, 30 };
    const char* tmr_labels[3] = {
        tr("关闭", "OFF", "オフ"),
        tr("15秒", "15s", "15秒"),
        tr("30秒", "30s", "30秒"),
    };
    for (int i = 0; i < 3; ++i) {
        Rect r = G.tmrBtn(i);
        bool active = (cfg.turn_timer_sec == kTimerOpts[i]);
        uint16_t col = (i == 0) ? Colors::kCozyMint : Colors::kCozyGold;
        g.fillRoundRect(r.x, r.y, r.w, r.h, 8, active ? col : Colors::kBgDark);
        g.drawRoundRect(r.x, r.y, r.w, r.h, 8, active ? Colors::kWhite : Colors::kGrayDark, 2);
        const BitmapFont& ftmr = (g.measureText(fb, tmr_labels[i]) <= r.w - 6) ? fb : g_font16;
        g.drawTextCenteredXY(ftmr, r.cx(), r.cy(), tmr_labels[i],
                             active ? Colors::kCozyInk : Colors::kPlateLight, false);
    }

    // 5. Language selector row (中文 / EN / 日本語)
    g.drawTextVCentered(fb, G.px + G.pad_x, G.row_lang_y + G.row_h / 2,
                        tr("语言", "Lang", "言語"), Colors::kPlateLight, false);
    for (int i = 0; i < kLangCount; ++i) {
        Rect r = G.langBtn(i);
        Lang lang = static_cast<Lang>(i);
        bool active = (cfg.language == lang);
        g.fillRoundRect(r.x, r.y, r.w, r.h, 8, active ? Colors::kCyan : Colors::kBgDark);
        g.drawRoundRect(r.x, r.y, r.w, r.h, 8, active ? Colors::kWhite : Colors::kGrayDark, 2);
        const char* code = i18n::codeShort(lang);
        const BitmapFont& fl = (g.measureText(fb, code) <= r.w - 6) ? fb : g_font16;
        g.drawTextCenteredXY(fl, r.cx(), r.cy(), code,
                             active ? Colors::kInkDark : Colors::kPlateLight, false);
    }

    // 6. Clean Save & Back bottom buttons (no NFC button inside Settings!)
    const BitmapFont& fact = L_.compact ? g_font18 : g_font26;
    g.drawSoftShadowPanel(G.btn_back.x, G.btn_back.y, G.btn_back.w, G.btn_back.h, 12,
                          Colors::kPanelMid, Colors::kGray, 2, 3);
    g.drawTextCenteredXY(fact, G.btn_back.cx(), G.btn_back.cy(),
                         tr("返回", "Back", "戻る"), Colors::kCozyIvory, false);

    g.drawSoftShadowPanel(G.btn_save.x, G.btn_save.y, G.btn_save.w, G.btn_save.h, 12,
                          Colors::kCozyMint, Colors::kWhite, 2, 3);
    g.drawTextCenteredXY(fact, G.btn_save.cx(), G.btn_save.cy(),
                         tr("保存", "Save", "保存"), Colors::kCozyInk, false);
}

// ============================================================================
// My Deck Viewer (Displays Current Tapped NFC User's Name & Active Deck!)
// ============================================================================
void PulseClashUi::renderDeckView(GfxCanvas& g, uint32_t) {
    g.clear(Colors::kCozyMat);
    g.drawDotGrid(0, 0, L_.w, L_.h, 16, Colors::kCozyMatGrid);

    const BitmapFont& fb = L_.compact ? g_font16 : g_font20;
    const BitmapFont& fh = L_.compact ? g_font18 : g_font20;

    int hh = L_.compact ? 24 : 46;
    g.fillRect(0, 0, L_.w, hh, Colors::kCozyTray);
    g.fillRect(0, hh - 2, L_.w, 2, Colors::kCozyMint);

    Rect btn_back = L_.compact ? Rect{ 4, 2, 58, 20 } : Rect{ 10, 6, 84, 34 };
    g.fillRoundRect(btn_back.x, btn_back.y, btn_back.w, btn_back.h, 8, Colors::kPanelMid);
    g.drawRoundRect(btn_back.x, btn_back.y, btn_back.w, btn_back.h, 8, Colors::kGray, 1);
    g.drawTextCenteredXY(L_.compact ? g_font16 : g_font18, btn_back.cx(), btn_back.cy(),
                         tr("◀ 返回", "◀ Back", "◀ 戻る"), Colors::kPlateLight, false);

    // Collect displayed packed cards
    uint8_t cards[64] = {};
    int total_cards = 0;
    if (active_profile_.loaded && active_profile_.deck_count > 0) {
        for (int i = 0; i < active_profile_.deck_count && total_cards < 64; ++i) {
            uint8_t ci = active_profile_.deck[i];
            if (ci < active_profile_.collection_count) {
                cards[total_cards++] = active_profile_.collection[ci];
            }
        }
    } else if (!eng_.initialDeck(0).empty()) {
        for (uint8_t b : eng_.initialDeck(0)) {
            if (total_cards < 64) cards[total_cards++] = b;
        }
    } else {
        for (uint8_t i = 0; i < 12; ++i) {
            cards[total_cards++] = packCardByte(i, CardShell::GREEN);
        }
    }

    const int cols = 4;
    const int rows = L_.compact ? 2 : 3;
    const int per_page = cols * rows;
    const int total_pages = std::max(1, (total_cards + per_page - 1) / per_page);
    deck_view_page_ = std::clamp(deck_view_page_, 0, total_pages - 1);

    char hbuf[96];
    if (active_profile_.loaded) {
        snprintf(hbuf, sizeof(hbuf),
                 tr("%s 的牌组 (%d张)", "%s's Deck (%d)", "%s のデッキ (%d枚)"),
                 active_profile_.name, total_cards);
    } else if (total_pages > 1) {
        snprintf(hbuf, sizeof(hbuf),
                 tr("默认牌组 (%d张 · %d/%d)", "Default (%d · %d/%d)", "標準デッキ (%d · %d/%d)"),
                 total_cards, deck_view_page_ + 1, total_pages);
    } else {
        snprintf(hbuf, sizeof(hbuf),
                 tr("默认牌组 (%d张)", "Default Deck (%d)", "標準デッキ (%d枚)"), total_cards);
    }
    int title_x = btn_back.x + btn_back.w + 10;
    g.drawTextVCenteredClipped(fh, title_x, hh / 2, L_.w - title_x - 10, hbuf,
                               active_profile_.loaded ? Colors::kCozyMint : Colors::kCozyGold, false);

    // 4x3 card grid (all 12 custom deck cards on ONE screen on CoreP4X!)
    int gx0 = L_.compact ? 6 : 12;
    int gy0 = L_.compact ? 26 : 52;
    int gap = L_.compact ? 4 : 6;
    int cw  = (L_.w - gx0 * 2 - (cols - 1) * gap) / cols;
    int ch  = L_.compact ? 82 : 104;

    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < cols; ++col) {
            int idx = deck_view_page_ * per_page + row * cols + col;
            if (idx >= total_cards) continue;
            uint8_t packed = cards[idx];
            Rect r = { gx0 + col * (cw + gap), gy0 + row * (ch + gap), cw, ch };
            drawCollectibleCard(g, r, unpackCardId(packed), unpackCardShell(packed),
                                true, idx == deck_view_sel_, false, 0.0f, true);
        }
    }

    // Selected card detail / stats strip (CoreP4X)
    if (!L_.compact) {
        Rect dbar = { 12, 380, L_.w - 24, 28 };
        g.fillRoundRect(dbar.x, dbar.y, dbar.w, dbar.h, 8, Colors::kCozyTray);
        g.drawRoundRect(dbar.x, dbar.y, dbar.w, dbar.h, 8, Colors::kCozyMatGrid, 1);
        char dbuf[160];
        if (deck_view_sel_ >= 0 && deck_view_sel_ < total_cards) {
            uint8_t packed = cards[deck_view_sel_];
            const auto& c = getCardDef(unpackCardId(packed));
            snprintf(dbuf, sizeof(dbuf), "%s [%s] · %s", c.name(), shellName(unpackCardShell(packed)), c.desc());
            g.drawTextVCenteredClipped(g_font18, dbar.x + 10, dbar.cy(), dbar.w - 20, dbuf, Colors::kCozyIvory, false);
        } else if (active_profile_.loaded) {
            snprintf(dbuf, sizeof(dbuf),
                     tr("点击卡牌查看效果 · 战绩 %u胜 %u负 · 共50张收藏",
                        "Tap card for info · %uW %uL · 50 in collection",
                        "カード選択で詳細 · %u勝%u敗 · 50枚所持"),
                     active_profile_.wins, active_profile_.losses);
            g.drawTextCenteredXY(g_font16, dbar.cx(), dbar.cy(), dbuf, Colors::kGray, false);
        } else {
            g.drawTextCenteredXY(g_font16, dbar.cx(), dbar.cy(),
                                 tr("点击卡牌查看效果 · 刷 NFC 卡即可加载专属牌组",
                                    "Tap card for info · Tap NFC card to load your deck",
                                    "カード選択で詳細 · NFCタッチで専用デッキ読込"),
                                 Colors::kGray, false);
        }
    }

    // Bottom action bar
    int by = L_.compact ? 204 : 414;
    int bh = L_.compact ? 30 : 54;
    if (active_profile_.loaded) {
        if (total_pages > 1) {
            Rect btn_prev = L_.compact ? Rect{ 6, by, 38, bh } : Rect{ 12, by, 54, bh };
            Rect btn_next = L_.compact ? Rect{ 48, by, 38, bh } : Rect{ 72, by, 54, bh };
            Rect btn_edit = L_.compact ? Rect{ 92, by, 114, bh } : Rect{ 134, by, 168, bh };
            Rect btn_new  = L_.compact ? Rect{ 212, by, 102, bh } : Rect{ 310, by, 158, bh };
            g.drawSoftShadowPanel(btn_prev.x, btn_prev.y, btn_prev.w, btn_prev.h, 10, Colors::kPanelMid, Colors::kGray, 1, 2);
            g.drawTextCenteredXY(fb, btn_prev.cx(), btn_prev.cy(), "◀", Colors::kPlateLight, false);
            g.drawSoftShadowPanel(btn_next.x, btn_next.y, btn_next.w, btn_next.h, 10, Colors::kPanelMid, Colors::kGray, 1, 2);
            g.drawTextCenteredXY(fb, btn_next.cx(), btn_next.cy(), "▶", Colors::kPlateLight, false);
            g.drawSoftShadowPanel(btn_edit.x, btn_edit.y, btn_edit.w, btn_edit.h, 12, Colors::kCozyOrange, Colors::kCozyOrangeDk, 2, 3);
            g.drawTextCenteredXY(fb, btn_edit.cx(), btn_edit.cy(), tr("编辑牌组", "Edit Deck", "デッキ編集"), Colors::kWhite, true);
            g.drawSoftShadowPanel(btn_new.x, btn_new.y, btn_new.w, btn_new.h, 12, Colors::kCozyIvory, Colors::kCozyMint, 2, 3);
            g.drawTextCenteredXY(fb, btn_new.cx(), btn_new.cy(), tr("重新制卡", "New Card", "新規作成"), Colors::kCozyInk, false);
        } else {
            Rect btn_edit = L_.compact ? Rect{ 8, by, 154, bh } : Rect{ 12, by, 224, bh };
            Rect btn_new  = L_.compact ? Rect{ 168, by, 144, bh } : Rect{ 246, by, 222, bh };
            g.drawSoftShadowPanel(btn_edit.x, btn_edit.y, btn_edit.w, btn_edit.h, 12, Colors::kCozyOrange, Colors::kCozyOrangeDk, 2, 3);
            g.drawTextCenteredXY(fb, btn_edit.cx(), btn_edit.cy(),
                                 tr("编辑牌组 / 写卡", "Edit / Write NFC", "編成・NFC書込"), Colors::kWhite, true);
            g.drawSoftShadowPanel(btn_new.x, btn_new.y, btn_new.w, btn_new.h, 12, Colors::kCozyIvory, Colors::kCozyMint, 2, 3);
            g.drawTextCenteredXY(fb, btn_new.cx(), btn_new.cy(),
                                 tr("重新制卡", "Forge New Card", "新規カード作成"), Colors::kCozyInk, false);
        }
    } else {
        if (total_pages > 1) {
            Rect btn_prev  = L_.compact ? Rect{ 6, by, 42, bh } : Rect{ 12, by, 62, bh };
            Rect btn_next  = L_.compact ? Rect{ 52, by, 42, bh } : Rect{ 80, by, 62, bh };
            Rect btn_forge = L_.compact ? Rect{ 100, by, 214, bh } : Rect{ 150, by, 318, bh };
            g.drawSoftShadowPanel(btn_prev.x, btn_prev.y, btn_prev.w, btn_prev.h, 10, Colors::kPanelMid, Colors::kGray, 1, 2);
            g.drawTextCenteredXY(fb, btn_prev.cx(), btn_prev.cy(), "◀", Colors::kPlateLight, false);
            g.drawSoftShadowPanel(btn_next.x, btn_next.y, btn_next.w, btn_next.h, 10, Colors::kPanelMid, Colors::kGray, 1, 2);
            g.drawTextCenteredXY(fb, btn_next.cx(), btn_next.cy(), "▶", Colors::kPlateLight, false);
            g.drawSoftShadowPanel(btn_forge.x, btn_forge.y, btn_forge.w, btn_forge.h, 12, Colors::kCozyOrange, Colors::kCozyOrangeDk, 2, 3);
            g.drawTextCenteredXY(fb, btn_forge.cx(), btn_forge.cy(),
                                 tr("玩家制卡 / 初始化NFC", "Forge NFC Player Card", "NFCプレイヤー作成"), Colors::kWhite, true);
        } else {
            Rect btn_forge = L_.compact ? Rect{ 8, by, L_.w - 16, bh } : Rect{ 12, by, L_.w - 24, bh };
            g.drawSoftShadowPanel(btn_forge.x, btn_forge.y, btn_forge.w, btn_forge.h, 12, Colors::kCozyOrange, Colors::kCozyOrangeDk, 2, 3);
            g.drawTextCenteredXY(fb, btn_forge.cx(), btn_forge.cy(),
                                 tr("玩家制卡 / 初始化NFC (送50张卡)", "Forge NFC Card (50 Free)", "NFCプレイヤー作成 (50枚)"),
                                 Colors::kWhite, true);
        }
    }
}

// ============================================================================
// Wizard Step 0: Ask User to Initialize Blank / Uninitialized NFC Card
// ============================================================================
void PulseClashUi::renderInitAsk(GfxCanvas& g, uint32_t now_ms) {
    g.clear(Colors::kCozyMat);
    g.drawDotGrid(0, 0, L_.w, L_.h, 16, Colors::kCozyMatGrid);

    const BitmapFont& fh = L_.compact ? g_font20 : g_font26;
    const BitmapFont& fb = L_.compact ? g_font16 : g_font20;

    int hh = L_.compact ? 28 : 48;
    g.fillRect(0, 0, L_.w, hh, Colors::kPanelDark);
    g.fillRect(0, hh - 2, L_.w, 2, Colors::kOrange);
    g.drawTextCenteredXY(fh, L_.w / 2, hh / 2,
                         tr("发现未初始化 NFC 卡", "Blank NFC Card Found", "未初期化NFCカード検出"),
                         Colors::kPlateLight, false);

    Rect card = L_.compact ? Rect{ 16, 36, L_.w - 32, 102 } : Rect{ 24, 68, L_.w - 48, 214 };
    g.drawHardShadowPanel(card.x, card.y, card.w, card.h, 12,
                          Colors::kPanelDark, Colors::kCyan, Colors::kShadow, 2, 4);

    int wave_r = L_.compact ? 14 : (22 + ((now_ms / 350) % 2) * 3);
    VectorArt::drawNfcWaveIcon(g, L_.w / 2, card.y + (L_.compact ? 24 : 46), wave_r, Colors::kCyan);

    g.drawTextCentered(fh, L_.w / 2, card.y + (L_.compact ? 44 : 88),
                       tr("是否初始化为你的玩家卡？", "Initialize as Player Card?", "プレイヤーカードを作成？"),
                       Colors::kPlateLight, false);

    char tag_info[128];
    if (last_nfc_ev_.capacity_bytes >= 480) {
        snprintf(tag_info, sizeof(tag_info), "NTAG215 (%uB) · UID %s", last_nfc_ev_.capacity_bytes, last_nfc_ev_.uid_hex);
    } else if (last_nfc_ev_.sak == 0x00) {
        snprintf(tag_info, sizeof(tag_info),
                 tr("空白 Type-2 卡 · UID %s", "Blank Type-2 · UID %s", "空Type-2カード · %s"),
                 last_nfc_ev_.uid_hex);
    } else {
        snprintf(tag_info, sizeof(tag_info),
                 tr("普通卡 (UID 存档) · %s", "Standard Tag (UID) · %s", "通常カード(UID) · %s"),
                 last_nfc_ev_.uid_hex);
    }
    g.drawTextCentered(fb, L_.w / 2, card.y + (L_.compact ? 68 : 132), tag_info, Colors::kGold, false);
    if (!L_.compact) {
        g.drawTextCentered(g_font16, L_.w / 2, card.y + 168,
                           tr("登记姓名 → 送 5 包共 50 张随机卡 → 自选 12 张出战卡组 → 写入卡片",
                              "Name → 5 Packs (50 Cards) → Pick 12 Deck → Write NFC",
                              "名前登録 → 5パック50枚進呈 → 12枚編成 → カード書込"),
                           Colors::kGray, false);
    }

    Rect btn_yes = L_.compact ? Rect{ 24, 148, 272, 38 } : Rect{ 44, 306, 392, 66 };
    g.drawHardShadowPanel(btn_yes.x, btn_yes.y, btn_yes.w, btn_yes.h, 12,
                          Colors::kOrange, Colors::kPlateLight, Colors::kShadow, 2, 4);
    const char* yes_lbl = tr("开始初始化 (送 5 包 50 张卡) ▶", "Init Card (50 Free Cards) ▶", "初期化開始 (50枚進呈) ▶");
    const BitmapFont& fyes = (!L_.compact && g.measureText(fh, yes_lbl) <= btn_yes.w - 20) ? fh : fb;
    g.drawTextCenteredXY(fyes, btn_yes.cx(), btn_yes.cy(), yes_lbl, Colors::kInkDark, false);

    Rect btn_no = L_.compact ? Rect{ 24, 194, 272, 32 } : Rect{ 44, 388, 392, 54 };
    g.drawHardShadowPanel(btn_no.x, btn_no.y, btn_no.w, btn_no.h, 10,
                          Colors::kPanelMid, Colors::kGrayDark, Colors::kShadow, 2, 2);
    g.drawTextCenteredXY(fb, btn_no.cx(), btn_no.cy(),
                         tr("暂不初始化", "Not Now", "今はしない"), Colors::kPlateLight, false);
}

// ============================================================================
// Wizard Step 1: Register Player Name (Presets + Touch Keyboard)
// ============================================================================
void PulseClashUi::renderNameInput(GfxCanvas& g, uint32_t now_ms) {
    g.clear(Colors::kCozyMat);
    g.drawDotGrid(0, 0, L_.w, L_.h, 16, Colors::kCozyMatGrid);

    const BitmapFont& fh = L_.compact ? g_font20 : g_font26;
    const BitmapFont& fb = L_.compact ? g_font16 : g_font20;

    int hh = L_.compact ? 26 : 46;
    g.fillRect(0, 0, L_.w, hh, Colors::kPanelDark);
    g.fillRect(0, hh - 2, L_.w, 2, Colors::kCyan);
    g.drawTextCenteredXY(fh, L_.w / 2, hh / 2,
                         tr("1/4 · 登记玩家姓名", "1/4 · Player Name", "1/4 · プレイヤー名登録"),
                         Colors::kPlateLight, false);

    // Name box
    Rect nbox = L_.compact ? Rect{ 12, 30, L_.w - 24, 28 } : Rect{ 18, 58, L_.w - 36, 58 };
    g.drawHardShadowPanel(nbox.x, nbox.y, nbox.w, nbox.h, 10,
                          Colors::kPlateLight, Colors::kCyan, Colors::kShadow, 2, 3);
    char disp[32];
    bool blink = ((now_ms / 450) & 1) == 0;
    snprintf(disp, sizeof(disp), "%s%s", draft_profile_.name, blink ? "_" : " ");
    const BitmapFont& fn = L_.compact ? g_font20 : g_font34;
    g.drawTextCenteredXY(fn, nbox.cx(), nbox.cy(), disp, Colors::kInkDark, false);

    // Quick presets row
    int py = L_.compact ? 64 : 132;
    int ph = L_.compact ? 24 : 40;
    int pw = (L_.w - (L_.compact ? 24 : 36) - 3 * 6) / 4;
    int px0 = L_.compact ? 12 : 18;
    for (int i = 0; i < 4; ++i) {
        const char* p = namePreset(i);
        Rect r = { px0 + i * (pw + 6), py, pw, ph };
        bool cur = (strcmp(draft_profile_.name, p) == 0);
        g.fillRoundRect(r.x, r.y, r.w, r.h, 8, cur ? Colors::kCyan : Colors::kPanelMid);
        g.drawRoundRect(r.x, r.y, r.w, r.h, 8, cur ? Colors::kWhite : Colors::kGrayDark, 2);
        const BitmapFont& fp = (!L_.compact && g.measureText(g_font20, p) <= r.w - 6) ? g_font20 : g_font16;
        g.drawTextCenteredXY(fp, r.cx(), r.cy(), p, cur ? Colors::kInkDark : Colors::kPlateLight, false);
    }

    // Touch keyboard (4 rows x 10 cols)
    static const char* kRows[3] = { "ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ0123" };
    int ky0 = L_.compact ? 94 : 188;
    int kh  = L_.compact ? 28 : 48;
    int kgap = L_.compact ? 3 : 5;
    int kw  = (L_.w - (L_.compact ? 16 : 24) - 9 * kgap) / 10;
    int kx0 = (L_.w - (10 * kw + 9 * kgap)) / 2;

    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 10; ++col) {
            Rect r = { kx0 + col * (kw + kgap), ky0 + row * (kh + kgap), kw, kh };
            g.fillRoundRect(r.x, r.y, r.w, r.h, 6, Colors::kPanelMid);
            g.drawRoundRect(r.x, r.y, r.w, r.h, 6, Colors::kGrayDark, 1);
            char ch[2] = { kRows[row][col], '\0' };
            g.drawTextCenteredXY(fb, r.cx(), r.cy(), ch, Colors::kPlateLight, false);
        }
    }

    static const char kRow4[8] = { '4', '5', '6', '7', '8', '9', '-', '_' };
    int r4y = ky0 + 3 * (kh + kgap);
    for (int col = 0; col < 8; ++col) {
        Rect r = { kx0 + col * (kw + kgap), r4y, kw, kh };
        g.fillRoundRect(r.x, r.y, r.w, r.h, 6, Colors::kPanelMid);
        g.drawRoundRect(r.x, r.y, r.w, r.h, 6, Colors::kGrayDark, 1);
        char ch[2] = { kRow4[col], '\0' };
        g.drawTextCenteredXY(fb, r.cx(), r.cy(), ch, Colors::kPlateLight, false);
    }
    Rect btn_clr = { kx0 + 8 * (kw + kgap), r4y, kw, kh };
    Rect btn_del = { kx0 + 9 * (kw + kgap), r4y, kw, kh };
    g.fillRoundRect(btn_clr.x, btn_clr.y, btn_clr.w, btn_clr.h, 6, Colors::kRedDark);
    g.drawTextCenteredXY(g_font16, btn_clr.cx(), btn_clr.cy(), tr("清", "CL", "消"), Colors::kWhite, false);
    g.fillRoundRect(btn_del.x, btn_del.y, btn_del.w, btn_del.h, 6, Colors::kPanelDark);
    g.drawRoundRect(btn_del.x, btn_del.y, btn_del.w, btn_del.h, 6, Colors::kOrange, 1);
    g.drawTextCenteredXY(g_font16, btn_del.cx(), btn_del.cy(), tr("删", "BS", "削"), Colors::kOrange, false);

    // Bottom buttons
    Rect btn_back = L_.compact ? Rect{ 8, 212, 86, 24 } : Rect{ 14, 412, 128, 56 };
    Rect btn_next = L_.compact ? Rect{ 102, 212, 210, 24 } : Rect{ 154, 412, 312, 56 };
    g.drawHardShadowPanel(btn_back.x, btn_back.y, btn_back.w, btn_back.h, 10,
                          Colors::kPanelMid, Colors::kGrayDark, Colors::kShadow, 2, 2);
    g.drawTextCenteredXY(fb, btn_back.cx(), btn_back.cy(),
                         tr("◀ 返回", "◀ Back", "◀ 戻る"), Colors::kPlateLight, false);

    g.drawHardShadowPanel(btn_next.x, btn_next.y, btn_next.w, btn_next.h, 10,
                          Colors::kOrange, Colors::kPlateLight, Colors::kShadow, 2, 3);
    const char* next_lbl = tr("领 5 包卡 (50张) ▶", "Get 5 Packs (50) ▶", "5パック(50枚)受取 ▶");
    const BitmapFont& fnxt = (!L_.compact && g.measureText(fh, next_lbl) <= btn_next.w - 16) ? fh : fb;
    g.drawTextCenteredXY(fnxt, btn_next.cx(), btn_next.cy(), next_lbl, Colors::kInkDark, false);
}

// ============================================================================
// Wizard Step 2: Open 5 Random Booster Packs (10 Cards Each = 50 Cards!)
// ============================================================================
void PulseClashUi::renderPackOpen(GfxCanvas& g, uint32_t now_ms) {
    g.clear(Colors::kCozyMat);
    g.drawDotGrid(0, 0, L_.w, L_.h, 16, Colors::kCozyMatGrid);

    const BitmapFont& fh = L_.compact ? g_font20 : g_font26;
    const BitmapFont& fb = L_.compact ? g_font16 : g_font20;

    int hh = L_.compact ? 24 : 46;
    g.fillRect(0, 0, L_.w, hh, Colors::kPanelDark);
    g.fillRect(0, hh - 2, L_.w, 2, Colors::kGold);
    int opened_cnt = 0;
    for (int i = 0; i < kPacksPerInit; ++i) if (opened_packs_mask_ & (1u << i)) opened_cnt++;
    char hbuf[80];
    snprintf(hbuf, sizeof(hbuf),
             tr("2/4 · 开包领卡 (%d/5包)", "2/4 · Open Packs (%d/5)", "2/4 · パック開封 (%d/5)"),
             opened_cnt);
    g.drawTextCenteredXY(fh, L_.w / 2, hh / 2, hbuf, Colors::kPlateLight, false);

    // 5 Pack tabs
    int ty = L_.compact ? 28 : 54;
    int th = L_.compact ? 24 : 42;
    int gap = L_.compact ? 4 : 6;
    int tw = (L_.w - (L_.compact ? 16 : 24) - 4 * gap) / 5;
    int tx0 = (L_.w - (5 * tw + 4 * gap)) / 2;
    for (int i = 0; i < kPacksPerInit; ++i) {
        Rect r = { tx0 + i * (tw + gap), ty, tw, th };
        bool op = (opened_packs_mask_ & (1u << i)) != 0;
        bool cur = (i == view_pack_idx_);
        uint16_t fill = cur ? (op ? Colors::kCyan : Colors::kOrange) : (op ? Colors::kPanelMid : Colors::kPanelDark);
        uint16_t bdr  = cur ? Colors::kWhite : (op ? Colors::kCyan : Colors::kGold);
        g.fillRoundRect(r.x, r.y, r.w, r.h, 8, fill);
        g.drawRoundRect(r.x, r.y, r.w, r.h, 8, bdr, 2);
        char lbl[24];
        snprintf(lbl, sizeof(lbl), op ? tr("包%d✓", "P%d✓", "P%d✓") : tr("包%d", "P%d", "P%d"), i + 1);
        g.drawTextCenteredXY(fb, r.cx(), r.cy(), lbl,
                             cur ? Colors::kInkDark : Colors::kPlateLight, false);
    }

    bool cur_open = (opened_packs_mask_ & (1u << view_pack_idx_)) != 0;
    if (!cur_open) {
        // Stylized sealed booster foil pack in center!
        int bw = L_.compact ? 120 : 210;
        int bh = L_.compact ? 132 : 254;
        int bx = (L_.w - bw) / 2;
        int by = L_.compact ? 62 : 122 + static_cast<int>(sinf(now_ms * 0.005f) * 4.0f);
        g.drawHardShadowPanel(bx, by, bw, bh, 14, Colors::kPanelMid, Colors::kOrange, Colors::kShadow, 3, 5);
        g.fillRect(bx + 6, by + 16, bw - 12, 6, Colors::kGold);
        g.fillRect(bx + 6, by + bh - 22, bw - 12, 6, Colors::kGold);
        VectorArt::drawBoltIcon(g, bx + bw / 2, by + bh / 2 - (L_.compact ? 12 : 20), L_.compact ? 18 : 34, Colors::kGold);
        char plbl[48];
        snprintf(plbl, sizeof(plbl),
                 tr("第 %d 包 · 10 张", "Pack %d · 10 Cards", "パック %d · 10枚"),
                 view_pack_idx_ + 1);
        const BitmapFont& fpl = (!L_.compact && g.measureText(fh, plbl) <= bw - 16) ? fh : fb;
        g.drawTextCentered(fpl, bx + bw / 2, by + bh - (L_.compact ? 46 : 74), plbl, Colors::kPlateLight, false);
        g.drawTextCentered(fb, bx + bw / 2, by + bh - (L_.compact ? 26 : 44),
                           tr("点击拆开", "Tap to Open", "タップで開封"), Colors::kCyan, false);
    } else {
        // Show all 10 cards of this pack in a crisp 5x2 grid!
        int gx0 = L_.compact ? 6 : 12;
        int gy0 = L_.compact ? 56 : 104;
        int cgap = L_.compact ? 3 : 6;
        int cw = (L_.w - gx0 * 2 - 4 * cgap) / 5;
        int ch = L_.compact ? 70 : 136;
        for (int row = 0; row < 2; ++row) {
            for (int col = 0; col < 5; ++col) {
                int k = view_pack_idx_ * kCardsPerPack + row * 5 + col;
                uint8_t packed = draft_profile_.collection[k];
                Rect r = { gx0 + col * (cw + cgap), gy0 + row * (ch + cgap), cw, ch };
                drawCollectibleCard(g, r, unpackCardId(packed), unpackCardShell(packed),
                                    true, false, false, 0.0f, true);
            }
        }
        // Rarity summary bar underneath the 10 cards (when all 5 packs open)
        if (!L_.compact && opened_packs_mask_ == 0x1Fu) {
            int cnt[4] = {};
            draft_profile_.countShells(cnt);
            char sbuf[112];
            snprintf(sbuf, sizeof(sbuf),
                     tr("50张合计：红×%d  紫×%d  蓝×%d  绿×%d",
                        "50 Total: Red×%d Pur×%d Blu×%d Grn×%d",
                        "計50枚：赤×%d  紫×%d  青×%d  緑×%d"),
                     cnt[3], cnt[2], cnt[1], cnt[0]);
            g.drawTextCenteredXY(g_font20, L_.w / 2, 396, sbuf, Colors::kPlateLight, false);
        }
    }

    bool all_open = (opened_packs_mask_ == 0x1Fu);
    Rect btn_left  = L_.compact ? Rect{ 8, 208, 146, 26 } : Rect{ 14, 412, 216, 56 };
    Rect btn_right = L_.compact ? Rect{ 162, 208, 150, 26 } : Rect{ 244, 412, 222, 56 };

    g.drawHardShadowPanel(btn_left.x, btn_left.y, btn_left.w, btn_left.h, 10,
                          Colors::kPanelMid, Colors::kCyan, Colors::kShadow, 2, 2);
    g.drawTextCenteredXY(fb, btn_left.cx(), btn_left.cy(),
                         all_open ? tr("重抽 5 包", "Reroll 5 Packs", "5パック引き直し")
                                  : tr("一键全开 5 包", "Open All 5", "5パック一括開封"),
                         Colors::kPlateLight, false);

    g.drawHardShadowPanel(btn_right.x, btn_right.y, btn_right.w, btn_right.h, 10,
                          all_open ? Colors::kOrange : Colors::kCyan, Colors::kPlateLight, Colors::kShadow, 2, 3);
    g.drawTextCenteredXY(fb, btn_right.cx(), btn_right.cy(),
                         all_open ? tr("去选出战卡组 ▶", "Build Deck ▶", "デッキ編成へ ▶")
                                  : tr("拆下一包 ▶", "Next Pack ▶", "次のパック ▶"),
                         Colors::kInkDark, false);
}

// ============================================================================
// Wizard Step 3: Build Your 12-Card Deck from the 50-Card Collection!
// ============================================================================
void PulseClashUi::renderDeckBuild(GfxCanvas& g, uint32_t) {
    g.clear(Colors::kCozyMat);
    g.drawDotGrid(0, 0, L_.w, L_.h, 16, Colors::kCozyMatGrid);

    const BitmapFont& fh = L_.compact ? g_font20 : g_font26;
    const BitmapFont& fb = L_.compact ? g_font16 : g_font20;

    int hh = L_.compact ? 24 : 46;
    g.fillRect(0, 0, L_.w, hh, Colors::kPanelDark);
    g.fillRect(0, hh - 2, L_.w, 2, Colors::kCyan);

    Rect btn_back = L_.compact ? Rect{ 4, 2, 58, 20 } : Rect{ 8, 6, 84, 34 };
    g.fillRoundRect(btn_back.x, btn_back.y, btn_back.w, btn_back.h, 6, Colors::kPanelMid);
    g.drawRoundRect(btn_back.x, btn_back.y, btn_back.w, btn_back.h, 6, Colors::kGray, 1);
    g.drawTextCenteredXY(L_.compact ? g_font16 : g_font18, btn_back.cx(), btn_back.cy(),
                         tr("◀ 返回", "◀ Back", "◀ 戻る"), Colors::kPlateLight, false);

    char hbuf[80];
    snprintf(hbuf, sizeof(hbuf),
             tr("选卡组 %u/12 · 第%d/5页", "Deck %u/12 · Page %d/5", "編成 %u/12 · %d/5頁"),
             draft_profile_.deck_count, deck_page_ + 1);
    g.drawTextCenteredXY(L_.compact ? g_font16 : g_font20, L_.w / 2 + 34, hh / 2,
                         hbuf, draft_profile_.deck_count == kPlayerDeckSize ? Colors::kGreen : Colors::kGold, false);

    // 5x2 grid of 10 cards for current page
    int gx0 = L_.compact ? 6 : 12;
    int gy0 = L_.compact ? 26 : 54;
    int gap = L_.compact ? 3 : 6;
    int cw  = (L_.w - gx0 * 2 - 4 * gap) / 5;
    int ch  = L_.compact ? 84 : 168;
    for (int row = 0; row < 2; ++row) {
        for (int col = 0; col < 5; ++col) {
            int idx = deck_page_ * 10 + row * 5 + col;
            if (idx >= draft_profile_.collection_count) continue;
            uint8_t packed = draft_profile_.collection[idx];
            bool in_deck = draft_profile_.isInDeck(idx);
            Rect r = { gx0 + col * (cw + gap), gy0 + row * (ch + gap), cw, ch };
            drawCollectibleCard(g, r, unpackCardId(packed), unpackCardShell(packed),
                                true, in_deck, in_deck, 0.0f, true);
        }
    }

    int by = L_.compact ? 204 : 412;
    int bh = L_.compact ? 30 : 56;
    Rect btn_prev  = L_.compact ? Rect{ 6, by, 44, bh }    : Rect{ 10, by, 68, bh };
    Rect btn_next  = L_.compact ? Rect{ 54, by, 44, bh }   : Rect{ 84, by, 68, bh };
    Rect btn_auto  = L_.compact ? Rect{ 104, by, 92, bh }  : Rect{ 160, by, 132, bh };
    Rect btn_write = L_.compact ? Rect{ 202, by, 112, bh } : Rect{ 300, by, 170, bh };

    g.drawHardShadowPanel(btn_prev.x, btn_prev.y, btn_prev.w, btn_prev.h, 8, Colors::kPanelMid, Colors::kGrayDark, Colors::kShadow, 2, 2);
    g.drawTextCenteredXY(fh, btn_prev.cx(), btn_prev.cy(), "◀", Colors::kPlateLight, false);

    g.drawHardShadowPanel(btn_next.x, btn_next.y, btn_next.w, btn_next.h, 8, Colors::kPanelMid, Colors::kGrayDark, Colors::kShadow, 2, 2);
    g.drawTextCenteredXY(fh, btn_next.cx(), btn_next.cy(), "▶", Colors::kPlateLight, false);

    g.drawHardShadowPanel(btn_auto.x, btn_auto.y, btn_auto.w, btn_auto.h, 8, Colors::kPanelMid, Colors::kCyan, Colors::kShadow, 2, 2);
    g.drawTextCenteredXY(fb, btn_auto.cx(), btn_auto.cy(),
                         tr("智能配组", "Auto Deck", "自動編成"), Colors::kCyan, false);

    bool ready = (draft_profile_.deck_count == kPlayerDeckSize);
    g.drawHardShadowPanel(btn_write.x, btn_write.y, btn_write.w, btn_write.h, 10,
                          ready ? Colors::kOrange : Colors::kPanelMid,
                          ready ? Colors::kPlateLight : Colors::kGrayDark, Colors::kShadow, 2, 3);
    g.drawTextCenteredXY(fb, btn_write.cx(), btn_write.cy(),
                         tr("写卡完成 ▶", "Write NFC ▶", "カード書込 ▶"),
                         ready ? Colors::kInkDark : Colors::kGray, false);
}

// ============================================================================
// Wizard Step 4: Tap NFC Card Again to Write & Verify Full 50-Card Profile!
// ============================================================================
void PulseClashUi::renderWriteConfirm(GfxCanvas& g, uint32_t now_ms) {
    g.clear(Colors::kCozyMat);
    g.drawDotGrid(0, 0, L_.w, L_.h, 16, Colors::kCozyMatGrid);

    const BitmapFont& fh = L_.compact ? g_font20 : g_font26;
    const BitmapFont& fb = L_.compact ? g_font16 : g_font20;

    int hh = L_.compact ? 26 : 48;
    g.fillRect(0, 0, L_.w, hh, Colors::kPanelDark);
    g.fillRect(0, hh - 2, L_.w, 2, write_done_ok_ ? Colors::kGreen : Colors::kOrange);
    g.drawTextCenteredXY(fh, L_.w / 2, hh / 2,
                         tr("4/4 · 刷卡写入玩家档案", "4/4 · Write NFC Profile", "4/4 · NFCカード書込"),
                         Colors::kPlateLight, false);

    // Profile summary plate
    Rect pbox = L_.compact ? Rect{ 10, 32, L_.w - 20, 72 } : Rect{ 16, 62, L_.w - 32, 136 };
    g.drawHardShadowPanel(pbox.x, pbox.y, pbox.w, pbox.h, 10,
                          Colors::kPlateLight, Colors::kInkDark, Colors::kShadow, 2, 3);
    char l1[80], l2[112], l3[112];
    int cnt[4] = {};
    draft_profile_.countShells(cnt);
    snprintf(l1, sizeof(l1), tr("玩家：%s", "Player: %s", "プレイヤー：%s"), draft_profile_.name);
    snprintf(l2, sizeof(l2),
             tr("50 张卡库：红×%d  紫×%d  蓝×%d  绿×%d",
                "50 Cards: Red×%d Pur×%d Blu×%d Grn×%d",
                "50枚カード：赤×%d  紫×%d  青×%d  緑×%d"),
             cnt[3], cnt[2], cnt[1], cnt[0]);
    snprintf(l3, sizeof(l3),
             tr("出战卡组：12 张  ·  约 %dB / 504B (NTAG215)",
                "Active Deck: 12 · ~%dB / 504B (NTAG215)",
                "対戦デッキ：12枚 · 約%dB / 504B (NTAG215)"),
             estimateProfileNdefBytes(draft_profile_));

    g.drawText(fh, pbox.x + 14, pbox.y + (L_.compact ? 6 : 14), l1, Colors::kInkDark, false);
    g.drawTextClipped(fb, pbox.x + 14, pbox.y + (L_.compact ? 30 : 56), pbox.w - 28, l2, Colors::kOrange, false);
    if (!L_.compact) {
        g.drawTextClipped(g_font16, pbox.x + 14, pbox.y + 96, pbox.w - 28, l3, Colors::kGrayDark, false);
    }

    // Live NFC Radar / Verification Status Box
    Rect rbox = L_.compact ? Rect{ 10, 112, L_.w - 20, 80 } : Rect{ 16, 214, L_.w - 32, 178 };
    bool pulse = !write_done_ok_ && (((now_ms / 400) & 1) == 0);
    g.drawHardShadowPanel(rbox.x, rbox.y, rbox.w, rbox.h, 12,
                          Colors::kPanelDark, write_done_ok_ ? Colors::kGreen : (pulse ? Colors::kOrange : Colors::kCyan),
                          Colors::kShadow, 3, 4);

    int wr = L_.compact ? 14 : (write_done_ok_ ? 24 : (22 + ((now_ms / 300) % 3) * 4));
    VectorArt::drawNfcWaveIcon(g, L_.w / 2, rbox.y + (L_.compact ? 26 : 62), wr, nfc_status_col_);
    const BitmapFont& fst = (g.measureText(fb, nfc_status_line_) <= rbox.w - 20) ? fb : g_font16;
    g.drawTextCentered(fst, L_.w / 2, rbox.y + (L_.compact ? 50 : 114), nfc_status_line_, Colors::kPlateLight, false);
    if (!L_.compact && !write_done_ok_) {
        g.drawTextCentered(g_font16, L_.w / 2, rbox.y + 146,
                           tr("请保持卡片贴紧顶部约 0.5 秒直到提示校验成功",
                              "Hold card flat on top ~0.5s until verified",
                              "検証完了まで上部NFCに約0.5秒かざしてください"),
                           Colors::kGray, false);
    }

    Rect btn_left  = L_.compact ? Rect{ 10, 202, 138, 30 } : Rect{ 16, 410, 196, 56 };
    Rect btn_right = L_.compact ? Rect{ 158, 202, 152, 30 } : Rect{ 226, 410, 238, 56 };
    g.drawHardShadowPanel(btn_left.x, btn_left.y, btn_left.w, btn_left.h, 10,
                          Colors::kPanelMid, Colors::kGrayDark, Colors::kShadow, 2, 2);
    g.drawTextCenteredXY(fb, btn_left.cx(), btn_left.cy(),
                         tr("◀ 修改卡组", "◀ Edit Deck", "◀ 編成修正"), Colors::kPlateLight, false);

    g.drawHardShadowPanel(btn_right.x, btn_right.y, btn_right.w, btn_right.h, 10,
                          write_done_ok_ ? Colors::kGreen : Colors::kOrange, Colors::kPlateLight, Colors::kShadow, 2, 3);
    g.drawTextCenteredXY(fb, btn_right.cx(), btn_right.cy(),
                         write_done_ok_ ? tr("立即开战 ▶", "Start Duel ▶", "すぐ対戦 ▶")
                                        : tr("先直接试玩 ▶", "Play Now ▶", "まず試遊 ▶"),
                         Colors::kInkDark, false);
}

// ============================================================================
// Game Over Screen
// ============================================================================
void PulseClashUi::renderGameOver(GfxCanvas& g, uint32_t now_ms) {
    bool win = (eng_.winner() == 0);
    if (!L_.compact) {
        g.blitRgb565(title_bg_ram_);
    } else {
        g.clear(Colors::kCozyMat);
        g.drawDotGrid(0, 0, L_.w, L_.h, 18, Colors::kCozyMatGrid);
    }

    const BitmapFont& ft = L_.compact ? g_font26 : g_font34;
    const BitmapFont& fb = L_.compact ? g_font16 : g_font20;
    g.drawTextOutlinedCentered(ft, L_.w / 2, L_.compact ? 14 : 32,
                               win ? tr("对决胜利", "VICTORY", "バトル勝利")
                                   : tr("对决落败", "DEFEAT", "バトル敗北"),
                               win ? Colors::kCozyMint : Colors::kCozyOrange,
                               rgb565(18, 30, 36), L_.compact ? 2 : 3,
                               Colors::kBlack, L_.compact ? 2 : 4);

    Rect face = L_.compact ? Rect{ L_.w / 2 - 44, 48, 88, 60 } : Rect{ L_.w / 2 - 60, 108, 120, 112 };
    MangaFaceRenderer::draw(g, face, win ? MangaExpr::DEFEAT_KO : MangaExpr::VICTORY_STAR,
                            now_ms, 0.0f, 0.0f, false);

    Rect sbox = L_.compact ? Rect{ 24, 116, L_.w - 48, 52 } : Rect{ 44, 242, L_.w - 88, 98 };
    g.drawSoftShadowPanel(sbox.x, sbox.y, sbox.w, sbox.h, 14, Colors::kCozyIvory, Colors::kPlateSub, 1, 4);
    char s1[80], s2[64];
    snprintf(s1, sizeof(s1), "%s HP %d  ·  STACKCHAN HP %d",
             active_profile_.loaded ? active_profile_.name : tr("我方", "YOU", "自分"),
             eng_.baseHp(0), eng_.baseHp(1));
    snprintf(s2, sizeof(s2), tr("共 %d 回合", "%d Turns", "全 %d ターン"), eng_.turnNumber());
    g.drawTextCenteredXY(fb, sbox.cx(), sbox.y + sbox.h * 32 / 100, s1, Colors::kCozyInk, false);
    g.drawTextCenteredXY(fb, sbox.cx(), sbox.y + sbox.h * 68 / 100, s2, Colors::kCozyOrangeDk, false);

    Rect btn_again = L_.compact ? Rect{ 24, 178, 152, 42 } : Rect{ 44, 364, 210, 62 };
    Rect btn_home  = L_.compact ? Rect{ 184, 178, 112, 42 } : Rect{ 270, 364, 166, 62 };
    const BitmapFont& fbtn = L_.compact ? g_font20 : g_font26;
    g.drawSoftShadowPanel(btn_again.x, btn_again.y, btn_again.w, btn_again.h, 16,
                          Colors::kCozyOrange, Colors::kCozyOrangeDk, 2, 4);
    g.drawTextCenteredXY(fbtn, btn_again.cx(), btn_again.cy(),
                         tr("再来一局", "Play Again", "もう一戦"), Colors::kWhite, true);

    g.drawSoftShadowPanel(btn_home.x, btn_home.y, btn_home.w, btn_home.h, 16,
                          Colors::kCozyIvory, Colors::kCozyMint, 2, 4);
    g.drawTextCenteredXY(fbtn, btn_home.cx(), btn_home.cy(),
                         tr("返回主页", "Home", "ホーム"), Colors::kCozyInk, false);
}
