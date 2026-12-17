#!/usr/bin/env python3
"""
Slice & pack Concept C Cozy Tabletop HD assets for CoreP4X (480x480) PulseClash:
  1. Preserves full-resolution transparent RGBA PNGs in assets_hd/sliced/.
  2. Uses border flood-fill chroma keying + magenta de-spill for razor-clean edges
     on white M5Stack plastic hardware and violet icons alike.
  3. Auto-measures exact OLED visor box on StackChan sprite & coaster positions on Arena BG.
  4. Generates a visual QA contact sheet (assets_hd/sliced_qa_preview.png).
  5. Packs 480x480 RGB565 backdrops & RGB565+A4 sprites into main/ui/ui_sprites_gen.{hpp,cpp}.
"""
from collections import deque
import os
from PIL import Image, ImageDraw

ROOT       = "/Users/zhuzhe/Workspace/m5stack/corep4x/pulse_clash"
RAW_DIR    = os.path.join(ROOT, "assets_hd/raw")
SLICED_DIR = os.path.join(ROOT, "assets_hd/sliced")
OUT_HPP    = os.path.join(ROOT, "main/ui/ui_sprites_gen.hpp")
OUT_CPP    = os.path.join(ROOT, "main/ui/ui_sprites_gen.cpp")

# Configurable target firmware sizes (easy to adjust after real-device review!)
BG_SIZE         = (480, 480)
STACKCHAN_SIZE  = (116, 108)  # Crisp 3D toy StackChan sprite
ICON_SIZE       = (56, 56)    # Crisp cozy 3D card & board token icons

HW_NAMES = [
    "00_stamp",
    "01_atom_s3",
    "02_atom_cam",
    "03_atom_echo",
    "04_stick_c",
    "05_core_s3",
    "06_m5_dial",
    "07_cardputer",
    "08_core_p4x",
]

SKILL_NAMES = [
    "09_bolt_zap",
    "10_ice_stop",
    "11_reset_btn",
    "12_repair_kit",
    "13_overclock",
    "14_compile",
    "15_seize_mag",
    "16_servo_hat",
    "17_battery",
]


def rgb_to_565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def chroma_key_magenta(img_rgb):
    """Flood-fill outer #FF00FF magenta background + smooth boundary de-spill."""
    img = img_rgb.convert("RGBA")
    w, h = img.size
    px = img.load()

    def is_bg_core(r, g, b):
        # Pure magenta background or JPEG-compressed near-magenta
        m = min(r, b) - g
        return (m > 78 and r > 145 and b > 145 and g < 135)

    visited = bytearray(w * h)
    is_bg = bytearray(w * h)
    q = deque()

    # Seed flood-fill from all 4 outer borders
    for x in range(w):
        for y in (0, h - 1):
            idx = y * w + x
            r, g, b, _ = px[x, y]
            if not visited[idx] and is_bg_core(r, g, b):
                visited[idx] = 1
                is_bg[idx] = 1
                q.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            idx = y * w + x
            r, g, b, _ = px[x, y]
            if not visited[idx] and is_bg_core(r, g, b):
                visited[idx] = 1
                is_bg[idx] = 1
                q.append((x, y))

    while q:
        cx, cy = q.popleft()
        for nx, ny in ((cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)):
            if 0 <= nx < w and 0 <= ny < h:
                nidx = ny * w + nx
                if not visited[nidx]:
                    r, g, b, _ = px[nx, ny]
                    if is_bg_core(r, g, b):
                        visited[nidx] = 1
                        is_bg[nidx] = 1
                        q.append((nx, ny))

    # Build 2-ring boundary mask adjacent to background for anti-aliased edge cleanup & de-spill
    dist = bytearray(w * h)  # 0 = interior, 1 = bg, 2 = ring1, 3 = ring2
    for i in range(w * h):
        if is_bg[i]:
            dist[i] = 1

    for ring_val, prev_val in ((2, 1), (3, 2)):
        for y in range(h):
            row = y * w
            for x in range(w):
                idx = row + x
                if dist[idx] != 0:
                    continue
                for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                    if 0 <= nx < w and 0 <= ny < h and dist[ny * w + nx] == prev_val:
                        dist[idx] = ring_val
                        break

    for y in range(h):
        row = y * w
        for x in range(w):
            idx = row + x
            d = dist[idx]
            r, g, b, _ = px[x, y]
            if d == 1:
                px[x, y] = (0, 0, 0, 0)
            elif d in (2, 3):
                m = min(r, b) - g
                if m > 18:
                    # Estimate magenta background contribution alpha_bg in [0..1]
                    bg_frac = min(1.0, max(0.0, (m - 12.0) / 145.0))
                    fg_alpha = max(0.0, 1.0 - bg_frac)
                    if d == 2 and fg_alpha < 0.18:
                        px[x, y] = (0, 0, 0, 0)
                    else:
                        # Un-premultiply magenta (#FF00FF) contamination from edge pixel!
                        nr = int(min(255, max(0, (r - 255.0 * bg_frac) / max(0.25, fg_alpha))))
                        ng = int(min(255, max(0, g / max(0.25, fg_alpha))))
                        nb = int(min(255, max(0, (b - 255.0 * bg_frac) / max(0.25, fg_alpha))))
                        # Clamp any residual pink spill
                        if min(nr, nb) - ng > 25:
                            avg_rb = (nr + nb) // 2
                            excess = min(nr, nb) - ng - 20
                            nr = max(ng, nr - excess)
                            nb = max(ng, nb - excess)
                        a_byte = int(round((fg_alpha if d == 2 else min(1.0, fg_alpha + 0.35)) * 255))
                        px[x, y] = (nr, ng, nb, a_byte)

    return img


def tight_crop_square(rgba_img, out_px, pad_ratio=0.04):
    """Crop tightly to opaque content and center inside a square RGBA canvas."""
    alpha = rgba_img.split()[3]
    # Threshold alpha > 24 for clean tight bounding box
    mask = alpha.point(lambda a: 255 if a > 24 else 0)
    bbox = mask.getbbox()
    if not bbox:
        return Image.new("RGBA", (out_px, out_px), (0, 0, 0, 0))
    crop = rgba_img.crop(bbox)
    cw, ch = crop.size
    inner = int(round(out_px * (1.0 - 2.0 * pad_ratio)))
    scale = min(inner / cw, inner / ch)
    nw = max(1, int(round(cw * scale)))
    nh = max(1, int(round(ch * scale)))
    resized = crop.resize((nw, nh), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (out_px, out_px), (0, 0, 0, 0))
    canvas.paste(resized, ((out_px - nw) // 2, (out_px - nh) // 2), resized)
    return canvas


def tight_crop_rect(rgba_img, out_w, out_h, pad_ratio=0.02):
    alpha = rgba_img.split()[3]
    mask = alpha.point(lambda a: 255 if a > 24 else 0)
    bbox = mask.getbbox()
    if not bbox:
        return Image.new("RGBA", (out_w, out_h), (0, 0, 0, 0))
    crop = rgba_img.crop(bbox)
    cw, ch = crop.size
    iw = int(round(out_w * (1.0 - 2.0 * pad_ratio)))
    ih = int(round(out_h * (1.0 - 2.0 * pad_ratio)))
    scale = min(iw / cw, ih / ch)
    nw = max(1, int(round(cw * scale)))
    nh = max(1, int(round(ch * scale)))
    resized = crop.resize((nw, nh), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (out_w, out_h), (0, 0, 0, 0))
    canvas.paste(resized, ((out_w - nw) // 2, (out_h - nh) // 2), resized)
    return canvas


def detect_dark_visor_rect(rgba_img):
    """Detect the exact jet-black OLED screen visor rectangle inside the StackChan sprite."""
    w, h = rgba_img.size
    px = rgba_img.load()
    min_x, min_y = w, h
    max_x, max_y = 0, 0
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a > 220 and r < 42 and g < 46 and b < 54:
                if x < min_x: min_x = x
                if y < min_y: min_y = y
                if x > max_x: max_x = x
                if y > max_y: max_y = y
    if max_x <= min_x or max_y <= min_y:
        return (w // 4, h // 5, w // 2, h // 2)
    return (min_x, min_y, max_x - min_x + 1, max_y - min_y + 1)


def pack_rgba_to_565_a4(rgba_img):
    """Pack RGBA image into (rgb565_list, alpha4_bytes)."""
    w, h = rgba_img.size
    px = list(rgba_img.getdata())
    rgb565 = []
    a4 = bytearray((w * h + 1) // 2)
    for i, (r, g, b, a) in enumerate(px):
        rgb565.append(rgb_to_565(r, g, b))
        nib = (a >> 4) & 0x0F
        if (i & 1) == 0:
            a4[i >> 1] = nib << 4
        else:
            a4[i >> 1] |= nib
    return rgb565, bytes(a4)


def pack_rgb_to_565(rgb_img):
    rgb = rgb_img.convert("RGB")
    return [rgb_to_565(r, g, b) for (r, g, b) in rgb.getdata()]


def main():
    os.makedirs(SLICED_DIR, exist_ok=True)

    # 1. Process full-bleed Arena & Title Backdrops
    arena_hd = Image.open(os.path.join(RAW_DIR, "arena_bg_hd.jpg")).convert("RGB")
    title_hd = Image.open(os.path.join(RAW_DIR, "title_bg_hd.jpg")).convert("RGB")
    arena_hd.save(os.path.join(SLICED_DIR, "arena_bg_1024.png"))
    title_hd.save(os.path.join(SLICED_DIR, "title_bg_1024.png"))

    arena_480 = arena_hd.resize(BG_SIZE, Image.Resampling.LANCZOS)
    title_480 = title_hd.resize(BG_SIZE, Image.Resampling.LANCZOS)

    # 2. Slice 3D Toy StackChan Sprite (HD + firmware size) & detect exact OLED visor rect
    sc_raw = Image.open(os.path.join(RAW_DIR, "stackchan_toy_hd.jpg"))
    sc_rgba = chroma_key_magenta(sc_raw)
    sc_hd_clean = tight_crop_rect(sc_rgba, 512, 480, pad_ratio=0.02)
    sc_hd_clean.save(os.path.join(SLICED_DIR, "stackchan_toy_hd.png"))

    sc_fw = tight_crop_rect(sc_rgba, STACKCHAN_SIZE[0], STACKCHAN_SIZE[1], pad_ratio=0.02)
    sc_fw.save(os.path.join(SLICED_DIR, "stackchan_toy_fw.png"))
    visor = detect_dark_visor_rect(sc_fw)
    print(f"StackChan FW sprite {STACKCHAN_SIZE}, detected OLED visor rect: {visor}")

    # 3. Slice 18 Cozy Toy Icons (9 M5 hardware + 9 skills) from two 3x3 sheets
    sheets = [
        (os.path.join(RAW_DIR, "m5_hardware_sheet_hd.jpg"), HW_NAMES),
        (os.path.join(RAW_DIR, "skill_icons_sheet_hd.jpg"), SKILL_NAMES),
    ]
    fw_icons = []
    hd_icons = []
    for sheet_path, names in sheets:
        sheet = Image.open(sheet_path)
        sw, sh = sheet.size
        cw, ch = sw / 3.0, sh / 3.0
        for idx, name in enumerate(names):
            r = idx // 3
            c = idx % 3
            cell = sheet.crop((int(c * cw), int(r * ch), int((c + 1) * cw), int((r + 1) * ch)))
            cell_rgba = chroma_key_magenta(cell)
            hd_icon = tight_crop_square(cell_rgba, 320, pad_ratio=0.05)
            hd_icon.save(os.path.join(SLICED_DIR, f"icon_{name}_hd.png"))
            hd_icons.append((name, hd_icon))

            fw_icon = tight_crop_square(cell_rgba, ICON_SIZE[0], pad_ratio=0.04)
            fw_icons.append((name, fw_icon))

    # 4. Generate Visual QA Preview Sheet (showing cutouts on BOTH teal cutting-mat & warm ivory!)
    qa_w, qa_h = 960, 720
    qa = Image.new("RGB", (qa_w, qa_h), (26, 54, 60))
    draw = ImageDraw.Draw(qa)
    # Right half warm ivory card backdrop to test edge cleanliness on light surface too
    draw.rectangle([qa_w // 2, 0, qa_w, qa_h], fill=(250, 246, 238))
    # Paste StackChan on left (dark teal) and right (warm ivory)
    sc_prev = sc_hd_clean.resize((160, 150), Image.Resampling.LANCZOS)
    qa.paste(sc_prev, (20, 20), sc_prev)
    qa.paste(sc_prev, (qa_w // 2 + 20, 20), sc_prev)
    # Draw visor box verify overlay on StackChan preview
    vx, vy, vw, vh = visor
    sx = 160.0 / STACKCHAN_SIZE[0]
    sy = 150.0 / STACKCHAN_SIZE[1]
    draw.rectangle([20 + int(vx * sx), 20 + int(vy * sy),
                    20 + int((vx + vw) * sx), 20 + int((vy + vh) * sy)],
                   outline=(0, 230, 190), width=2)

    # Paste all 18 icons (6 cols x 3 rows) on left dark half AND right light half
    for i, (name, ic) in enumerate(hd_icons):
        thumb = ic.resize((68, 68), Image.Resampling.LANCZOS)
        col = i % 6
        row = i // 6
        qa.paste(thumb, (16 + col * 76, 195 + row * 165), thumb)
        qa.paste(thumb, (qa_w // 2 + 16 + col * 76, 195 + row * 165), thumb)
    qa_path = os.path.join(ROOT, "assets_hd/sliced_qa_preview.png")
    qa.save(qa_path)
    print(f"Saved visual QA sheet: {qa_path}")

    # 5. Write C++ Header & Source (main/ui/ui_sprites_gen.hpp / .cpp)
    with open(OUT_HPP, "w", encoding="utf-8") as f:
        f.write("#pragma once\n#include <cstdint>\n\n")
        f.write("struct Rgb565Image {\n")
        f.write("    uint16_t w;\n")
        f.write("    uint16_t h;\n")
        f.write("    const uint16_t* pixels;\n")
        f.write("};\n\n")
        f.write("struct AlphaSprite {\n")
        f.write("    uint16_t w;\n")
        f.write("    uint16_t h;\n")
        f.write("    const uint16_t* rgb;\n")
        f.write("    const uint8_t* alpha4; // 2 pixels per byte: high nibble even, low nibble odd\n")
        f.write("};\n\n")
        f.write("constexpr int kCozyIconCount = 18;\n")
        f.write(f"constexpr int kStackChanVisorX = {visor[0]};\n")
        f.write(f"constexpr int kStackChanVisorY = {visor[1]};\n")
        f.write(f"constexpr int kStackChanVisorW = {visor[2]};\n")
        f.write(f"constexpr int kStackChanVisorH = {visor[3]};\n\n")
        f.write("extern const Rgb565Image g_arena_bg;\n")
        f.write("extern const Rgb565Image g_title_bg;\n")
        f.write("extern const AlphaSprite g_stackchan_sprite;\n")
        f.write("extern const AlphaSprite g_cozy_icons[kCozyIconCount];\n")

    total_bytes = 0

    def write_u16_array(f, name, arr):
        nonlocal total_bytes
        total_bytes += len(arr) * 2
        f.write(f"static const uint16_t {name}[{len(arr)}] = {{\n")
        for i in range(0, len(arr), 12):
            chunk = ", ".join(f"0x{v:04X}" for v in arr[i:i+12])
            f.write(f"    {chunk},\n")
        f.write("};\n\n")

    def write_u8_array(f, name, data):
        nonlocal total_bytes
        total_bytes += len(data)
        f.write(f"static const uint8_t {name}[{len(data)}] = {{\n")
        for i in range(0, len(data), 16):
            chunk = ", ".join(f"0x{b:02X}" for b in data[i:i+16])
            f.write(f"    {chunk},\n")
        f.write("};\n\n")

    with open(OUT_CPP, "w", encoding="utf-8") as f:
        f.write('#include "ui_sprites_gen.hpp"\n\n')
        write_u16_array(f, "kArenaBgPx", pack_rgb_to_565(arena_480))
        write_u16_array(f, "kTitleBgPx", pack_rgb_to_565(title_480))

        sc_rgb, sc_a4 = pack_rgba_to_565_a4(sc_fw)
        write_u16_array(f, "kStackChanRgb", sc_rgb)
        write_u8_array(f, "kStackChanA4", sc_a4)

        for idx, (name, ic) in enumerate(fw_icons):
            ic_rgb, ic_a4 = pack_rgba_to_565_a4(ic)
            write_u16_array(f, f"kIconRgb_{idx}", ic_rgb)
            write_u8_array(f, f"kIconA4_{idx}", ic_a4)

        f.write(f"const Rgb565Image g_arena_bg = {{ {BG_SIZE[0]}, {BG_SIZE[1]}, kArenaBgPx }};\n")
        f.write(f"const Rgb565Image g_title_bg = {{ {BG_SIZE[0]}, {BG_SIZE[1]}, kTitleBgPx }};\n")
        f.write(f"const AlphaSprite g_stackchan_sprite = {{ {STACKCHAN_SIZE[0]}, {STACKCHAN_SIZE[1]}, kStackChanRgb, kStackChanA4 }};\n\n")
        f.write("const AlphaSprite g_cozy_icons[kCozyIconCount] = {\n")
        for idx, (name, _) in enumerate(fw_icons):
            f.write(f"    {{ {ICON_SIZE[0]}, {ICON_SIZE[1]}, kIconRgb_{idx}, kIconA4_{idx} }}, // {name}\n")
        f.write("};\n")

    print(f"Generated {OUT_HPP} & {OUT_CPP} (~{total_bytes / 1024.0:.1f} KiB total in Flash)")


if __name__ == "__main__":
    main()
