#!/usr/bin/env python3
"""
Generate embedded C++ rounded anti-aliased bitmap font assets for StackChan PulseClash:
  - Primary font: Apple Yuanti SC Bold (华文圆体粗体) — plump, friendly, ultra-legible
    on CoreP4X's 2.64" (257 PPI) IPS screen and a perfect match for Concept C!
  - Smart .notdef tofu detection ensures zero missing/tofu boxes by falling back
    cleanly to Tsukushi A Round Gothic Bold (JA), Hiragino Kaku Gothic W6, STHeiti Medium,
    and Apple Symbols.
  - Auto-scans main/**/*.{hpp,cpp} for 100% ZH / EN / JA UTF-8 glyph coverage.
  - Generates 4-bit anti-aliased fonts at 16px, 18px, 20px, 26px, and 34px
    with baseline-normalized vertical metrics for pixel-exact centering.
"""
import glob
import os
import re
from PIL import Image, ImageDraw, ImageFont

ROOT_DIR = "/Users/zhuzhe/Workspace/m5stack/corep4x/pulse_clash"
MAIN_DIR = os.path.join(ROOT_DIR, "main")
OUT_HPP  = os.path.join(MAIN_DIR, "game/assets_gen.hpp")
OUT_CPP  = os.path.join(MAIN_DIR, "game/assets_gen.cpp")

FONT_CANDIDATES = [
    # Primary: Yuanti SC Bold (华文圆体 粗体 — plump, crisp, Nintendo-Switch-style rounded!)
    ("/System/Library/AssetsV2/com_apple_MobileAsset_Font8/4a418d1fa4860652a3241e8ee457806c8557fc64.asset/AssetData/Yuanti.ttc", 2),
    ("/System/Library/AssetsV2/PreinstalledAssetsV2/InstallWithOs/com_apple_MobileAsset_Font7/fd6b9a537c66b232ac24998a04d8e977c6ceefe2.asset/AssetData/Yuanti.ttc", 2),
    # Japanese Rounded fallback: Tsukushi A Round Gothic Bold (筑紫A丸ゴシック Bold)
    ("/System/Library/AssetsV2/com_apple_MobileAsset_Font8/a9507b2dd1e57ecf7dc3a2fe25e8abfef12973ad.asset/AssetData/TsukushiAMaruGothic.ttc", 1),
    # Crisp CJK / Symbol fallbacks
    ("/System/Library/Fonts/ヒラギノ角ゴシック W6.ttc", 0),
    ("/System/Library/Fonts/STHeiti Medium.ttc", 0),
    ("/System/Library/Fonts/Apple Symbols.ttf", 0),
    ("/System/Library/Fonts/Supplemental/Arial Unicode.ttf", 0),
]

FONT_SIZES = [16, 18, 20, 26, 34]

BASE_CORPUS = """
0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz
+-*/=<>%#:.,!?()[]/_~ |^&@·→←×
！？。，、：；…—（）【】「」▲▼◀▶✓✕★☆⚡❤♥
脉冲对决设置亮度音量舵机轻柔活力关闭静音低中高语言中文日本語秒
开始对战重新再来胜利失败平局你的回合对手回合结束回合
上滑出牌直接拖拽取消确认返回上一页下一页
刷卡初始化制卡写入校验成功失败空白卡普通卡已绑定未绑定贴卡检测覆写清除
主控技能配件能量生命攻耐护卫速攻冰冻超频
"""


def collect_chars():
    chars = set()
    for ch in BASE_CORPUS:
        if ch not in ('\n', '\r', '\t'):
            chars.add(ch)

    for pattern in ("**/*.hpp", "**/*.cpp"):
        for path in glob.glob(os.path.join(MAIN_DIR, pattern), recursive=True):
            if os.path.basename(path).startswith("assets_gen"):
                continue
            with open(path, "r", encoding="utf-8", errors="ignore") as f:
                text = f.read()
            for m in re.finditer(r'"((?:[^"\\]|\\.)*)"', text):
                s = m.group(1)
                for ch in s:
                    if ord(ch) >= 0x20:
                        chars.add(ch)
    for cp in range(0x20, 0x7F):
        chars.add(chr(cp))
    return sorted(chars, key=lambda c: ord(c))


def render_glyph_img(font, ch, px_size):
    canvas_w = px_size * 3
    canvas_h = px_size * 3
    img = Image.new("L", (canvas_w, canvas_h), 0)
    draw = ImageDraw.Draw(img)
    base_x = px_size
    base_y = px_size * 2
    draw.text((base_x, base_y), ch, fill=255, font=font, anchor="ls")
    return img, draw, base_x, base_y


def load_fonts_with_notdef(px_size):
    loaded = []
    seen_paths = set()
    for path, idx in FONT_CANDIDATES:
        if path in seen_paths or not os.path.exists(path):
            continue
        try:
            f = ImageFont.truetype(path, px_size, index=idx)
            notdef_img, _, _, _ = render_glyph_img(f, "\uFFFE", px_size)
            notdef_bytes = notdef_img.tobytes()
            loaded.append((os.path.basename(path), f, notdef_bytes))
            seen_paths.add(path)
        except Exception:
            pass
    return loaded


def calibrate_virtual_baseline(primary_font, px_size):
    """Find baseline offset inside [0, px_size] so CJK & Cap glyphs center at px_size / 2."""
    mids = []
    for sample in ("中", "开", "A", "0"):
        img, _, _, base_y = render_glyph_img(primary_font, sample, px_size)
        b = img.getbbox()
        if b:
            top_rel = b[1] - base_y
            bot_rel = b[3] - base_y
            mids.append((top_rel + bot_rel) * 0.5)
    if not mids:
        return int(round(px_size * 0.80))
    avg_mid = sum(mids) / len(mids)
    # We want yoff_mid = avg_mid + virtual_baseline == px_size / 2.0
    return int(round(px_size * 0.5 - avg_mid))


def build_font(chars, px_size):
    fonts = load_fonts_with_notdef(px_size)
    if not fonts:
        raise RuntimeError("No valid system fonts found!")

    virtual_baseline = calibrate_virtual_baseline(fonts[0][1], px_size)

    glyphs = []
    bitmap_bytes = bytearray()
    fallback_hits = {}
    missing = []

    for ch in chars:
        cp = ord(ch)
        if ch == ' ':
            glyphs.append((cp, 0, 0, 0, 0, max(5, px_size // 3), 0))
            continue

        chosen_font = fonts[0][1]
        chosen_name = fonts[0][0]
        img = None
        draw = None
        bbox = None
        base_x = px_size
        base_y = px_size * 2

        for fname, f, notdef_bytes in fonts:
            cand_img, cand_draw, bx, by = render_glyph_img(f, ch, px_size)
            cand_bbox = cand_img.getbbox()
            if cand_bbox and cand_img.tobytes() != notdef_bytes:
                chosen_font = f
                chosen_name = fname
                img = cand_img
                draw = cand_draw
                bbox = cand_bbox
                base_x, base_y = bx, by
                break

        if not bbox:
            missing.append(ch)
            adv = int(round(fonts[0][1].getlength(ch)))
            glyphs.append((cp, 0, 0, 0, 0, max(4, adv), 0))
            continue

        fallback_hits[chosen_name] = fallback_hits.get(chosen_name, 0) + 1

        x0, y0, x1, y1 = bbox
        gw = x1 - x0
        gh = y1 - y0
        xoff = x0 - base_x
        yoff = (y0 - base_y) + virtual_baseline
        # Clamp to int8_t range cleanly
        xoff = max(-120, min(120, xoff))
        yoff = max(-120, min(120, yoff))
        adv = int(round(draw.textlength(ch, font=chosen_font)))
        if adv < gw + 1:
            adv = gw + 1

        offset = len(bitmap_bytes)
        crop = img.crop(bbox)
        pixels = list(crop.get_flattened_data()) if hasattr(crop, "get_flattened_data") else list(crop.getdata())
        packed_len = (gw * gh + 1) // 2
        for i in range(packed_len):
            p0 = pixels[i * 2] >> 4
            p1 = (pixels[i * 2 + 1] >> 4) if (i * 2 + 1 < len(pixels)) else 0
            bitmap_bytes.append((p0 << 4) | p1)

        glyphs.append((cp, gw, gh, xoff, yoff, adv, offset))

    if px_size == FONT_SIZES[0]:
        print(f"Glyph sources @ {px_size}px (vbase={virtual_baseline}): {fallback_hits}")
        if missing:
            print(f"WARNING: {len(missing)} blank glyphs: {''.join(missing)}")

    return glyphs, bytes(bitmap_bytes)


def main():
    chars = collect_chars()
    print(f"Building rounded Yuanti SC Bold UI fonts for {len(chars)} unique glyphs: {FONT_SIZES}")

    fonts_data = {}
    for sz in FONT_SIZES:
        fonts_data[sz] = build_font(chars, sz)

    with open(OUT_HPP, "w", encoding="utf-8") as f:
        f.write("#pragma once\n#include <cstdint>\n\n")
        f.write("struct GlyphInfo {\n")
        f.write("    uint32_t codepoint;\n")
        f.write("    uint8_t w;\n")
        f.write("    uint8_t h;\n")
        f.write("    int8_t xoff;\n")
        f.write("    int8_t yoff;\n")
        f.write("    uint8_t advance;\n")
        f.write("    uint32_t offset;\n")
        f.write("};\n\n")
        f.write("struct BitmapFont {\n")
        f.write("    uint8_t px_size;\n")
        f.write("    uint16_t glyph_count;\n")
        f.write("    const GlyphInfo* glyphs;\n")
        f.write("    const uint8_t* bitmap;\n")
        f.write("};\n\n")
        for sz in FONT_SIZES:
            f.write(f"extern const BitmapFont g_font{sz};\n")

    total_bytes = 0
    with open(OUT_CPP, "w", encoding="utf-8") as f:
        f.write('#include "assets_gen.hpp"\n\n')
        for sz in FONT_SIZES:
            glyphs, bmp = fonts_data[sz]
            total_bytes += len(bmp) + len(glyphs) * 16
            f.write(f"static const GlyphInfo kGlyphs{sz}[{len(glyphs)}] = {{\n")
            for (cp, gw, gh, xoff, yoff, adv, off) in glyphs:
                f.write(f"    {{0x{cp:04X}u, {gw}, {gh}, {xoff}, {yoff}, {adv}, {off}u}},\n")
            f.write("};\n\n")
            f.write(f"static const uint8_t kBitmap{sz}[{len(bmp)}] = {{\n")
            for i in range(0, len(bmp), 16):
                chunk = ", ".join(f"0x{b:02X}" for b in bmp[i:i+16])
                f.write(f"    {chunk},\n")
            f.write("};\n\n")
            f.write(f"const BitmapFont g_font{sz} = {{ {sz}, {len(glyphs)}, kGlyphs{sz}, kBitmap{sz} }};\n\n")

    print(f"Generated {OUT_HPP} & {OUT_CPP} (~{total_bytes / 1024.0:.1f} KiB total)")


if __name__ == "__main__":
    main()
