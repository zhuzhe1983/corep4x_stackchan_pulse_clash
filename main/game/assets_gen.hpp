#pragma once
#include <cstdint>

struct GlyphInfo {
    uint32_t codepoint;
    uint8_t w;
    uint8_t h;
    int8_t xoff;
    int8_t yoff;
    uint8_t advance;
    uint32_t offset;
};

struct BitmapFont {
    uint8_t px_size;
    uint16_t glyph_count;
    const GlyphInfo* glyphs;
    const uint8_t* bitmap;
};

extern const BitmapFont g_font16;
extern const BitmapFont g_font18;
extern const BitmapFont g_font20;
extern const BitmapFont g_font26;
extern const BitmapFont g_font34;
