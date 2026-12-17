#pragma once

#include <cstdint>

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    bool contains(int px, int py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
    int cx() const { return x + w / 2; }
    int cy() const { return y + h / 2; }
};

enum class LayoutMode : uint8_t {
    P4X_480 = 0, // M5Stack CoreP4X: 480x480 Square Pokémon Digital Battle Layout
    S3_320  = 1, // M5Stack CoreS3:  320x240 Landscape Pokémon Digital Battle Layout
};

struct UiLayout {
    LayoutMode mode = LayoutMode::P4X_480;
    int w = 480;
    int h = 480;
    bool compact = false;

    // Top digital bezel bar
    Rect top_bar;
    Rect turn_badge;
    Rect nfc_pill;
    Rect btn_settings;
    Rect btn_exit;

    // Clean Pokémon battle stage (zero instructional hint strips!)
    Rect stage_box;

    // Upper-left: Enemy Pokémon status plate | Upper-right: Enemy digital pad + StackChan avatar
    Rect enemy_plate;
    Rect enemy_avatar;
    int enemy_pad_cx = 0, enemy_pad_cy = 0, enemy_pad_rx = 0, enemy_pad_ry = 0;

    // Mid rows: Enemy deployed units + Player deployed units (with foreground Pokémon pad)
    Rect enemy_board;
    Rect dialogue_bar;
    Rect player_board;
    int player_pad_cx = 0, player_pad_cy = 0, player_pad_rx = 0, player_pad_ry = 0;

    // Lower-left: End Turn / Action button | Lower-right: Player Pokémon status plate
    Rect btn_end_turn;
    Rect player_plate;

    // Bottom Direct-Play Hand Deck Console (no wasted info_strip height!)
    Rect hand_dock;
    Rect hand_area;
    int hand_card_w = 90;
    int hand_card_h = 136;
    int swipe_threshold = 36;

    static UiLayout forScreen(int width, int height) {
        UiLayout L;
        L.w = width;
        L.h = height;

        if (width >= 440 && height >= 440) {
            // =================================================================
            // M5Stack CoreP4X (480x480, 2.64" 257 PPI) — Concept C Cozy Tabletop
            // Coordinates pixel-aligned to baked g_arena_bg coasters & card tray!
            // =================================================================
            L.mode = LayoutMode::P4X_480;
            L.compact = false;

            L.top_bar      = { 0,   0, 480, 44 };
            L.turn_badge   = { 12,  5, 148, 34 };
            L.nfc_pill     = { 168, 5, 186, 34 };
            L.btn_exit     = { 364, 5, 44,  34 };
            L.btn_settings = { 420, 5, 48,  34 };

            L.stage_box    = { 0,  44, 480, 332 };

            // Upper half: Compact 2-row ivory Enemy Plaque + 3D Toy StackChan near right mat edge
            L.enemy_plate  = { 14,  58, 294, 66 };
            L.enemy_avatar = { 331, 44, 116, 108 };
            L.enemy_pad_cx = 388;
            L.enemy_pad_cy = 136;
            L.enemy_pad_rx = 57;
            L.enemy_pad_ry = 37;

            // Mid tabletop: Chunky readable ceramic unit tokens + cozy speech bubble
            L.enemy_board  = { 16, 152, 448, 66 };
            L.dialogue_bar = { 16, 158, 448, 46 };

            // Player frontline units over lower-left glowing mint coaster (near left mat edge)
            L.player_board = { 16, 228, 448, 68 };
            L.player_pad_cx = 93;
            L.player_pad_cy = 276;
            L.player_pad_rx = 59;
            L.player_pad_ry = 39;

            // Lower stage: Tactile tangerine END TURN button + 2-row ivory Player Plaque
            L.btn_end_turn = { 14,  306, 148, 62 };
            L.player_plate = { 170, 306, 296, 62 };

            // Recessed dark desk tray at bottom (cards peek softly above y=384 tray lip!)
            L.hand_dock    = { 0,  376, 480, 104 };
            L.hand_area    = { 10, 374, 460, 102 };
            L.hand_card_w  = 92;
            L.hand_card_h  = 98;
            L.swipe_threshold = 28;
        } else {
            // =================================================================
            // M5Stack CoreS3 (320x240) — Compact Landscape Pokémon Layout
            // =================================================================
            L.mode = LayoutMode::S3_320;
            L.compact = true;

            L.top_bar      = { 0,   0, 320, 24 };
            L.turn_badge   = { 4,   2, 92,  20 };
            L.nfc_pill     = { 100, 2, 126, 20 };
            L.btn_exit     = { 232, 2, 40,  20 };
            L.btn_settings = { 276, 2, 40,  20 };

            L.stage_box    = { 0,  24, 320, 158 };

            L.enemy_plate  = { 4,  26, 212, 44 };
            L.enemy_avatar = { 246, 26, 62, 46 };
            L.enemy_pad_cx = 277;
            L.enemy_pad_cy = 72;
            L.enemy_pad_rx = 38;
            L.enemy_pad_ry = 10;

            L.enemy_board  = { 4,  74, 312, 32 };
            L.dialogue_bar = { 4,  76, 312, 26 };

            L.player_board = { 4, 109, 312, 32 };
            L.player_pad_cx = 76;
            L.player_pad_cy = 140;
            L.player_pad_rx = 68;
            L.player_pad_ry = 10;

            L.btn_end_turn = { 4,   145, 90,  34 };
            L.player_plate = { 98,  144, 218, 36 };

            L.hand_dock    = { 0, 182, 320, 58 };
            L.hand_area    = { 2, 185, 316, 52 };
            L.hand_card_w  = 60;
            L.hand_card_h  = 50;
            L.swipe_threshold = 22;
        }
        return L;
    }
};
