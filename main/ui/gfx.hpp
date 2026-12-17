#pragma once

#include <cstdint>
#include "assets_gen.hpp"
#include "ui_sprites_gen.hpp"

// Pack 24-bit RGB into RGB565
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Refined Digital-Product / Industrial Tech Pokémon Palette (pure vector, calm & high-contrast!)
namespace Colors {
    // Base surfaces (matte slate-graphite chassis + warm LCD ivory nameplates)
    constexpr uint16_t kBgDark      = rgb565(20, 24, 32);    // Matte graphite arena backdrop
    constexpr uint16_t kBgMid       = rgb565(28, 34, 46);    // Subtle stage deck
    constexpr uint16_t kBgGrid      = rgb565(40, 48, 64);    // Precision drafting dot grid
    constexpr uint16_t kPanelDark   = rgb565(30, 36, 48);    // Dark hardware bezel
    constexpr uint16_t kPanelMid    = rgb565(44, 52, 68);    // Elevated module surface
    constexpr uint16_t kPlateLight  = rgb565(236, 240, 245); // Crisp Pokémon/TE ivory nameplate
    constexpr uint16_t kPlateSub    = rgb565(214, 222, 232); // Secondary light hardware bezel
    constexpr uint16_t kInkDark     = rgb565(22, 26, 34);    // Primary dark ink on light plates
    constexpr uint16_t kShadow      = rgb565(10, 13, 18);    // Crisp hard offset drop shadow

    // Platform pads (isometric Pokémon battle zones)
    constexpr uint16_t kEnemyBg     = rgb565(48, 30, 38);
    constexpr uint16_t kPlayerBg    = rgb565(22, 46, 48);
    constexpr uint16_t kPadRing     = rgb565(72, 86, 108);

    // Industrial hardware accent palette (M5Stack Orange, Mint, Cobalt, Coral, Amber)
    constexpr uint16_t kWhite       = rgb565(248, 250, 252);
    constexpr uint16_t kBlack       = rgb565(8, 10, 14);
    constexpr uint16_t kCyan        = rgb565(0, 206, 178);   // Cyber mint (calm, vivid, non-glare)
    constexpr uint16_t kCyanDim     = rgb565(18, 92, 88);
    constexpr uint16_t kBlue        = rgb565(64, 142, 248);  // Digital cobalt
    constexpr uint16_t kGold        = rgb565(242, 184, 44);  // Instrument amber-gold
    constexpr uint16_t kOrange      = rgb565(245, 114, 24);  // Signature M5Stack Orange
    constexpr uint16_t kRed         = rgb565(232, 68, 84);   // Signal coral-red
    constexpr uint16_t kRedDark     = rgb565(120, 28, 38);
    constexpr uint16_t kGreen       = rgb565(46, 204, 118);  // Healthy HP green
    constexpr uint16_t kPurple      = rgb565(154, 108, 240); // Skill violet
    constexpr uint16_t kIce         = rgb565(116, 208, 248); // Freeze sky-blue
    constexpr uint16_t kPink        = rgb565(236, 112, 154);
    constexpr uint16_t kGray        = rgb565(138, 150, 168);
    constexpr uint16_t kGrayDark    = rgb565(66, 76, 94);
    constexpr uint16_t kCream       = rgb565(242, 240, 232);

    // Cozy Nintendo Switch Tabletop / Maker Cutting-Mat Palette (Concept C!)
    constexpr uint16_t kCozyMat     = rgb565(26, 54, 60);    // Deep matte teal cutting mat
    constexpr uint16_t kCozyMatGrid = rgb565(44, 82, 88);    // Subtle cutting-mat grid line
    constexpr uint16_t kCozyIvory   = rgb565(250, 246, 238); // Warm creamy Switch UI card
    constexpr uint16_t kCozyIvoryHi = rgb565(255, 253, 248); // Top bevel highlight
    constexpr uint16_t kCozyMint    = rgb565(46, 214, 164);  // Fresh mint pill & HP bar
    constexpr uint16_t kCozyCoral   = rgb565(242, 118, 96);  // Warm coral coaster / HP chip
    constexpr uint16_t kCozyOrange  = rgb565(255, 126, 30);  // Tactile tangerine silicone button
    constexpr uint16_t kCozyOrangeDk= rgb565(204, 86, 16);   // Tangerine button bottom lip
    constexpr uint16_t kCozyGold    = rgb565(248, 198, 56);  // Gold cost coin & ATK badge
    constexpr uint16_t kCozyGoldDk  = rgb565(194, 138, 22);  // Gold coin border
    constexpr uint16_t kCozyTray    = rgb565(22, 34, 42);    // Dark slate recessed hand tray
    constexpr uint16_t kCozyInk     = rgb565(30, 38, 46);    // Crisp warm charcoal ink

    // CardputerZero-inspired molded plastic shell versions (Concept C luscious tones!)
    constexpr uint16_t kShellGreen  = rgb565(64, 210, 146);  // 绿壳 · 薄荷绿
    constexpr uint16_t kShellBlue   = rgb565(72, 166, 246);  // 蓝壳 · 天空蓝
    constexpr uint16_t kShellPurple = rgb565(178, 126, 248); // 紫壳 · 薰衣草紫
    constexpr uint16_t kShellRed    = rgb565(246, 98, 102);  // 红壳 · 珊瑚红

    // Distinct soft-cream interior tints by card kind (high contrast for dark ink & 3D toy icons!)
    constexpr uint16_t kCardBgMain   = rgb565(250, 246, 238); // 主控：温润米白底
    constexpr uint16_t kCardBgAttach = rgb565(228, 247, 240); // 配件：浅薄荷奶绿底
    constexpr uint16_t kCardBgSpell  = rgb565(242, 234, 252); // 技能：浅薰衣草奶紫底
}

class GfxCanvas {
public:
    GfxCanvas(uint16_t* buf, int w, int h)
        : buf_(buf), w_(w), h_(h), clip_x0_(0), clip_y0_(0), clip_x1_(w), clip_y1_(h) {}

    int width() const { return w_; }
    int height() const { return h_; }
    uint16_t* data() { return buf_; }

    void setOriginOffset(int ox, int oy) { ox_ = ox; oy_ = oy; }
    void setClipRect(int x, int y, int w, int h);
    void resetClipRect();
    void clear(uint16_t color);

    static uint16_t blend(uint16_t bg, uint16_t fg, uint8_t alpha); // 0..255

    void putPixel(int x, int y, uint16_t color);
    void blendPixel(int x, int y, uint16_t color, uint8_t alpha);

    void fillRect(int x, int y, int w, int h, uint16_t color);
    void fillRectAlpha(int x, int y, int w, int h, uint16_t color, uint8_t alpha);
    void drawRect(int x, int y, int w, int h, uint16_t color, int thick = 1);
    void fillRoundRect(int x, int y, int w, int h, int r, uint16_t color);
    void fillRoundRectAlpha(int x, int y, int w, int h, int r, uint16_t color, uint8_t alpha);
    void drawRoundRect(int x, int y, int w, int h, int r, uint16_t color, int thick = 1);

    // Baked HD RGB565 backdrop & 4-bit alpha sprite blitters (30 FPS zero-allocation!)
    void blitRgb565(const Rgb565Image& img);
    void blitAlphaSprite(int x, int y, const AlphaSprite& sp);
    void blitAlphaSpriteScaled(int x, int y, int dst_w, int dst_h, const AlphaSprite& sp);

    // Pure-vector & Switch-grade cozy tactile primitives
    void fillChamferRect(int x, int y, int w, int h, int cut, uint16_t color);
    void drawChamferRect(int x, int y, int w, int h, int cut, uint16_t color, int thick = 2);
    void drawHardShadowPanel(int x, int y, int w, int h, int r,
                             uint16_t fill, uint16_t border, uint16_t shadow,
                             int thick = 2, int shadow_off = 3);
    void drawSoftShadowPanel(int x, int y, int w, int h, int r,
                             uint16_t fill, uint16_t border, int thick = 0, int shadow_y = 4);
    void drawDotGrid(int x, int y, int w, int h, int step, uint16_t color);
    void drawSegmentedBar(int x, int y, int w, int h, int val, int max_val,
                          uint16_t fill_col, uint16_t bg_col, uint16_t border_col, int segs = 12);

    void fillCircle(int cx, int cy, int r, uint16_t color);
    void drawCircle(int cx, int cy, int r, uint16_t color, int thick = 1);
    void fillEllipse(int cx, int cy, int rx, int ry, uint16_t color);
    void drawEllipse(int cx, int cy, int rx, int ry, uint16_t color, int thick = 2);
    void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color);

    void drawLine(int x0, int y0, int x1, int y1, uint16_t color, int thick = 1);
    void drawStar(int cx, int cy, int r_outer, int r_inner, uint16_t color);

    // Crisp UTF-8 CJK + ASCII font rendering (16 / 18 / 20 / 26 / 34 px)
    int measureText(const BitmapFont& font, const char* utf8) const;
    bool measureTextYBounds(const BitmapFont& font, const char* utf8, int& out_min_y, int& out_max_y) const;
    int opticalTopY(const BitmapFont& font, int cy, const char* utf8) const;
    void drawText(const BitmapFont& font, int x, int y, const char* utf8,
                  uint16_t color, bool shadow = false);
    void drawTextCentered(const BitmapFont& font, int cx, int y, const char* utf8,
                          uint16_t color, bool shadow = false);
    void drawTextOutlinedCentered(const BitmapFont& font, int cx, int y, const char* utf8,
                                  uint16_t fill_col, uint16_t outline_col, int outline_px,
                                  uint16_t shadow_col, int shadow_dy);
    void drawTextCenteredXY(const BitmapFont& font, int cx, int cy, const char* utf8,
                            uint16_t color, bool shadow = false);
    void drawTextVCentered(const BitmapFont& font, int x, int cy, const char* utf8,
                           uint16_t color, bool shadow = false);
    void drawTextClipped(const BitmapFont& font, int x, int y, int max_w, const char* utf8,
                         uint16_t color, bool shadow = false);
    void drawTextVCenteredClipped(const BitmapFont& font, int x, int cy, int max_w, const char* utf8,
                                  uint16_t color, bool shadow = false);
    void drawTextWrappedCentered(const BitmapFont& font, int cx, int y, int max_w, int line_h,
                                 int max_lines, const char* utf8, uint16_t color);

private:
    const GlyphInfo* findGlyph(const BitmapFont& font, uint32_t cp) const;

    uint16_t* buf_;
    int w_;
    int h_;
    int ox_ = 0;
    int oy_ = 0;
    int clip_x0_ = 0;
    int clip_y0_ = 0;
    int clip_x1_ = 0;
    int clip_y1_ = 0;
};
