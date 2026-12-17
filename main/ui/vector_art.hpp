#pragma once

#include <cstdint>
#include "gfx.hpp"
#include "card_db.hpp"

namespace VectorArt {

// Crisp pure-vector UI utility icons (drawn centered at cx, cy within box 'size')
void drawGearIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawResetIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawExitIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawNfcWaveIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawBoltIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawShieldIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawSwordIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawSnowflakeIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawBrightnessIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawSpeakerIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color, bool muted);
void drawServoIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawUpArrowIcon(GfxCanvas& g, int cx, int cy, int r, uint16_t color);
void drawBatteryPip(GfxCanvas& g, int x, int y, int w, int h, bool filled);
void drawBatteryMeter(GfxCanvas& g, int x, int y, int w, int h, int energy, int max_energy);

// Pure-vector industrial digital-product card illustration for every one of the 32 PulseClash cards!
void drawCardGadgetIcon(GfxCanvas& g, int cx, int cy, int size, const CardDef& card, uint16_t accent);

// Stylized Pokémon-inspired Digital Hardware Battle Stage background & isometric platform pads
void drawPokemonDigitalArena(GfxCanvas& g,
                             int stage_y, int stage_h,
                             int enemy_pad_cx, int enemy_pad_cy, int enemy_pad_rx, int enemy_pad_ry,
                             int player_pad_cx, int player_pad_cy, int player_pad_rx, int player_pad_ry,
                             bool drop_zone_hot, uint32_t now_ms);

} // namespace VectorArt
