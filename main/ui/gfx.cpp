#include "gfx.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

void GfxCanvas::setClipRect(int x, int y, int w, int h) {
    clip_x0_ = std::clamp(x, 0, w_);
    clip_y0_ = std::clamp(y, 0, h_);
    clip_x1_ = std::clamp(x + w, clip_x0_, w_);
    clip_y1_ = std::clamp(y + h, clip_y0_, h_);
}

void GfxCanvas::resetClipRect() {
    clip_x0_ = 0;
    clip_y0_ = 0;
    clip_x1_ = w_;
    clip_y1_ = h_;
}

void GfxCanvas::clear(uint16_t color) {
    int n = w_ * h_;
    for (int i = 0; i < n; ++i) buf_[i] = color;
}

uint16_t GfxCanvas::blend(uint16_t bg, uint16_t fg, uint8_t alpha) {
    if (alpha == 0) return bg;
    if (alpha >= 250) return fg;
    uint32_t a = alpha + 1;
    uint32_t ia = 256 - a;
    uint32_t br = (bg >> 11) & 0x1F, bgc = (bg >> 5) & 0x3F, bb = bg & 0x1F;
    uint32_t fr = (fg >> 11) & 0x1F, fgc = (fg >> 5) & 0x3F, fb = fg & 0x1F;
    uint32_t r = (br * ia + fr * a) >> 8;
    uint32_t g = (bgc * ia + fgc * a) >> 8;
    uint32_t b = (bb * ia + fb * a) >> 8;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

void GfxCanvas::putPixel(int x, int y, uint16_t color) {
    x += ox_;
    y += oy_;
    if (x >= clip_x0_ && x < clip_x1_ && y >= clip_y0_ && y < clip_y1_) {
        buf_[y * w_ + x] = color;
    }
}

void GfxCanvas::blendPixel(int x, int y, uint16_t color, uint8_t alpha) {
    x += ox_;
    y += oy_;
    if (x >= clip_x0_ && x < clip_x1_ && y >= clip_y0_ && y < clip_y1_) {
        buf_[y * w_ + x] = blend(buf_[y * w_ + x], color, alpha);
    }
}

void GfxCanvas::fillRect(int x, int y, int w, int h, uint16_t color) {
    int x0 = std::max(clip_x0_, x + ox_);
    int y0 = std::max(clip_y0_, y + oy_);
    int x1 = std::min(clip_x1_, x + ox_ + w);
    int y1 = std::min(clip_y1_, y + oy_ + h);
    if (x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; ++yy) {
        uint16_t* row = buf_ + yy * w_ + x0;
        int len = x1 - x0;
        for (int i = 0; i < len; ++i) row[i] = color;
    }
}

void GfxCanvas::fillRectAlpha(int x, int y, int w, int h, uint16_t color, uint8_t alpha) {
    int x0 = std::max(clip_x0_, x + ox_);
    int y0 = std::max(clip_y0_, y + oy_);
    int x1 = std::min(clip_x1_, x + ox_ + w);
    int y1 = std::min(clip_y1_, y + oy_ + h);
    if (x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; ++yy) {
        uint16_t* row = buf_ + yy * w_ + x0;
        int len = x1 - x0;
        for (int i = 0; i < len; ++i) row[i] = blend(row[i], color, alpha);
    }
}

void GfxCanvas::drawRect(int x, int y, int w, int h, uint16_t color, int thick) {
    if (w <= 0 || h <= 0 || thick <= 0) return;
    fillRect(x, y, w, thick, color);
    fillRect(x, y + h - thick, w, thick, color);
    fillRect(x, y, thick, h, color);
    fillRect(x + w - thick, y, thick, h, color);
}

void GfxCanvas::fillRoundRect(int x, int y, int w, int h, int r, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    r = std::min({ r, w / 2, h / 2 });
    if (r <= 1) {
        fillRect(x, y, w, h, color);
        return;
    }
    fillRect(x + r, y, w - 2 * r, h, color);
    fillRect(x, y + r, r, h - 2 * r, color);
    fillRect(x + w - r, y + r, r, h - 2 * r, color);
    int rr = r * r;
    for (int dy = 0; dy < r; ++dy) {
        int dx = static_cast<int>(sqrtf(static_cast<float>(rr - (r - 1 - dy) * (r - 1 - dy))) + 0.5f);
        int span = r - dx;
        fillRect(x + span, y + dy, dx, 1, color);
        fillRect(x + w - r, y + dy, dx, 1, color);
        fillRect(x + span, y + h - 1 - dy, dx, 1, color);
        fillRect(x + w - r, y + h - 1 - dy, dx, 1, color);
    }
}

void GfxCanvas::fillRoundRectAlpha(int x, int y, int w, int h, int r, uint16_t color, uint8_t alpha) {
    if (w <= 0 || h <= 0 || alpha == 0) return;
    r = std::min({ r, w / 2, h / 2 });
    if (r <= 1) {
        fillRectAlpha(x, y, w, h, color, alpha);
        return;
    }
    fillRectAlpha(x + r, y, w - 2 * r, h, color, alpha);
    fillRectAlpha(x, y + r, r, h - 2 * r, color, alpha);
    fillRectAlpha(x + w - r, y + r, r, h - 2 * r, color, alpha);
    int rr = r * r;
    for (int dy = 0; dy < r; ++dy) {
        int dx = static_cast<int>(sqrtf(static_cast<float>(rr - (r - 1 - dy) * (r - 1 - dy))) + 0.5f);
        int span = r - dx;
        fillRectAlpha(x + span, y + dy, dx, 1, color, alpha);
        fillRectAlpha(x + w - r, y + dy, dx, 1, color, alpha);
        fillRectAlpha(x + span, y + h - 1 - dy, dx, 1, color, alpha);
        fillRectAlpha(x + w - r, y + h - 1 - dy, dx, 1, color, alpha);
    }
}

void GfxCanvas::blitRgb565(const Rgb565Image& img) {
    if (!img.pixels) return;
    if (ox_ == 0 && oy_ == 0 && img.w == w_ && img.h == h_) {
        std::memcpy(buf_, img.pixels, static_cast<size_t>(w_) * h_ * sizeof(uint16_t));
        return;
    }
    // Offset-aware (e.g. during micro screen shake) or size-adapted fast row blit
    for (int dy = 0; dy < h_; ++dy) {
        int sy = std::clamp(dy - oy_, 0, static_cast<int>(img.h) - 1);
        if (img.w == w_ && ox_ == 0) {
            std::memcpy(buf_ + dy * w_, img.pixels + sy * img.w, static_cast<size_t>(w_) * sizeof(uint16_t));
        } else {
            uint16_t* dst = buf_ + dy * w_;
            const uint16_t* src = img.pixels + sy * img.w;
            for (int dx = 0; dx < w_; ++dx) {
                int sx = std::clamp(dx - ox_, 0, static_cast<int>(img.w) - 1);
                dst[dx] = src[sx];
            }
        }
    }
}

void GfxCanvas::blitAlphaSprite(int x, int y, const AlphaSprite& sp) {
    if (!sp.rgb || !sp.alpha4) return;
    const int sw = sp.w;
    const int sh = sp.h;
    const int dx0 = x + ox_;
    const int dy0 = y + oy_;

    const int sx_start = std::max(0, clip_x0_ - dx0);
    const int sy_start = std::max(0, clip_y0_ - dy0);
    const int sx_end   = std::min(sw, clip_x1_ - dx0);
    const int sy_end   = std::min(sh, clip_y1_ - dy0);
    if (sx_start >= sx_end || sy_start >= sy_end) return;

    for (int sy = sy_start; sy < sy_end; ++sy) {
        uint16_t* dst_row = buf_ + (dy0 + sy) * w_ + dx0;
        const int row_off = sy * sw;
        for (int sx = sx_start; sx < sx_end; ++sx) {
            int idx = row_off + sx;
            uint8_t b = sp.alpha4[idx >> 1];
            uint8_t a4 = (idx & 1) ? (b & 0x0Fu) : (b >> 4);
            if (a4 == 0) continue;
            if (a4 == 15) {
                dst_row[sx] = sp.rgb[idx];
            } else {
                dst_row[sx] = blend(dst_row[sx], sp.rgb[idx], static_cast<uint8_t>(a4 * 17));
            }
        }
    }
}

void GfxCanvas::blitAlphaSpriteScaled(int x, int y, int dst_w, int dst_h, const AlphaSprite& sp) {
    if (!sp.rgb || !sp.alpha4 || dst_w <= 0 || dst_h <= 0) return;
    if (dst_w == sp.w && dst_h == sp.h) {
        blitAlphaSprite(x, y, sp);
        return;
    }
    const int sw = sp.w;
    const int sh = sp.h;
    const int dx0 = x + ox_;
    const int dy0 = y + oy_;

    const int cx0 = std::max(0, clip_x0_ - dx0);
    const int cy0 = std::max(0, clip_y0_ - dy0);
    const int cx1 = std::min(dst_w, clip_x1_ - dx0);
    const int cy1 = std::min(dst_h, clip_y1_ - dy0);
    if (cx0 >= cx1 || cy0 >= cy1) return;

    for (int cy = cy0; cy < cy1; ++cy) {
        int sy = (cy * sh) / dst_h;
        int row_off = sy * sw;
        uint16_t* dst_row = buf_ + (dy0 + cy) * w_ + dx0;
        for (int cx = cx0; cx < cx1; ++cx) {
            int sx = (cx * sw) / dst_w;
            int idx = row_off + sx;
            uint8_t b = sp.alpha4[idx >> 1];
            uint8_t a4 = (idx & 1) ? (b & 0x0Fu) : (b >> 4);
            if (a4 == 0) continue;
            if (a4 == 15) {
                dst_row[cx] = sp.rgb[idx];
            } else {
                dst_row[cx] = blend(dst_row[cx], sp.rgb[idx], static_cast<uint8_t>(a4 * 17));
            }
        }
    }
}

void GfxCanvas::drawSoftShadowPanel(int x, int y, int w, int h, int r,
                                    uint16_t fill, uint16_t border, int thick, int shadow_y) {
    if (shadow_y > 0) {
        // Fast Switch-style soft drop shadow (only blends the visible bottom rim + corners!)
        fillRoundRectAlpha(x + 1, y + h - r, w, r + shadow_y, r, Colors::kBlack, 84);
    }
    fillRoundRect(x, y, w, h, r, fill);
    if (thick > 0) {
        drawRoundRect(x, y, w, h, r, border, thick);
    }
}

void GfxCanvas::drawRoundRect(int x, int y, int w, int h, int r, uint16_t color, int thick) {
    if (w <= 0 || h <= 0 || thick <= 0) return;
    r = std::min({ r, w / 2, h / 2 });
    fillRect(x + r, y, w - 2 * r, thick, color);
    fillRect(x + r, y + h - thick, w - 2 * r, thick, color);
    fillRect(x, y + r, thick, h - 2 * r, color);
    fillRect(x + w - thick, y + r, thick, h - 2 * r, color);

    int r_out = r;
    int r_in = std::max(0, r - thick);
    int ro2 = r_out * r_out;
    int ri2 = r_in * r_in;
    for (int dy = 0; dy < r; ++dy) {
        int cy = r - 1 - dy;
        for (int dx = 0; dx < r; ++dx) {
            int cx = r - 1 - dx;
            int d2 = cx * cx + cy * cy;
            if (d2 <= ro2 && d2 >= ri2) {
                putPixel(x + dx, y + dy, color);
                putPixel(x + w - 1 - dx, y + dy, color);
                putPixel(x + dx, y + h - 1 - dy, color);
                putPixel(x + w - 1 - dx, y + h - 1 - dy, color);
            }
        }
    }
}

void GfxCanvas::fillChamferRect(int x, int y, int w, int h, int cut, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    cut = std::min({ cut, w / 2, h / 2 });
    if (cut <= 0) {
        fillRect(x, y, w, h, color);
        return;
    }
    fillRect(x, y + cut, w, h - 2 * cut, color);
    for (int i = 0; i < cut; ++i) {
        int inset = cut - i;
        fillRect(x + inset, y + i, w - 2 * inset, 1, color);
        fillRect(x + inset, y + h - 1 - i, w - 2 * inset, 1, color);
    }
}

void GfxCanvas::drawChamferRect(int x, int y, int w, int h, int cut, uint16_t color, int thick) {
    if (w <= 0 || h <= 0 || thick <= 0) return;
    cut = std::min({ cut, w / 2, h / 2 });
    // Horizontal & vertical edges
    fillRect(x + cut, y, w - 2 * cut, thick, color);
    fillRect(x + cut, y + h - thick, w - 2 * cut, thick, color);
    fillRect(x, y + cut, thick, h - 2 * cut, color);
    fillRect(x + w - thick, y + cut, thick, h - 2 * cut, color);
    // 4 chamfer diagonals
    drawLine(x, y + cut, x + cut, y, color, thick);
    drawLine(x + w - 1 - cut, y, x + w - 1, y + cut, color, thick);
    drawLine(x, y + h - 1 - cut, x + cut, y + h - 1, color, thick);
    drawLine(x + w - 1 - cut, y + h - 1, x + w - 1, y + h - 1 - cut, color, thick);
}

void GfxCanvas::drawHardShadowPanel(int x, int y, int w, int h, int r,
                                    uint16_t fill, uint16_t border, uint16_t shadow,
                                    int thick, int shadow_off) {
    if (shadow_off > 0) {
        fillRoundRect(x + shadow_off, y + shadow_off, w, h, r, shadow);
    }
    fillRoundRect(x, y, w, h, r, fill);
    if (thick > 0) {
        drawRoundRect(x, y, w, h, r, border, thick);
    }
}

void GfxCanvas::drawDotGrid(int x, int y, int w, int h, int step, uint16_t color) {
    if (step < 4) step = 4;
    for (int py = y + step / 2; py < y + h; py += step) {
        for (int px = x + step / 2; px < x + w; px += step) {
            putPixel(px, py, color);
        }
    }
}

void GfxCanvas::drawSegmentedBar(int x, int y, int w, int h, int val, int max_val,
                                 uint16_t fill_col, uint16_t bg_col, uint16_t border_col, int segs) {
    if (max_val <= 0) max_val = 1;
    val = std::clamp(val, 0, max_val);
    fillRoundRect(x, y, w, h, 4, bg_col);

    int pad = 2;
    int iw = w - pad * 2;
    int ih = h - pad * 2;
    int fill_w = (iw * val) / max_val;
    if (fill_w > 0) {
        fillRect(x + pad, y + pad, fill_w, ih, fill_col);
        // Subtle top highlight stripe for crisp LCD feel
        fillRect(x + pad, y + pad, fill_w, std::max(1, ih / 4), blend(fill_col, Colors::kWhite, 75));
    }

    // Crisp vertical digital segment dividers
    if (segs > 1 && iw >= segs * 4) {
        for (int i = 1; i < segs; ++i) {
            int sx = x + pad + (iw * i) / segs;
            fillRect(sx, y + pad, 1, ih, bg_col);
        }
    }
    drawRoundRect(x, y, w, h, 4, border_col, 2);
}

void GfxCanvas::fillCircle(int cx, int cy, int r, uint16_t color) {
    if (r <= 0) return;
    int rr = r * r;
    for (int dy = -r; dy <= r; ++dy) {
        int dx = static_cast<int>(sqrtf(static_cast<float>(rr - dy * dy)) + 0.5f);
        fillRect(cx - dx, cy + dy, dx * 2 + 1, 1, color);
    }
}

void GfxCanvas::drawCircle(int cx, int cy, int r, uint16_t color, int thick) {
    if (r <= 0 || thick <= 0) return;
    int ro = r;
    int ri = std::max(0, r - thick);
    int ro2 = ro * ro;
    int ri2 = ri * ri;
    for (int dy = -ro; dy <= ro; ++dy) {
        for (int dx = -ro; dx <= ro; ++dx) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= ro2 && d2 >= ri2) {
                putPixel(cx + dx, cy + dy, color);
            }
        }
    }
}

void GfxCanvas::fillEllipse(int cx, int cy, int rx, int ry, uint16_t color) {
    if (rx <= 0 || ry <= 0) return;
    float irx2 = 1.0f / (rx * rx);
    float iry2 = 1.0f / (ry * ry);
    for (int dy = -ry; dy <= ry; ++dy) {
        float rem = 1.0f - (dy * dy) * iry2;
        if (rem < 0.0f) continue;
        int dx = static_cast<int>(sqrtf(rem / irx2) + 0.5f);
        fillRect(cx - dx, cy + dy, dx * 2 + 1, 1, color);
    }
}

void GfxCanvas::drawEllipse(int cx, int cy, int rx, int ry, uint16_t color, int thick) {
    if (rx <= 0 || ry <= 0 || thick <= 0) return;
    int steps = std::max(28, (rx + ry) * 2);
    float prev_x = cx + static_cast<float>(rx);
    float prev_y = static_cast<float>(cy);
    for (int i = 1; i <= steps; ++i) {
        float a = (6.2831853f * i) / steps;
        float nx = cx + cosf(a) * rx;
        float ny = cy + sinf(a) * ry;
        drawLine(static_cast<int>(prev_x + 0.5f), static_cast<int>(prev_y + 0.5f),
                 static_cast<int>(nx + 0.5f), static_cast<int>(ny + 0.5f), color, thick);
        prev_x = nx;
        prev_y = ny;
    }
}

void GfxCanvas::fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color) {
    if (y0 > y1) { std::swap(x0, x1); std::swap(y0, y1); }
    if (y1 > y2) { std::swap(x1, x2); std::swap(y1, y2); }
    if (y0 > y1) { std::swap(x0, x1); std::swap(y0, y1); }
    if (y0 == y2) return;
    for (int y = y0; y <= y2; ++y) {
        bool second = (y > y1) || (y1 == y0);
        int seg_h = second ? (y2 - y1) : (y1 - y0);
        if (seg_h == 0) continue;
        float alpha = static_cast<float>(y - y0) / (y2 - y0);
        float beta  = static_cast<float>(y - (second ? y1 : y0)) / seg_h;
        int ax = x0 + static_cast<int>((x2 - x0) * alpha);
        int bx = second ? (x1 + static_cast<int>((x2 - x1) * beta))
                        : (x0 + static_cast<int>((x1 - x0) * beta));
        if (ax > bx) std::swap(ax, bx);
        fillRect(ax, y, bx - ax + 1, 1, color);
    }
}

void GfxCanvas::drawLine(int x0, int y0, int x1, int y1, uint16_t color, int thick) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    int rad = thick / 2;
    while (true) {
        if (thick <= 1) putPixel(x0, y0, color);
        else fillRect(x0 - rad, y0 - rad, thick, thick, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void GfxCanvas::drawStar(int cx, int cy, int r_outer, int r_inner, uint16_t color) {
    fillTriangle(cx, cy - r_outer, cx - r_inner, cy, cx + r_inner, cy, color);
    fillTriangle(cx, cy + r_outer, cx - r_inner, cy, cx + r_inner, cy, color);
    fillTriangle(cx - r_outer, cy, cx, cy - r_inner, cx, cy + r_inner, color);
    fillTriangle(cx + r_outer, cy, cx, cy - r_inner, cx, cy + r_inner, color);
}

const GlyphInfo* GfxCanvas::findGlyph(const BitmapFont& font, uint32_t cp) const {
    int lo = 0, hi = font.glyph_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        uint32_t mcp = font.glyphs[mid].codepoint;
        if (mcp == cp) return &font.glyphs[mid];
        if (mcp < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return nullptr;
}

static uint32_t nextUtf8(const char*& p) {
    uint8_t c = static_cast<uint8_t>(*p++);
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0 && p[0]) {
        uint32_t cp = ((c & 0x1F) << 6) | (static_cast<uint8_t>(p[0]) & 0x3F);
        p += 1;
        return cp;
    }
    if ((c & 0xF0) == 0xE0 && p[0] && p[1]) {
        uint32_t cp = ((c & 0x0F) << 12) |
                      ((static_cast<uint8_t>(p[0]) & 0x3F) << 6) |
                      (static_cast<uint8_t>(p[1]) & 0x3F);
        p += 2;
        return cp;
    }
    if ((c & 0xF8) == 0xF0 && p[0] && p[1] && p[2]) {
        uint32_t cp = ((c & 0x07) << 18) |
                      ((static_cast<uint8_t>(p[0]) & 0x3F) << 12) |
                      ((static_cast<uint8_t>(p[1]) & 0x3F) << 6) |
                      (static_cast<uint8_t>(p[2]) & 0x3F);
        p += 3;
        return cp;
    }
    return '?';
}

int GfxCanvas::measureText(const BitmapFont& font, const char* utf8) const {
    if (!utf8) return 0;
    int total = 0;
    const char* p = utf8;
    while (*p) {
        uint32_t cp = nextUtf8(p);
        const GlyphInfo* g = findGlyph(font, cp);
        total += g ? g->advance : (font.px_size / 2);
    }
    return total;
}

void GfxCanvas::drawText(const BitmapFont& font, int x, int y, const char* utf8,
                         uint16_t color, bool shadow) {
    drawTextClipped(font, x, y, 2000, utf8, color, shadow);
}

void GfxCanvas::drawTextClipped(const BitmapFont& font, int x, int y, int max_w, const char* utf8,
                                uint16_t color, bool shadow) {
    if (!utf8) return;
    int pen_x = x;
    int limit_x = x + max_w;
    const char* p = utf8;
    while (*p) {
        uint32_t cp = nextUtf8(p);
        const GlyphInfo* g = findGlyph(font, cp);
        int adv = g ? g->advance : (font.px_size / 2);
        if (pen_x + adv > limit_x) break;
        if (!g) {
            pen_x += adv;
            continue;
        }
        int gx = pen_x + g->xoff;
        int gy = y + g->yoff;
        const uint8_t* bmp = font.bitmap + g->offset;
        int total_px = g->w * g->h;
        for (int idx = 0; idx < total_px; ++idx) {
            uint8_t packed = bmp[idx >> 1];
            uint8_t a4 = (idx & 1) ? (packed & 0x0F) : (packed >> 4);
            if (a4 == 0) continue;
            uint8_t a8 = static_cast<uint8_t>(a4 * 17);
            int px = gx + (idx % g->w);
            int py = gy + (idx / g->w);
            if (shadow) blendPixel(px + 1, py + 1, Colors::kBlack, a8);
            blendPixel(px, py, color, a8);
        }
        pen_x += adv;
    }
}

void GfxCanvas::drawTextCentered(const BitmapFont& font, int cx, int y, const char* utf8,
                                 uint16_t color, bool shadow) {
    int tw = measureText(font, utf8);
    drawText(font, cx - tw / 2, y, utf8, color, shadow);
}

void GfxCanvas::drawTextOutlinedCentered(const BitmapFont& font, int cx, int y, const char* utf8,
                                         uint16_t fill_col, uint16_t outline_col, int outline_px,
                                         uint16_t shadow_col, int shadow_dy) {
    int tw = measureText(font, utf8);
    int tx = cx - tw / 2;
    if (shadow_dy > 0) {
        drawText(font, tx, y + shadow_dy, utf8, shadow_col, false);
        drawText(font, tx + 1, y + shadow_dy, utf8, shadow_col, false);
    }
    if (outline_px > 0) {
        for (int dy = -outline_px; dy <= outline_px; ++dy) {
            for (int dx = -outline_px; dx <= outline_px; ++dx) {
                if (dx == 0 && dy == 0) continue;
                if (dx * dx + dy * dy > outline_px * outline_px + 1) continue;
                drawText(font, tx + dx, y + dy, utf8, outline_col, false);
            }
        }
    }
    drawText(font, tx, y, utf8, fill_col, false);
}

bool GfxCanvas::measureTextYBounds(const BitmapFont& font, const char* utf8,
                                   int& out_min_y, int& out_max_y) const {
    if (!utf8 || !utf8[0]) return false;
    int min_y = 1000;
    int max_y = -1000;
    bool found = false;
    const char* p = utf8;
    while (*p) {
        uint32_t cp = nextUtf8(p);
        const GlyphInfo* g = findGlyph(font, cp);
        if (g && g->h > 0) {
            min_y = std::min<int>(min_y, g->yoff);
            max_y = std::max<int>(max_y, g->yoff + g->h);
            found = true;
        }
    }
    if (found) {
        out_min_y = min_y;
        out_max_y = max_y;
    }
    return found;
}

int GfxCanvas::opticalTopY(const BitmapFont& font, int cy, const char* utf8) const {
    int min_y = 0, max_y = 0;
    if (measureTextYBounds(font, utf8, min_y, max_y) && (max_y - min_y) >= font.px_size / 3) {
        return cy - (min_y + max_y) / 2;
    }
    return cy - font.px_size / 2;
}

void GfxCanvas::drawTextCenteredXY(const BitmapFont& font, int cx, int cy, const char* utf8,
                                   uint16_t color, bool shadow) {
    int tw = measureText(font, utf8);
    int ty = opticalTopY(font, cy, utf8);
    drawText(font, cx - tw / 2, ty, utf8, color, shadow);
}

void GfxCanvas::drawTextVCentered(const BitmapFont& font, int x, int cy, const char* utf8,
                                  uint16_t color, bool shadow) {
    drawText(font, x, opticalTopY(font, cy, utf8), utf8, color, shadow);
}

void GfxCanvas::drawTextVCenteredClipped(const BitmapFont& font, int x, int cy, int max_w,
                                         const char* utf8, uint16_t color, bool shadow) {
    drawTextClipped(font, x, opticalTopY(font, cy, utf8), max_w, utf8, color, shadow);
}

void GfxCanvas::drawTextWrappedCentered(const BitmapFont& font, int cx, int y, int max_w, int line_h,
                                        int max_lines, const char* utf8, uint16_t color) {
    if (!utf8 || !utf8[0] || max_lines <= 0 || max_w <= 8) return;
    const char* p = utf8;
    for (int line = 0; line < max_lines && *p; ++line) {
        while (*p == ' ') ++p;
        if (!*p) break;

        char buf[128] = {};
        int bi = 0;
        int cur_w = 0;
        const char* last_space_p = nullptr;
        int last_space_bi = 0;

        while (*p && bi < 120) {
            const char* char_start = p;
            uint32_t cp = nextUtf8(p);
            int char_bytes = static_cast<int>(p - char_start);
            const GlyphInfo* g = findGlyph(font, cp);
            int adv = g ? g->advance : (font.px_size / 2);

            if (cur_w + adv > max_w && bi > 0) {
                if (last_space_p && cp < 0x80) {
                    p = last_space_p;
                    bi = last_space_bi;
                } else {
                    p = char_start;
                }
                break;
            }
            if (bi + char_bytes >= 124) {
                p = char_start;
                break;
            }
            for (int k = 0; k < char_bytes; ++k) buf[bi++] = char_start[k];
            cur_w += adv;
            if (cp == ' ') {
                last_space_p = p;
                last_space_bi = bi - 1;
            }
        }
        while (bi > 0 && buf[bi - 1] == ' ') --bi;
        buf[bi] = '\0';
        drawTextCenteredXY(font, cx, y + line * line_h + line_h / 2, buf, color, false);
    }
}
