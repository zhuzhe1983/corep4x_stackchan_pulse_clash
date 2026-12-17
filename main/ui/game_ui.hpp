#pragma once

#include <cstdint>
#include "app_settings.hpp"
#include "board_hal.hpp"
#include "bot_mood.hpp"
#include "gfx.hpp"
#include "layout.hpp"
#include "nfc_st25r3916.hpp"
#include "player_profile.hpp"
#include "pulse_engine.hpp"

enum class ScreenMode : uint8_t {
    TITLE = 0,
    DUEL,
    GAME_OVER,
    DECK_VIEW,          // View current NFC user's 12-card deck (or default deck) cleanly!
    // Guided NFC Player Card Initialization & Deck Studio Wizard:
    NFC_INIT_ASK,       // Step 0: Detected blank/uninitialized NFC card -> ask user to initialize?
    NAME_INPUT,         // Step 1: Register player name (presets + touch keyboard)
    PACK_OPEN,          // Step 2: Open 5 gift packs x 10 cards = 50 cards (Green/Blue/Purple/Red shells!)
    DECK_BUILD,         // Step 3: Pick 12-card active deck from the 50-card collection
    NFC_WRITE_CONFIRM,  // Step 4: Tap NFC card again to write NTAG215 NDEF + read-back verify!
};

struct PlayBanner {
    bool active = false;
    int card_id = -1;
    CardShell shell = CardShell::GREEN;
    int actor_seat = 0;
    bool via_nfc = false;
    char text[112] = {};
    uint32_t start_ms = 0;
    uint32_t hold_ms = 520; // Hold centered ~0.52s
    uint32_t fly_ms  = 115; // Shrink-fly into top-left L_.turn_badge in ~3-4 frames @ 30 FPS!
};

struct BattleLogEntry {
    uint16_t turn = 1;
    uint8_t  seat = 0;       // 0=player, 1=StackChan, 2=system
    int8_t   card_id = -1;
    CardShell shell = CardShell::GREEN;
    char     text[112] = {};
};

struct ToastBanner {
    char text[112] = {};
    uint16_t color = Colors::kCyan;
    uint32_t until_ms = 0;
};

class PulseClashUi {
public:
    void init(int screen_w, int screen_h);

    void onTouch(const TouchPoint& pt, uint32_t now_ms);
    void onNfcTag(const NfcTagEvent& tag, uint32_t now_ms);
    void onHeadPet(uint32_t now_ms);
    void onImuShake(uint32_t now_ms);

    void update(uint32_t now_ms);
    void render(GfxCanvas& g, uint32_t now_ms);

private:
    void startNewDuel(uint32_t now_ms);
    void drainEngineEvents(uint32_t now_ms);
    void showToast(const char* text, uint16_t color, uint32_t now_ms, uint32_t dur_ms = 1600);
    void lockInputs(uint32_t now_ms, uint32_t duration_ms);
    void pushBattleLog(int seat, int card_id, CardShell shell, const char* text);
    void triggerPlayBanner(int card_id, CardShell shell, int actor_seat, bool via_nfc,
                           const char* text, uint32_t now_ms);

    // 4-way card play (swipe up, hold >=380ms, double-tap, tap card + tap table)
    bool tryPlayHandCard(int hand_idx, bool via_nfc, uint32_t now_ms, int direct_target_slot = -1);
    void openSettings(uint32_t now_ms);
    void handleTapAt(int x, int y, uint32_t now_ms);
    void handleSettingsTouch(int x, int y, bool is_drag, uint32_t now_ms);
    void handleLogTouch(int x, int y, bool is_drag, uint32_t now_ms);
    void handleExitMenuTap(int x, int y, uint32_t now_ms);

    // My Deck Viewer & NFC Player Initialization Wizard handlers
    void enterMyDeckView(uint32_t now_ms);
    void beginPlayerInitWizard(uint32_t now_ms, bool skip_ask = false);
    void enterDeckBuilderForActive(uint32_t now_ms);
    void handleDeckViewTap(int x, int y, uint32_t now_ms);
    void handleDeckViewDrag(int x, int y, bool is_start);
    void handleInitAskTap(int x, int y, uint32_t now_ms);
    void handleNameInputTap(int x, int y, uint32_t now_ms);
    void handlePackOpenTap(int x, int y, uint32_t now_ms);
    void handleDeckBuildTap(int x, int y, uint32_t now_ms);
    void handleDeckBuildDrag(int x, int y, bool is_start);
    void handleWriteConfirmTap(int x, int y, uint32_t now_ms);

    // Pure-vector screen renderers
    void renderTitle(GfxCanvas& g, uint32_t now_ms);
    void renderDuel(GfxCanvas& g, uint32_t now_ms);
    void renderSettingsOverlay(GfxCanvas& g, uint32_t now_ms);
    void renderBattleLogOverlay(GfxCanvas& g, uint32_t now_ms);
    void renderExitMenuOverlay(GfxCanvas& g, uint32_t now_ms);
    void renderGameOver(GfxCanvas& g, uint32_t now_ms);

    // My Deck Viewer & Wizard renderers
    void renderDeckView(GfxCanvas& g, uint32_t now_ms);
    void renderInitAsk(GfxCanvas& g, uint32_t now_ms);
    void renderNameInput(GfxCanvas& g, uint32_t now_ms);
    void renderPackOpen(GfxCanvas& g, uint32_t now_ms);
    void renderDeckBuild(GfxCanvas& g, uint32_t now_ms);
    void renderWriteConfirm(GfxCanvas& g, uint32_t now_ms);

    // Shared Hearthstone × Concept C Deck Studio components
    void drawHeroCollectibleCard(GfxCanvas& g, const Rect& r, uint8_t card_id, CardShell shell) const;
    void drawManaCurveWidget(GfxCanvas& g, const Rect& r, const int curve[6], int highlight_bucket) const;

    // Shared pure-vector card & battle components
    void drawCollectibleCard(GfxCanvas& g, const Rect& r, uint8_t card_id, CardShell shell,
                             bool playable, bool highlighted, bool selected_check,
                             float hold_progress, bool compact_tile) const;
    void renderTopBar(GfxCanvas& g, uint32_t now_ms);
    void renderStatusPlate(GfxCanvas& g, const Rect& r, const char* name,
                           int hp, int max_hp, int energy, int max_energy,
                           const char* badge, uint16_t accent, bool is_enemy);
    void renderBoardRow(GfxCanvas& g, const Rect& area, int seat, uint32_t now_ms);
    void renderHandDeck(GfxCanvas& g, uint32_t now_ms);

    int handMaxScroll(int count) const;
    int boardMaxScroll(const Rect& area, int count) const;
    void clampScrollOffsets();
    Rect handCardRect(int idx, int count) const;
    Rect boardUnitRect(const Rect& area, int seat, int idx, int count) const;

    UiLayout L_;
    ScreenMode screen_ = ScreenMode::TITLE;
    ScreenMode return_screen_ = ScreenMode::TITLE;
    bool settings_open_ = false;
    bool settings_consumed_press_ = false;
    AppSettings settings_backup_;

    bool exit_menu_open_ = false;
    bool exit_menu_consumed_press_ = false;
    uint32_t exit_menu_open_ms_ = 0;

    PulseEngine eng_;
    BotMoodDirector mood_;

    // Active loaded Player Profile (from NTAG215 NFC card or newly created!)
    PlayerProfile active_profile_;
    PlayerProfile draft_profile_;

    // Touch, Hold-to-Play, Double-Tap & Direct-Drag state
    bool was_pressed_ = false;
    int press_x_ = 0, press_y_ = 0;
    int last_x_ = 0, last_y_ = 0;
    uint32_t press_ms_ = 0;
    uint32_t input_lock_until_ms_ = 0;
    uint32_t settings_open_ms_ = 0;
    float gaze_x_ = 0.0f, gaze_y_ = 0.0f;

    int drag_hand_idx_ = -1;
    int drag_hand_dy_ = 0;
    bool hold_fired_ = false;
    int inspect_hand_idx_ = -1;
    int last_tap_hand_idx_ = -1;
    uint32_t last_tap_hand_ms_ = 0;

    int drag_unit_slot_ = -1;
    int drag_unit_dy_ = 0;
    int last_tap_unit_slot_ = -1;
    uint32_t last_tap_unit_ms_ = 0;

    // Horizontal scrolling for hand & both board rows (fixed full card widths!)
    enum class ScrollZone : uint8_t { NONE = 0, HAND, PLAYER_BOARD, ENEMY_BOARD };
    enum class DragAxis   : uint8_t { NONE = 0, HORIZONTAL, VERTICAL };
    int hand_scroll_x_ = 0;
    int board_scroll_x_[2] = { 0, 0 }; // 0=player board, 1=enemy board
    ScrollZone scroll_zone_ = ScrollZone::NONE;
    DragAxis drag_axis_ = DragAxis::NONE;
    int scroll_start_offset_ = 0;

    int pending_card_hand_idx_ = -1;
    int selected_attacker_slot_ = -1;

    // Restrained visual feedback & full Battle History Log
    PlayBanner play_banner_;
    ToastBanner toast_;
    uint32_t shake_until_ms_ = 0;
    int shake_amp_ = 0;
    uint32_t turn_badge_pulse_until_ms_ = 0;

    static constexpr int kMaxBattleLog = 32;
    BattleLogEntry battle_log_[kMaxBattleLog] = {};
    int battle_log_count_ = 0;
    bool log_open_ = false;
    bool log_consumed_press_ = false;
    uint32_t log_open_ms_ = 0;
    int log_scroll_ = 0;
    int log_drag_start_y_ = 0;
    int log_drag_start_scroll_ = 0;

    // Bot pacing & optional turn countdown
    uint32_t next_bot_step_ms_ = 0;
    uint32_t player_turn_start_ms_ = 0;
    uint32_t last_update_ms_ = 0;
    int last_timer_beep_sec_ = -1;

    // NFC Wizard state
    NfcTagEvent last_nfc_ev_;
    uint32_t last_nfc_seen_ms_ = 0;
    uint8_t opened_packs_mask_ = 0; // bit 0..4 for packs 1..5
    int view_pack_idx_ = 0;         // 0..4 currently displayed pack
    int deck_page_ = 0;             // Filtered binder page inside DECK_BUILD
    int deck_filter_ = 0;           // 0=All, 1=Main, 2=Attach, 3=Spell
    int deck_strip_scroll_ = 0;     // Vertical scroll (px) for Hearthstone Card Strip
    int deck_drag_start_y_ = 0;
    int deck_drag_start_scroll_ = 0;
    bool deck_strip_dragging_ = false;
    bool deck_did_drag_ = false;
    int deck_view_page_ = 0;        // Unused legacy / cost bucket highlight (-1=none)
    int deck_view_sel_ = 0;         // Selected card strip index inside DECK_VIEW
    bool write_done_ok_ = false;
    char nfc_status_line_[128] = {};
    uint16_t nfc_status_col_ = Colors::kCyan;

    // PSRAM-cached copies of 480x480 backdrops for 10x faster 30+ FPS blitting
    Rgb565Image arena_bg_ram_ = {};
    Rgb565Image title_bg_ram_ = {};
};
