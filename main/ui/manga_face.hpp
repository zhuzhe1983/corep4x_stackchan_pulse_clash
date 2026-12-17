#pragma once

#include <cstdint>
#include "gfx.hpp"
#include "layout.hpp"
#include "bot_mood.hpp"

class MangaFaceRenderer {
public:
    // Draws expressive anime/manga StackChan face inside `box`
    static void draw(GfxCanvas& g, const Rect& box, MangaExpr expr,
                     uint32_t now_ms, float gaze_x, float gaze_y, bool targetable_face);

    // Draws manga spiky speech bubble inside `box`
    static void drawSpeechBubble(GfxCanvas& g, const Rect& box, const char* text,
                                 MangaExpr expr, bool compact);
};
