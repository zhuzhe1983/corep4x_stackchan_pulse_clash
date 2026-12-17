# PULSE CLASH · StackChan Edition (脉冲对决)

![Pulse Clash CoreP4X + StackChan Cover](release/cover_pulse_clash_corep4x.png)

A cozy tabletop collectible card battle game for **M5Stack CoreP4X (2.64" 480×480 IPS, ESP32-P4)** + **StackChan Body (A180)** — inspired by `CardputerZero/PulseClash` (`tactical-v1`), featuring live 3/4 OLED expressions, dual-servo reactions, RGB lighting, synthesized digital-pulse arcade SFX, and NTAG215 NFC player cards. Also includes a **CoreS3 (320×240)** compact layout for easy `esp32s3` ESP-IDF porting.

> **M5Burner Ready**: Pre-built single-file ESP32-P4 firmware (`0x0` offset) and publish assets are included in [`release/`](release/M5BURNER_PUBLISH.md).

---

## Key Features / 特色功能

- **Cozy Maker Tabletop UI (30 FPS Dual-FB Zero-Copy + PSRAM Cache)**
  - Cutting-mat tabletop diorama backdrop, molded-plastic collectible cards (Green / Blue / Purple / Red hardware shells), unified 2-row character status plates (Name + Segmented Battery / HP), and Apple Yuanti SC Bold rounded anti-aliased CJK/EN/JA fonts.
- **Fluid 4-Way Touch Controls + Horizontal Row Scrolling**
  - Play cards by **swiping up**, **holding (0.38s)**, **double-tapping**, or **tapping card + tapping table**.
  - Hand cards (`92×98px`) and deployed board units (`144×66px`) maintain fixed readable widths and support smooth **horizontal swipe scrolling** when overflowing.
- **Expressive StackChan Rival (OLED + Servo + RGB + Digital-Pulse SFX)**
  - 3/4 ceramic StackChan avatar with live tilted OLED expressions reacting to advantage, tension, danger, and direct hits — synced with SCS0009 servo body motion, PY32L020 RGB effects, and 19 synthesized PWM/LFSR/FM chiptune SFX on ES8311.
- **Hearthstone-Inspired Deck Studio & NTAG215 NFC Player Cards (50-Card Collection)**
  - Tap any blank/uninitialized NFC card to register your name, open **5 starter packs × 10 cards = 50 collectible cards**, and write & read-back verify directly onto an NTAG215 card (`~185B / 504B` NDEF JSON) or bind via UID in NVS.
  - **My Deck Showcase (`DECK_VIEW`)**: Top player deck box header with an interactive **6-bar Mana Curve histogram**, left cost-sorted scrollable **Card Strip** (with `×2` grouping & shell rarity stripes), and right **Hero Collector Card Showcase** (`180×194px` big card art, shell bonus pill, wrapped card text & rarity breakdown).
  - **Split-Screen Deck Builder (`DECK_BUILD`)**: Left filterable cost-sorted **Collection Binder** (`All / Unit / Add-on / Tactic` + swipeable 3×2 pages) paired with a right **Live Deck Strip** (tap right strip to remove, watch the live Mana Curve update on every tap, plus 1-tap `Clear` & `Auto Deck`).
- **Battle History Log, Turn Timer & Full Trilingual i18n**
  - Battle event banners hold for `0.5s` then fly into the top-left Turn pill in 3–4 frames; tap the Turn pill anytime to open the fullscreen scrollable **Battle Log**.
  - Optional turn countdown (**OFF / 15s / 30s**) with live draining progress bar (automatically pauses in menus/logs).
  - Instant live switching between **简体中文 / English / 日本語**, persisted in NVS alongside brightness, SFX, and servo settings.

---

## Hardware Setup

| Component | Role |
|---|---|
| **M5Stack CoreP4X** | ESP32-P4 (16MB Flash, 32MB PSRAM), ST7102 480×480 MIPI DSI LCD, CST3530 Touch, ES8311 Audio |
| **StackChan Body (A180)** | PY32L020 RGB LEDs, SCS0009 Dual Servos (Pan/Tilt), ST25R3916 NFC Reader |
| **NTAG215 NFC Cards** *(optional)* | Store player profile + 50-card collection + 12-card active deck |

---

## Quick Flash (Pre-built Binary)

Flash the single merged firmware binary at offset `0x0`:

```bash
esptool.py --chip esp32p4 -p /dev/cu.usbmodem2143101 -b 460800 \
  write_flash --flash_mode dio --flash_freq 80m --flash_size 16MB \
  0x0 release/PulseClash_CoreP4X_StackChan_v1.0.0_merged_0x0.bin
```

Or upload directly via **M5Burner** ([https://burner.m5stack.com/](https://burner.m5stack.com/)) using [`release/M5BURNER_PUBLISH.md`](release/M5BURNER_PUBLISH.md).

---

## Build from Source (ESP-IDF v5.5.3+)

```bash
source ~/.espressif/frameworks/esp-idf-v5.5.3/export.sh
idf.py set-target esp32p4
idf.py build
idf.py -p /dev/cu.usbmodem2143101 flash monitor
```

### Regenerating Fonts & Sprites
```bash
# Rebuild baseline-normalized rounded ZH/EN/JA bitmap fonts (16/18/20/26/34px)
python3 tools/gen_assets.py

# Re-slice HD RGBA assets & pack RGB565/A4 sprites into main/ui/ui_sprites_gen.{hpp,cpp}
python3 tools/pack_c_assets.py
```

### Porting to CoreS3 (`320×240`)
```bash
idf.py -D SDKCONFIG_DEFAULTS=sdkconfig.defaults.esp32s3 set-target esp32s3
```
Implement the hardware drivers in `main/hal/board_s3_stub.cpp` — `UiLayout::forScreen(320, 240)` and all game/UI logic activate automatically.
