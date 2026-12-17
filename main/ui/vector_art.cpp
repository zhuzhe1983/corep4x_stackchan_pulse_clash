#include "vector_art.hpp"

#include <algorithm>
#include <cmath>

namespace VectorArt {

void drawGearIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    constexpr float kTwoPi = 6.2831853f;
    for (int i = 0; i < 8; ++i) {
        float a = kTwoPi * i / 8.0f;
        int tx = cx + static_cast<int>(cosf(a) * r);
        int ty = cy + static_cast<int>(sinf(a) * r);
        g.fillCircle(tx, ty, std::max(2, r / 4), color);
    }
    g.drawCircle(cx, cy, std::max(3, r * 3 / 4), color, std::max(2, r / 4));
    g.fillCircle(cx, cy, std::max(2, r / 3), Colors::kPanelDark);
}

void drawResetIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    // Open circular arc + crisp arrowhead
    constexpr float kPi = 3.1415926f;
    int px = 0, py = 0;
    for (int i = 0; i <= 14; ++i) {
        float a = -kPi * 0.25f + (kPi * 1.55f * i) / 14.0f;
        int nx = cx + static_cast<int>(cosf(a) * r);
        int ny = cy + static_cast<int>(sinf(a) * r);
        if (i > 0) g.drawLine(px, py, nx, ny, color, 2);
        px = nx; py = ny;
    }
    int ax = cx + static_cast<int>(cosf(-kPi * 0.25f) * r);
    int ay = cy + static_cast<int>(sinf(-kPi * 0.25f) * r);
    g.fillTriangle(ax + 3, ay + 2, ax - 5, ay + 2, ax + 1, ay - 5, color);
}

void drawExitIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    // Crisp door-frame + right-pointing exit arrow icon
    const int thick = std::max(2, r / 4);
    const int left  = cx - r;
    const int top   = cy - r;
    const int bot   = cy + r;
    const int door_r = cx + r / 6;

    // U-shaped door frame on left side
    g.fillRect(left, top, thick, bot - top + 1, color);
    g.fillRect(left, top, door_r - left + 1, thick, color);
    g.fillRect(left, bot - thick + 1, door_r - left + 1, thick, color);

    // Horizontal arrow shaft exiting right
    int shaft_x0 = cx - r / 3;
    int shaft_x1 = cx + r - std::max(3, r / 2);
    g.fillRect(shaft_x0, cy - thick / 2, std::max(2, shaft_x1 - shaft_x0 + 1), thick, color);

    // Crisp right-pointing triangle arrowhead
    int head_h = std::max(4, r * 3 / 5);
    g.fillTriangle(cx + r + 1, cy,
                   shaft_x1 - 1, cy - head_h,
                   shaft_x1 - 1, cy + head_h,
                   color);
}

void drawNfcWaveIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    // Crisp NFC card outline + 3 radio arcs
    int cw = r * 5 / 4;
    int ch = r * 3 / 2;
    g.drawRoundRect(cx - r, cy - ch / 2, cw, ch, 3, color, 2);
    g.fillRect(cx - r + 3, cy - ch / 2 + 4, cw - 6, 2, color);
    for (int ring = 0; ring < 3; ++ring) {
        int rad = std::max(3, r / 2 + ring * std::max(3, r / 3));
        int prev_x = 0, prev_y = 0;
        for (int s = 0; s <= 8; ++s) {
            float a = -0.85f + (1.70f * s) / 8.0f;
            int nx = cx + r / 5 + static_cast<int>(cosf(a) * rad);
            int ny = cy + static_cast<int>(sinf(a) * rad);
            if (s > 0) g.drawLine(prev_x, prev_y, nx, ny, color, 2);
            prev_x = nx; prev_y = ny;
        }
    }
}

void drawBoltIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    g.fillTriangle(cx + r / 5, cy - r, cx - r * 3 / 4, cy + r / 8, cx + r / 8, cy + r / 8, color);
    g.fillTriangle(cx - r / 5, cy + r, cx + r * 3 / 4, cy - r / 8, cx - r / 8, cy - r / 8, color);
}

void drawShieldIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    g.fillRect(cx - r * 3 / 4, cy - r * 3 / 4, r * 3 / 2, r, color);
    g.fillTriangle(cx - r * 3 / 4, cy + r / 4, cx + r * 3 / 4, cy + r / 4, cx, cy + r, color);
    g.fillRect(cx - r / 3, cy - r / 2, r * 2 / 3, r / 2, Colors::kPanelDark);
}

void drawSwordIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    g.drawLine(cx - r * 2 / 3, cy + r * 2 / 3, cx + r * 3 / 4, cy - r * 3 / 4, color, 3);
    g.drawLine(cx - r / 2, cy + r / 6, cx + r / 6, cy + r / 2, color, 2);
    g.fillCircle(cx - r * 2 / 3, cy + r * 2 / 3, 2, color);
}

void drawSnowflakeIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    g.drawLine(cx - r, cy, cx + r, cy, color, 2);
    g.drawLine(cx, cy - r, cx, cy + r, color, 2);
    int d = r * 7 / 10;
    g.drawLine(cx - d, cy - d, cx + d, cy + d, color, 2);
    g.drawLine(cx - d, cy + d, cx + d, cy - d, color, 2);
}

void drawBrightnessIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    g.fillCircle(cx, cy, std::max(3, r / 2), color);
    constexpr float kTwoPi = 6.2831853f;
    for (int i = 0; i < 8; ++i) {
        float a = kTwoPi * i / 8.0f;
        int x0 = cx + static_cast<int>(cosf(a) * (r * 0.72f));
        int y0 = cy + static_cast<int>(sinf(a) * (r * 0.72f));
        int x1 = cx + static_cast<int>(cosf(a) * (r * 1.12f));
        int y1 = cy + static_cast<int>(sinf(a) * (r * 1.12f));
        g.drawLine(x0, y0, x1, y1, color, 2);
    }
}

void drawSpeakerIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color, bool muted) {
    g.fillRect(cx - r, cy - r / 3, r / 2 + 1, r * 2 / 3, color);
    g.fillTriangle(cx - r / 2, cy - r / 3, cx + r / 5, cy - r * 3 / 4, cx + r / 5, cy + r * 3 / 4, color);
    g.fillTriangle(cx - r / 2, cy + r / 3, cx - r / 2, cy - r / 3, cx + r / 5, cy + r * 3 / 4, color);
    if (muted) {
        g.drawLine(cx + r / 3, cy - r / 2, cx + r, cy + r / 2, Colors::kRed, 2);
        g.drawLine(cx + r, cy - r / 2, cx + r / 3, cy + r / 2, Colors::kRed, 2);
    } else {
        g.drawLine(cx + r / 2, cy - r / 3, cx + r / 2 + 2, cy + r / 3, color, 2);
        g.drawLine(cx + r * 4 / 5, cy - r * 3 / 5, cx + r * 4 / 5 + 2, cy + r * 3 / 5, color, 2);
    }
}

void drawServoIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    g.drawRoundRect(cx - r, cy - r * 2 / 3, r * 2, r * 4 / 3, 3, color, 2);
    g.drawCircle(cx - r / 3, cy, std::max(3, r / 3), color, 2);
    g.drawLine(cx - r / 3, cy, cx + r * 2 / 3, cy - r / 2, Colors::kOrange, 3);
    g.fillCircle(cx - r / 3, cy, 2, Colors::kOrange);
}

void drawUpArrowIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color) {
    g.fillTriangle(cx, cy - r, cx - r, cy + r / 5, cx + r, cy + r / 5, color);
    g.fillRect(cx - r / 3, cy + r / 5, r * 2 / 3, r * 3 / 4, color);
}

void drawBatteryPip(GfxCanvas& g, int x, int y, int w, int h, bool filled) {
    // Concept C cute miniature vertical rechargeable battery cell!
    int cap_w = std::max(4, w / 2);
    int cap_h = 2;
    g.fillRect(x + (w - cap_w) / 2, y, cap_w, cap_h, Colors::kGray);
    int by = y + cap_h;
    int bh = std::max(6, h - cap_h);
    uint16_t body_col = filled ? Colors::kCozyOrange : rgb565(220, 214, 204);
    uint16_t rim_col  = filled ? Colors::kCozyOrangeDk : Colors::kGray;
    g.fillRoundRect(x, by, w, bh, 3, body_col);
    if (filled) {
        // Glossy vertical shine on left side of battery cell
        g.fillRect(x + 2, by + 2, 2, std::max(2, bh - 4), Colors::kCozyGold);
    }
    g.drawRoundRect(x, by, w, bh, 3, rim_col, 1);
}

void drawBatteryMeter(GfxCanvas& g, int x, int y, int w, int h, int energy, int max_energy) {
    // Concept C horizontal segmented rechargeable battery pack!
    if (max_energy <= 0) max_energy = 1;
    energy = std::clamp(energy, 0, max_energy);
    int cap_w = std::max(3, h / 5);
    int cap_h = std::max(6, h / 2);
    int body_w = std::max(14, w - cap_w - 1);
    int rad = std::min(5, h / 3);

    // Positive battery terminal nub on right
    g.fillRoundRect(x + body_w, y + (h - cap_h) / 2, cap_w + 1, cap_h, 2, Colors::kGray);

    // Outer casing
    g.fillRoundRect(x, y, body_w, h, rad, rgb565(222, 220, 214));
    g.drawRoundRect(x, y, body_w, h, rad, rgb565(120, 128, 134), 2);

    // Crisp segmented orange/gold charge cells inside
    int pad = 3;
    int iw = std::max(4, body_w - pad * 2);
    int ih = std::max(4, h - pad * 2);
    int segs = std::clamp(max_energy, 1, 10);
    int gap = (segs <= 6) ? 2 : 1;
    int cell_w = (iw - gap * (segs - 1)) / segs;

    if (cell_w >= 3) {
        int used_w = segs * cell_w + (segs - 1) * gap;
        int sx0 = x + pad + (iw - used_w) / 2;
        for (int i = 0; i < segs; ++i) {
            int cx = sx0 + i * (cell_w + gap);
            bool on = (i < energy);
            uint16_t fill = on ? Colors::kCozyOrange : rgb565(204, 200, 192);
            g.fillRoundRect(cx, y + pad, cell_w, ih, (cell_w >= 5) ? 2 : 1, fill);
            if (on && ih >= 6) {
                g.fillRect(cx + 1, y + pad + 1, std::max(1, cell_w - 2), 2, Colors::kCozyGold);
            }
        }
    } else {
        // Fallback smooth bar when ultra-compact
        int fw = (iw * energy) / max_energy;
        if (fw > 0) {
            g.fillRoundRect(x + pad, y + pad, fw, ih, 2, Colors::kCozyOrange);
            if (ih >= 5) g.fillRect(x + pad + 1, y + pad + 1, std::max(1, fw - 2), 2, Colors::kCozyGold);
        }
    }
}

static int cardArtToCozySprite(uint8_t art_idx) {
    switch (art_idx) {
        case 0: case 1: case 2: case 7: return 0; // M5Stamp
        case 3: case 4:                 return 1; // M5AtomS3
        case 5:                         return 2; // M5AtomS3R Cam
        case 6:                         return 3; // M5Atom Echo
        case 10: case 11:               return 4; // M5StickC Plus
        case 8: case 9: case 12: case 13: return 5; // M5CoreS3
        case 14:                        return 6; // M5Dial
        case 15:                        return 7; // Cardputer
        case 16: case 17:               return 8; // CoreP4X / StamPLC
        case 18: case 19:               return 9; // Pulse Bolt / ArcWave
        case 20:                        return 10; // Emergency Stop (Ice)
        case 21: case 22:               return 11; // Reset / Shutdown
        case 23:                        return 12; // Repair Protocol
        case 24: case 26:               return 13; // Overclock / AiFlow
        case 25:                        return 14; // Parallel Compile
        case 27:                        return 15; // Cyber Seize Magnet
        case 28: case 29: case 30:      return 16; // Servo / Accessory Hat
        case 31:                        return 17; // Backup Battery
        default:                        return 1;
    }
}

// ============================================================================
// Cozy Tabletop 3D Toy Card Illustrations (Baked HD Nano Banana Sprites!)
// ============================================================================
void drawCardGadgetIcon(GfxCanvas& g, int cx, int cy, int size, const CardDef& card, uint16_t accent) {
    (void)accent;
    int sidx = cardArtToCozySprite(card.art_idx);
    if (sidx >= 0 && sidx < kCozyIconCount && size >= 14) {
        g.blitAlphaSpriteScaled(cx - size / 2, cy - size / 2, size, size, g_cozy_icons[sidx]);
        return;
    }
    int half = size / 2;
    uint16_t body = Colors::kPlateLight;
    uint16_t dark = Colors::kInkDark;

    switch (card.art_idx) {
        // ---- STAMP series (0, 1, 2, 7): Square PCB Stamp with castellated gold edge pins ----
        case 0: case 1: case 2: case 7: {
            int s = size * 3 / 4;
            int x0 = cx - s / 2, y0 = cy - s / 2;
            // Castellated gold edge pads
            for (int i = 0; i < 4; ++i) {
                int off = 4 + (s - 10) * i / 3;
                g.fillRect(x0 - 3, y0 + off, 4, 3, Colors::kGold);
                g.fillRect(x0 + s - 1, y0 + off, 4, 3, Colors::kGold);
                g.fillRect(x0 + off, y0 - 3, 3, 4, Colors::kGold);
                g.fillRect(x0 + off, y0 + s - 1, 3, 4, Colors::kGold);
            }
            g.fillChamferRect(x0, y0, s, s, 4, Colors::kPanelDark);
            g.drawChamferRect(x0, y0, s, s, 4, accent, 2);
            // Center MCU shield can
            int inner = s / 2;
            g.fillRoundRect(cx - inner / 2, cy - inner / 2, inner, inner, 2, body);
            g.fillCircle(cx - inner / 4, cy - inner / 4, 2, Colors::kOrange);
            if (card.art_idx == 1) {
                // Rush lightning streak
                drawBoltIcon(g, cx + 2, cy + 1, inner / 3, Colors::kOrange);
            } else if (card.art_idx == 2) {
                // Stamp-P4 high-power dual core bar
                g.fillRect(cx - inner / 3, cy - 1, inner * 2 / 3, 3, accent);
                g.fillRect(cx - inner / 3, cy + 4, inner * 2 / 3, 3, Colors::kOrange);
            } else if (card.art_idx == 7) {
                // LoRa antenna wave
                g.drawLine(cx + inner / 2, cy, cx + half - 2, cy - half + 4, Colors::kGreen, 2);
                g.fillCircle(cx + half - 2, cy - half + 4, 2, Colors::kGreen);
            }
            break;
        }

        // ---- ATOM series (3 Matrix, 4 AtomS3, 5 AtomS3R-CAM, 6 Atom Voice) ----
        case 3: case 4: case 5: case 6: {
            int s = size * 4 / 5;
            int x0 = cx - s / 2, y0 = cy - s / 2;
            g.fillRoundRect(x0 + 2, y0 + 2, s, s, 5, Colors::kShadow);
            g.fillRoundRect(x0, y0, s, s, 5, body);
            g.drawRoundRect(x0, y0, s, s, 5, dark, 2);
            int pad = 5;
            if (card.art_idx == 3) {
                // 4x4 LED dot matrix!
                g.fillRect(x0 + pad, y0 + pad, s - pad * 2, s - pad * 2, dark);
                int step = std::max(4, (s - pad * 2 - 4) / 4);
                for (int r = 0; r < 4; ++r) {
                    for (int c = 0; c < 4; ++c) {
                        uint16_t dc = ((r + c) % 2 == 0) ? Colors::kOrange : accent;
                        g.fillRect(x0 + pad + 3 + c * step, y0 + pad + 3 + r * step, 2, 2, dc);
                    }
                }
            } else if (card.art_idx == 5) {
                // Camera lens module!
                g.fillCircle(cx, cy, s / 3, dark);
                g.drawCircle(cx, cy, s / 3, accent, 2);
                g.fillCircle(cx, cy, s / 6, Colors::kBlue);
                g.fillCircle(cx - 2, cy - 2, 2, Colors::kWhite);
            } else if (card.art_idx == 6) {
                // Voice acoustic bars!
                g.fillRect(x0 + pad, y0 + pad, s - pad * 2, s - pad * 2, dark);
                int bh[5] = { 6, 12, 16, 10, 5 };
                for (int i = 0; i < 5; ++i) {
                    int h = bh[i] * size / 44;
                    int bx = cx - 10 + i * 5;
                    g.fillRect(bx, cy - h / 2, 3, std::max(3, h), (i == 2) ? Colors::kOrange : accent);
                }
            } else {
                // AtomS3 sleek square screen
                g.fillRect(x0 + pad, y0 + pad, s - pad * 2, s - pad * 2, dark);
                g.fillRect(x0 + pad + 2, y0 + pad + 2, s - pad * 2 - 4, 4, accent);
                g.fillCircle(cx, cy + 3, 3, Colors::kOrange);
            }
            break;
        }

        // ---- STICK series (10 StickS3, 11 StickT2): Iconic Orange Vertical Handheld ----
        case 10: case 11: {
            int w = size * 9 / 20;
            int h = size * 9 / 10;
            int x0 = cx - w / 2, y0 = cy - h / 2;
            g.fillRoundRect(x0 + 2, y0 + 2, w, h, 4, Colors::kShadow);
            g.fillRoundRect(x0, y0, w, h, 4, Colors::kOrange);
            g.drawRoundRect(x0, y0, w, h, 4, dark, 2);
            // Glossy black screen window
            g.fillRect(x0 + 3, y0 + 4, w - 6, h / 2, dark);
            if (card.art_idx == 11) {
                // Thermal camera IR reticle
                g.fillCircle(cx, y0 + 4 + h / 4, std::max(3, w / 4), Colors::kRed);
                g.fillCircle(cx, y0 + 4 + h / 4, 2, Colors::kGold);
            } else {
                g.fillRect(x0 + 5, y0 + 7, w - 10, 3, Colors::kCyan);
                g.fillRect(x0 + 5, y0 + 12, (w - 10) * 2 / 3, 2, Colors::kWhite);
            }
            // Iconic M5 front button
            g.fillRoundRect(cx - w / 4, y0 + h - 10, w / 2, 6, 2, body);
            break;
        }

        // ---- CORE series (8 Fire, 9 CoreMatrix, 12 CoreS3-SE, 13 CoreS3-Lite, 17 CoreP4) ----
        case 8: case 9: case 12: case 13: case 17: {
            int s = size * 17 / 20;
            int x0 = cx - s / 2, y0 = cy - s / 2;
            uint16_t shell = (card.art_idx == 8) ? Colors::kRed
                           : (card.art_idx == 17) ? Colors::kPanelMid : body;
            g.fillRoundRect(x0 + 2, y0 + 2, s, s, 6, Colors::kShadow);
            g.fillRoundRect(x0, y0, s, s, 6, shell);
            g.drawRoundRect(x0, y0, s, s, 6, (card.art_idx == 17) ? accent : dark, 2);
            // Screen bezel
            int sw = s - 8, sh = s * 11 / 20;
            g.fillRoundRect(x0 + 4, y0 + 4, sw, sh, 3, dark);
            if (card.art_idx == 9) {
                // Guard shield on screen
                drawShieldIcon(g, cx, y0 + 4 + sh / 2, sh / 3, Colors::kCyan);
            } else if (card.art_idx == 17) {
                // Heavy CoreP4 bright orange HUD bar + dual rings
                g.drawRoundRect(x0 + 4, y0 + 4, sw, sh, 3, Colors::kOrange, 1);
                g.fillRect(x0 + 7, y0 + 8, sw - 6, 4, Colors::kOrange);
                g.fillRect(x0 + 7, y0 + 14, sw - 12, 3, Colors::kCyan);
            } else {
                g.fillRect(x0 + 7, y0 + 8, sw - 8, 3, accent);
                g.fillRect(x0 + 7, y0 + 13, (sw - 8) / 2, 3, Colors::kOrange);
            }
            // Classic 3 M5Core touch dots below screen
            int by = y0 + s - 7;
            g.fillCircle(cx - s / 4, by, 2, (card.art_idx == 17) ? Colors::kOrange : dark);
            g.fillCircle(cx,         by, 2, (card.art_idx == 17) ? Colors::kOrange : dark);
            g.fillCircle(cx + s / 4, by, 2, (card.art_idx == 17) ? Colors::kOrange : dark);
            break;
        }

        // ---- DIAL (14): M5Dial Circular Rotary Encoder ----
        case 14: {
            int r = half - 2;
            g.fillCircle(cx + 2, cy + 2, r, Colors::kShadow);
            g.fillCircle(cx, cy, r, Colors::kOrange);
            g.drawCircle(cx, cy, r, dark, 2);
            g.fillCircle(cx, cy, r * 3 / 4, dark);
            g.drawCircle(cx, cy, r * 3 / 4, body, 2);
            // Dial pointer needle
            g.drawLine(cx, cy, cx + r / 2, cy - r / 3, Colors::kCyan, 2);
            g.fillCircle(cx, cy, 3, Colors::kWhite);
            break;
        }

        // ---- CARDPUTER (15): Mini Cyberdeck Keyboard ----
        case 15: {
            int w = size * 19 / 20;
            int h = size * 13 / 20;
            int x0 = cx - w / 2, y0 = cy - h / 2;
            g.fillRoundRect(x0 + 2, y0 + 2, w, h, 4, Colors::kShadow);
            g.fillRoundRect(x0, y0, w, h, 4, body);
            g.drawRoundRect(x0, y0, w, h, 4, dark, 2);
            // Top mini screen
            g.fillRect(x0 + 4, y0 + 3, w * 5 / 8, h * 2 / 5, dark);
            g.fillRect(x0 + 6, y0 + 6, w * 3 / 8, 2, Colors::kCyan);
            // Orange right-side accent strip
            g.fillRect(x0 + w - 7, y0 + 3, 4, h * 2 / 5, Colors::kOrange);
            // Micro QWERTY keycap matrix
            int ky = y0 + h / 2 + 1;
            for (int r = 0; r < 2; ++r) {
                for (int c = 0; c < 6; ++c) {
                    g.fillRect(x0 + 4 + c * ((w - 8) / 6), ky + r * 5, 4, 3, dark);
                }
            }
            break;
        }

        // ---- STAMPLC (16): Rugged Industrial Armored Controller ----
        case 16: {
            int w = size * 9 / 10, h = size * 4 / 5;
            int x0 = cx - w / 2, y0 = cy - h / 2;
            g.fillChamferRect(x0 + 2, y0 + 2, w, h, 5, Colors::kShadow);
            g.fillChamferRect(x0, y0, w, h, 5, Colors::kPanelMid);
            g.drawChamferRect(x0, y0, w, h, 5, Colors::kCyan, 2);
            g.fillRect(x0 + 4, y0 + 5, w - 8, 6, Colors::kOrange);
            drawShieldIcon(g, cx, cy + 4, size / 4, Colors::kPlateLight);
            break;
        }

        // ---- SKILLS (18..27): Pure-Vector Digital Technical Glyphs ----
        case 18: { // 脉冲干扰: crisp oscilloscope pulse spike
            int r = half - 3;
            g.drawRoundRect(cx - r, cy - r, r * 2, r * 2, 5, accent, 2);
            g.drawLine(cx - r + 4, cy, cx - r / 3, cy, Colors::kCyan, 2);
            g.drawLine(cx - r / 3, cy, cx - 2, cy - r * 2 / 3, Colors::kOrange, 3);
            g.drawLine(cx - 2, cy - r * 2 / 3, cx + 4, cy + r * 2 / 3, Colors::kOrange, 3);
            g.drawLine(cx + 4, cy + r * 2 / 3, cx + r / 2, cy, Colors::kCyan, 2);
            g.drawLine(cx + r / 2, cy, cx + r - 4, cy, Colors::kCyan, 2);
            break;
        }
        case 19: { // 电磁风暴: concentric shock rings + bolt
            g.drawCircle(cx, cy, half - 2, Colors::kOrange, 2);
            g.drawCircle(cx, cy, half * 3 / 5, Colors::kGold, 2);
            drawBoltIcon(g, cx, cy, half / 2, Colors::kWhite);
            break;
        }
        case 20: { // 紧急停机: red industrial E-STOP octagon + snowflake
            g.fillChamferRect(cx - half + 3, cy - half + 3, size - 6, size - 6, 7, Colors::kRed);
            g.drawChamferRect(cx - half + 3, cy - half + 3, size - 6, size - 6, 7, Colors::kWhite, 2);
            drawSnowflakeIcon(g, cx, cy, half / 2, Colors::kWhite);
            break;
        }
        case 21: { // 重启指令: clean vector reset loop
            g.fillCircle(cx, cy, half - 3, Colors::kPanelDark);
            drawResetIcon(g, cx, cy, half * 3 / 5, Colors::kCyan);
            break;
        }
        case 22: { // 安全关机: crisp IEC power icon
            g.drawCircle(cx, cy + 1, half * 2 / 3, Colors::kRed, 3);
            g.fillRect(cx - 4, cy - half + 1, 8, half / 2, Colors::kPanelDark);
            g.fillRect(cx - 2, cy - half + 2, 4, half * 3 / 4, Colors::kRed);
            break;
        }
        case 23: { // 灾后恢复: industrial medical/repair cross
            int w = size / 4, l = size * 3 / 4;
            g.fillRoundRect(cx - w / 2, cy - l / 2, w, l, 2, Colors::kGreen);
            g.fillRoundRect(cx - l / 2, cy - w / 2, l, w, 2, Colors::kGreen);
            break;
        }
        case 24: { // 极限超频: turbo bolt + up chevrons
            drawBoltIcon(g, cx - 3, cy, half * 3 / 4, Colors::kOrange);
            g.drawLine(cx + 5, cy - 2, cx + 10, cy - 8, Colors::kGold, 2);
            g.drawLine(cx + 10, cy - 8, cx + 15, cy - 2, Colors::kGold, 2);
            break;
        }
        case 25: { // 并行编译: twin overlapping card/thread frames
            int w = size / 2, h = size * 3 / 5;
            g.fillRoundRect(cx - w + 3, cy - h / 2 - 2, w, h, 3, Colors::kPanelMid);
            g.drawRoundRect(cx - w + 3, cy - h / 2 - 2, w, h, 3, Colors::kCyan, 2);
            g.fillRoundRect(cx - 2, cy - h / 2 + 4, w, h, 3, Colors::kPlateLight);
            g.drawRoundRect(cx - 2, cy - h / 2 + 4, w, h, 3, accent, 2);
            break;
        }
        case 26: { // 说人话: speech bubble + bold waveform
            int w = size * 4 / 5, h = size * 3 / 5;
            g.fillRoundRect(cx - w / 2, cy - h / 2 - 2, w, h, 5, Colors::kPlateLight);
            g.fillTriangle(cx - 6, cy + h / 2 - 3, cx + 2, cy + h / 2 - 3, cx - 8, cy + half - 2, Colors::kPlateLight);
            g.fillRect(cx - 8, cy - 4, 16, 3, Colors::kOrange);
            g.fillRect(cx - 8, cy + 1, 10, 3, dark);
            break;
        }
        case 27: { // 夺舍: dual opposing takeover arrows
            g.drawCircle(cx, cy, half - 3, Colors::kPurple, 2);
            g.drawLine(cx - half / 2, cy - 4, cx + half / 2, cy - 4, Colors::kOrange, 3);
            g.fillTriangle(cx + half / 2 + 2, cy - 4, cx + 2, cy - 10, cx + 2, cy + 2, Colors::kOrange);
            g.drawLine(cx + half / 2, cy + 6, cx - half / 2, cy + 6, Colors::kCyan, 3);
            g.fillTriangle(cx - half / 2 - 2, cy + 6, cx - 2, cy, cx - 2, cy + 12, Colors::kCyan);
            break;
        }

        // ---- ATTACHMENTS (28..31): Hardware Modules ----
        case 28: { // 编码节: rotary encoder knob
            g.fillCircle(cx, cy, half * 3 / 4, Colors::kPlateSub);
            g.drawCircle(cx, cy, half * 3 / 4, dark, 2);
            g.fillCircle(cx, cy, half / 3, Colors::kOrange);
            g.drawLine(cx, cy, cx, cy - half * 3 / 4 + 2, dark, 2);
            break;
        }
        case 29: { // 小摇杆: thumbstick dome
            g.fillRoundRect(cx - half + 4, cy - half + 4, size - 8, size - 8, 5, Colors::kPanelMid);
            g.drawRoundRect(cx - half + 4, cy - half + 4, size - 8, size - 8, 5, Colors::kCyan, 2);
            g.fillCircle(cx, cy, half / 2, dark);
            g.fillCircle(cx - 2, cy - 2, half / 4, Colors::kOrange);
            break;
        }
        case 30: { // 八舵帽: 8-channel servo pin header block
            int w = size * 4 / 5, h = size * 3 / 5;
            g.fillRoundRect(cx - w / 2, cy - h / 2, w, h, 3, Colors::kPanelDark);
            g.drawRoundRect(cx - w / 2, cy - h / 2, w, h, 3, Colors::kGold, 2);
            for (int i = 0; i < 4; ++i) {
                int px = cx - w / 2 + 5 + i * ((w - 10) / 3);
                g.fillRect(px, cy - 4, 3, 3, Colors::kGold);
                g.fillRect(px, cy + 2, 3, 3, Colors::kOrange);
            }
            break;
        }
        default: { // 31 备用电池 / 积木开工: segmented LiPo battery cell
            int w = size * 4 / 5, h = size * 11 / 20;
            int x0 = cx - w / 2, y0 = cy - h / 2;
            g.drawRoundRect(x0, y0, w - 3, h, 4, Colors::kPlateLight, 2);
            g.fillRect(x0 + w - 3, cy - h / 4, 4, h / 2, Colors::kPlateLight);
            for (int i = 0; i < 3; ++i) {
                g.fillRect(x0 + 4 + i * ((w - 12) / 3), y0 + 4, (w - 16) / 3, h - 8, Colors::kGreen);
            }
            break;
        }
    }
}

// ============================================================================
// Stylized Pokémon Digital-Hardware Battle Stage (100% Pure Vector!)
// ============================================================================
void drawPokemonDigitalArena(GfxCanvas& g,
                             int stage_y, int stage_h,
                             int enemy_pad_cx, int enemy_pad_cy, int enemy_pad_rx, int enemy_pad_ry,
                             int player_pad_cx, int player_pad_cy, int player_pad_rx, int player_pad_ry,
                             bool drop_zone_hot, uint32_t now_ms) {
    const int w = g.width();
    const int horizon = stage_y + stage_h * 53 / 100;

    // 1. Split technical backdrop (upper slate-blue sky deck + lower matte workbench deck)
    g.fillRect(0, stage_y, w, horizon - stage_y, rgb565(22, 28, 38));
    g.fillRect(0, horizon, w, stage_y + stage_h - horizon, rgb565(18, 22, 30));

    // Precision hardware drafting dot grid
    g.drawDotGrid(0, stage_y, w, stage_h, 16, rgb565(36, 44, 58));

    // Crisp industrial horizon divider + circuit bus traces linking the two Pokémon pads
    g.fillRect(0, horizon, w, 2, rgb565(46, 56, 74));
    uint16_t trace_col = drop_zone_hot ? Colors::kCyan : rgb565(44, 58, 76);
    g.drawLine(player_pad_cx + player_pad_rx / 2, player_pad_cy - 6,
               enemy_pad_cx - enemy_pad_rx / 2, enemy_pad_cy + 6, trace_col, 2);
    g.fillCircle(player_pad_cx + player_pad_rx / 2, player_pad_cy - 6, 3, trace_col);
    g.fillCircle(enemy_pad_cx - enemy_pad_rx / 2, enemy_pad_cy + 6, 3, trace_col);

    // Subtle industrial corner calibration crosshairs (+)
    auto drawCross = [&](int x, int y, uint16_t col) {
        g.fillRect(x - 4, y, 9, 1, col);
        g.fillRect(x, y - 4, 1, 9, col);
    };
    drawCross(14, stage_y + 12, rgb565(56, 68, 88));
    drawCross(w - 15, stage_y + 12, rgb565(56, 68, 88));
    drawCross(14, stage_y + stage_h - 10, rgb565(56, 68, 88));
    drawCross(w - 15, stage_y + stage_h - 10, rgb565(56, 68, 88));

    // 2. Enemy Upper-Right Isometric Pokémon Digital Pad
    g.fillEllipse(enemy_pad_cx + 2, enemy_pad_cy + 4, enemy_pad_rx, enemy_pad_ry, Colors::kShadow);
    g.fillEllipse(enemy_pad_cx, enemy_pad_cy, enemy_pad_rx, enemy_pad_ry, rgb565(36, 42, 56));
    g.fillEllipse(enemy_pad_cx, enemy_pad_cy, enemy_pad_rx - 8, std::max(6, enemy_pad_ry - 5), rgb565(46, 36, 48));
    g.drawEllipse(enemy_pad_cx, enemy_pad_cy, enemy_pad_rx, enemy_pad_ry, rgb565(120, 74, 90), 2);
    g.drawEllipse(enemy_pad_cx, enemy_pad_cy, enemy_pad_rx - 9, std::max(5, enemy_pad_ry - 5), Colors::kOrange, 1);

    // 3. Player Lower-Left Isometric Pokémon Digital Pad (highlights calmly when dragging a card!)
    uint16_t pad_outer = drop_zone_hot ? Colors::kCyan : rgb565(64, 108, 118);
    uint16_t pad_inner = drop_zone_hot ? rgb565(26, 66, 68) : rgb565(26, 44, 52);
    g.fillEllipse(player_pad_cx + 2, player_pad_cy + 4, player_pad_rx, player_pad_ry, Colors::kShadow);
    g.fillEllipse(player_pad_cx, player_pad_cy, player_pad_rx, player_pad_ry, rgb565(32, 42, 54));
    g.fillEllipse(player_pad_cx, player_pad_cy, player_pad_rx - 8, std::max(7, player_pad_ry - 5), pad_inner);
    g.drawEllipse(player_pad_cx, player_pad_cy, player_pad_rx, player_pad_ry, pad_outer, drop_zone_hot ? 3 : 2);
    g.drawEllipse(player_pad_cx, player_pad_cy, player_pad_rx - 10, std::max(5, player_pad_ry - 6), Colors::kCyanDim, 1);

    // Subtle animated drop prompt pulse ONLY while actively dragging a card!
    if (drop_zone_hot) {
        int pulse = static_cast<int>(2.5f * sinf(now_ms * 0.008f));
        g.drawEllipse(player_pad_cx, player_pad_cy, player_pad_rx + 5 + pulse, player_pad_ry + 3 + pulse / 2, Colors::kCyan, 1);
    }
}

} // namespace VectorArt
