#pragma once
#include <cstdint>

struct Rgb565Image {
    uint16_t w;
    uint16_t h;
    const uint16_t* pixels;
};

struct AlphaSprite {
    uint16_t w;
    uint16_t h;
    const uint16_t* rgb;
    const uint8_t* alpha4; // 2 pixels per byte: high nibble even, low nibble odd
};

constexpr int kCozyIconCount = 18;
constexpr int kStackChanVisorX = 18;
constexpr int kStackChanVisorY = 30;
constexpr int kStackChanVisorW = 55;
constexpr int kStackChanVisorH = 56;

extern const Rgb565Image g_arena_bg;
extern const Rgb565Image g_title_bg;
extern const AlphaSprite g_stackchan_sprite;
extern const AlphaSprite g_cozy_icons[kCozyIconCount];
