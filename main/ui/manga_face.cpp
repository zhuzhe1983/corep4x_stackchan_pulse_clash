#include "manga_face.hpp"

#include <algorithm>
#include <cmath>
#include "assets_gen.hpp"
#include "ui_sprites_gen.hpp"

void MangaFaceRenderer::draw(GfxCanvas& g, const Rect& box, MangaExpr expr,
                             uint32_t now_ms, float gaze_x, float gaze_y, bool targetable_face) {
    // Gentle charming tabletop hover bob
    int bob = static_cast<int>(1.6f * sinf(now_ms * 0.0030f));
    int x = box.x;
    int y = box.y + bob;
    int w = box.w;
    int h = box.h;

    // Concept C luminous OLED expression colors
    uint16_t trim    = Colors::kCozyMint;
    uint16_t eye_col = rgb565(132, 240, 255); // Soft electric sky-cyan glow on dark OLED!
    switch (expr) {
        case MangaExpr::SMUG_TAUNT:
        case MangaExpr::DOMINATING:   trim = Colors::kCozyGold;   eye_col = Colors::kCozyGold;   break;
        case MangaExpr::SLAM_FURY:    trim = Colors::kCozyOrange; eye_col = Colors::kCozyOrange; break;
        case MangaExpr::TENSE_FOCUS:  trim = Colors::kCozyOrange; eye_col = Colors::kWhite;      break;
        case MangaExpr::PANIC_SWEAT:  trim = Colors::kCozyCoral;  eye_col = Colors::kIce;        break;
        case MangaExpr::SHOCKED_HIT:  trim = Colors::kRed;        eye_col = Colors::kCozyCoral;  break;
        case MangaExpr::VICTORY_STAR: trim = Colors::kCozyGold;   eye_col = Colors::kCozyGold;   break;
        case MangaExpr::DEFEAT_KO:    trim = Colors::kGray;       eye_col = Colors::kGray;       break;
        case MangaExpr::HAPPY_PET:    trim = Colors::kPink;       eye_col = Colors::kPink;       break;
        default:                      trim = Colors::kCozyMint;   eye_col = rgb565(136, 238, 252); break;
    }

    // Targetable warm coral ring when player can strike StackChan directly
    if (targetable_face) {
        g.drawRoundRect(x - 4, y - 4, w + 8, h + 8, 16, Colors::kCozyOrange, 3);
    }

    int vx = 0, vy = 0, vw = 0, vh = 0;

    if (w >= 88 && g_stackchan_sprite.rgb) {
        // Soft physical contact shadow under toy StackChan's feet on the coaster!
        g.fillEllipse(x + w / 2, y + h - 4 - bob / 2, w * 36 / 100, 7, rgb565(32, 22, 20));
        // Blit adorable 3D matte-white toy StackChan body sprite!
        g.blitAlphaSpriteScaled(x, y, w, h, g_stackchan_sprite);

        // Map exact measured blank jet-black OLED visor rectangle into target box!
        vx = x + (kStackChanVisorX * w) / g_stackchan_sprite.w;
        vy = y + (kStackChanVisorY * h) / g_stackchan_sprite.h;
        vw = (kStackChanVisorW * w) / g_stackchan_sprite.w;
        vh = (kStackChanVisorH * h) / g_stackchan_sprite.h;
    } else {
        // Compact CoreS3 fallback mini chassis
        g.drawSoftShadowPanel(x, y, w, h, 9, Colors::kCozyIvory, Colors::kCozyInk, 2, 3);
        g.fillRect(x + w - 4, y + h / 3, 4, h / 3, Colors::kCozyOrange);
        int pad = std::max(5, w / 11);
        vx = x + pad;
        vy = y + pad;
        vw = w - pad * 2;
        vh = h - pad * 2;
        g.fillRoundRect(vx, vy, vw, vh, 6, Colors::kCozyInk);
    }

    int cx = vx + vw / 2;
    int eye_y = vy + vh * 44 / 100;
    int eye_sep = vw * 25 / 100;
    int lx = cx - eye_sep;
    int rx = cx + eye_sep;
    // Match the 3/4 isometric screen tilt on the new Concept C StackChan sprite!
    int tilt = (w >= 88) ? 3 : 0;
    int ly = eye_y - tilt;
    int ry = eye_y + tilt;
    int er = std::max(4, std::min(vw, vh) / 9);

    int gx = static_cast<int>(std::clamp(gaze_x, -1.0f, 1.0f) * 3.0f);
    int gy = static_cast<int>(std::clamp(gaze_y, -1.0f, 1.0f) * 2.0f);

    // Calm natural blink every ~4.2s
    bool blink = (expr == MangaExpr::IDLE_COOL || expr == MangaExpr::SMUG_TAUNT) &&
                 ((now_ms % 4200) > 4070);

    // ---- Glowing OLED Eyes & Brows (tilted seamlessly onto 3/4 angled visor!) ----
    if (blink) {
        g.drawLine(lx - er, ly, lx + er, ly + 1, eye_col, 3);
        g.drawLine(rx - er, ry, rx + er, ry + 1, eye_col, 3);
    } else if (expr == MangaExpr::SHOCKED_HIT || expr == MangaExpr::DEFEAT_KO) {
        int s = er;
        g.drawLine(lx - s, ly - s, lx + s, ly + s, eye_col, 3);
        g.drawLine(lx + s, ly - s, lx - s, ly + s, eye_col, 3);
        g.drawLine(rx - s, ry - s, rx + s, ry + s, eye_col, 3);
        g.drawLine(rx + s, ry - s, rx - s, ry + s, eye_col, 3);
    } else if (expr == MangaExpr::VICTORY_STAR) {
        g.drawStar(lx, ly, er + 3, std::max(2, er / 3), Colors::kCozyGold);
        g.drawStar(rx, ry, er + 3, std::max(2, er / 3), Colors::kCozyGold);
    } else if (expr == MangaExpr::HAPPY_PET) {
        g.drawLine(lx - er, ly + 2, lx, ly - er / 2, eye_col, 3);
        g.drawLine(lx, ly - er / 2, lx + er, ly + 2, eye_col, 3);
        g.drawLine(rx - er, ry + 2, rx, ry - er / 2, eye_col, 3);
        g.drawLine(rx, ry - er / 2, rx + er, ry + 2, eye_col, 3);
    } else if (expr == MangaExpr::SMUG_TAUNT || expr == MangaExpr::DOMINATING) {
        // Confident glowing half-lidded eyes + cheeky angled brows
        g.fillCircle(lx + gx, ly + gy, er, eye_col);
        g.fillCircle(rx + gx, ry + gy, er, eye_col);
        g.fillRect(lx - er - 2, ly - er - 2, er * 2 + 4, er, rgb565(20, 26, 34));
        g.fillRect(rx - er - 2, ry - er - 2, er * 2 + 4, er, rgb565(20, 26, 34));
        g.drawLine(lx - er - 1, ly - 3, lx + er + 1, ly, trim, 2);
        g.drawLine(rx - er - 1, ry - 1, rx + er + 1, ry - 3, trim, 2);
    } else if (expr == MangaExpr::SLAM_FURY || expr == MangaExpr::TENSE_FOCUS) {
        g.fillCircle(lx + gx, ly + gy, er, eye_col);
        g.fillCircle(rx + gx, ry + gy, er, eye_col);
        g.drawLine(lx - er - 1, ly - er - 2, lx + er + 1, ly - er + 2, trim, 3);
        g.drawLine(rx + er + 1, ry - er - 2, rx - er - 1, ry - er + 2, trim, 3);
    } else if (expr == MangaExpr::PANIC_SWEAT) {
        g.drawCircle(lx, ly, er + 1, Colors::kWhite, 2);
        g.drawCircle(rx, ry, er + 1, Colors::kWhite, 2);
        g.fillCircle(lx, ly, std::max(2, er / 3), Colors::kIce);
        g.fillCircle(rx, ry, std::max(2, er / 3), Colors::kIce);
        int sx = vx + vw - 7;
        int sy = vy + 14;
        g.fillTriangle(sx, sy - 5, sx - 3, sy + 2, sx + 3, sy + 2, Colors::kIce);
        g.fillCircle(sx, sy + 2, 3, Colors::kIce);
    } else {
        // Concept C adorable glowing friendly curved eyes (^ ^ / round hybrid)!
        g.fillCircle(lx + gx, ly + gy, er, eye_col);
        g.fillCircle(rx + gx, ry + gy, er, eye_col);
        g.fillCircle(lx + gx - 1, ly + gy - 1, std::max(1, er / 3), Colors::kWhite);
        g.fillCircle(rx + gx - 1, ry + gy - 1, std::max(1, er / 3), Colors::kWhite);
    }

    // ---- Glowing OLED Mouth (aligned to 3/4 visor perspective) ----
    int my = vy + vh * 69 / 100;
    int mw = vw * 25 / 100;
    int mt = (w >= 88) ? 2 : 0;
    switch (expr) {
        case MangaExpr::SMUG_TAUNT:
        case MangaExpr::DOMINATING:
            g.drawLine(cx - mw / 2, my + 1 - mt / 2, cx + mw / 2, my - 3 + mt, trim, 3);
            break;
        case MangaExpr::SLAM_FURY:
        case MangaExpr::SHOCKED_HIT:
            g.fillRoundRect(cx - mw / 2, my - 4, mw, 8, 3, Colors::kCozyCoral);
            g.drawRoundRect(cx - mw / 2, my - 4, mw, 8, 3, Colors::kWhite, 1);
            break;
        case MangaExpr::PANIC_SWEAT:
            g.drawLine(cx - mw / 2, my + 2 - mt / 2, cx - mw / 6, my - 2, eye_col, 2);
            g.drawLine(cx - mw / 6, my - 2, cx + mw / 6, my + 2, eye_col, 2);
            g.drawLine(cx + mw / 6, my + 2, cx + mw / 2, my - 2 + mt, eye_col, 2);
            break;
        case MangaExpr::VICTORY_STAR:
        case MangaExpr::HAPPY_PET:
        case MangaExpr::IDLE_COOL:
            // Adorable friendly curved smile matching Concept C!
            g.drawLine(cx - mw / 2, my - 1 - mt / 2, cx, my + 3, eye_col, 3);
            g.drawLine(cx, my + 3, cx + mw / 2, my - 1 + mt, eye_col, 3);
            break;
        case MangaExpr::DEFEAT_KO:
            g.drawLine(cx - mw / 2, my + 2 - mt / 2, cx, my - 2, Colors::kGray, 2);
            g.drawLine(cx, my - 2, cx + mw / 2, my + 2 + mt, Colors::kGray, 2);
            break;
        default:
            g.drawLine(cx - mw / 2, my - mt / 2, cx + mw / 2, my + mt / 2, eye_col, 3);
            break;
    }
}

void MangaFaceRenderer::drawSpeechBubble(GfxCanvas& g, const Rect& box, const char* text,
                                         MangaExpr expr, bool compact) {
    if (!text || !text[0]) return;
    uint16_t accent = Colors::kCozyMint;
    if (expr == MangaExpr::SMUG_TAUNT || expr == MangaExpr::DOMINATING) accent = Colors::kCozyOrange;
    else if (expr == MangaExpr::PANIC_SWEAT || expr == MangaExpr::SHOCKED_HIT) accent = Colors::kCozyCoral;
    else if (expr == MangaExpr::SLAM_FURY || expr == MangaExpr::TENSE_FOCUS) accent = Colors::kCozyOrange;

    // Concept C crisp warm-ivory rounded comic speech bubble with soft shadow & pointer tail!
    g.drawSoftShadowPanel(box.x, box.y, box.w, box.h, compact ? 8 : 12, Colors::kCozyIvory, accent, 2, 3);
    // Cute little pointer triangle on top-right pointing up toward StackChan
    if (!compact) {
        int tx = box.x + box.w - 46;
        g.fillTriangle(tx, box.y + 1, tx + 14, box.y + 1, tx + 10, box.y - 8, Colors::kCozyIvory);
        g.drawLine(tx, box.y, tx + 10, box.y - 8, accent, 2);
        g.drawLine(tx + 14, box.y, tx + 10, box.y - 8, accent, 2);
    }

    const BitmapFont& f = compact ? g_font16 : g_font20;
    int tw = g.measureText(f, text);
    if (tw <= box.w - 22) {
        g.drawTextCenteredXY(f, box.cx(), box.cy(), text, Colors::kCozyInk, false);
    } else {
        g.drawTextVCenteredClipped(f, box.x + 12, box.cy(), box.w - 22, text, Colors::kCozyInk, false);
    }
}
