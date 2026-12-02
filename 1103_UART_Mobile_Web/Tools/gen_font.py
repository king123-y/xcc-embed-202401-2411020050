#!/usr/bin/env python3
"""生成 LCD 点阵字库（8x16 与 16x32），输出 C 数组并画一张预览图。

用法：
    python Tools/gen_font.py
产物：
    Core/Src/bsp_lcd_font.c    （由 bsp_lcd.c 引用）
    Tools/font_preview.png     （人工核对用）
字体文件优先使用 Consolas；找不到就退回 DejaVuSansMono。
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT_C = os.path.join(ROOT, "Core", "Src", "bsp_lcd_font.c")
OUT_PNG = os.path.join(HERE, "font_preview.png")

FONT_CANDIDATES = [
    (r"C:\Windows\Fonts\consola.ttf", 13),
    (r"C:\Windows\Fonts\consolab.ttf", 13),
    (r"C:\Windows\Fonts\cour.ttf", 13),
]

CHAR_FIRST, CHAR_LAST = 32, 126
NCH = CHAR_LAST - CHAR_FIRST + 1


def load_font(size):
    for path, s in FONT_CANDIDATES:
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def render_cell(ch, w, h, pt, dy):
    img = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(img)
    font = load_font(pt)
    bbox = d.textbbox((0, 0), ch, font=font)
    tw = bbox[2] - bbox[0]
    x = max(0, (w - tw) // 2 - bbox[0])
    d.text((x, dy - bbox[1]), ch, font=font, fill=255)
    return img


def to_rows(img, w, h, threshold=110):
    rows = []
    px = img.load()
    for y in range(h):
        bits = []
        for x in range(w):
            bits.append(1 if px[x, y] >= threshold else 0)
        rows.append(bits)
    return rows


def pack(bits):
    v = 0
    for b in bits:
        v = (v << 1) | b
    return v


def build(w, h, pt, dy):
    glyphs = []
    for code in range(CHAR_FIRST, CHAR_LAST + 1):
        img = render_cell(chr(code), w, h, pt, dy)
        bits = to_rows(img, w, h)
        data = []
        for y in range(h):
            for bx in range(0, w, 8):
                data.append(pack(bits[y][bx:bx + 8]))
        glyphs.append(data)
    return glyphs


def emit(fname, glyphs, w, h, per_line=12):
    lines = [
        "/* 本文件由 Tools/gen_font.py 自动生成，勿手工修改。",
        " * 字符范围 0x20..0x7E，每字符 %d 列 %d 行，按行优先、每位一像素（MSB 在左）。" % (w, h),
        " */",
        '#include "bsp_lcd.h"',
        "",
        "const uint8_t %s[%d][%d] = {" % (fname, NCH, (h * w) // 8),
    ]
    for i, g in enumerate(glyphs):
        body = ",".join("0x%02X" % b for b in g)
        lines.append("    { %s },  /* 0x%02X '%s' */" % (body, CHAR_FIRST + i, chr(CHAR_FIRST + i).replace("\\", "\\\\")))
    lines.append("};")
    lines.append("")
    with open(OUT_C, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))


def preview(glyphs8, glyphs16):
    pad = 2
    cell8, cell16 = 8, 16
    cols = 32
    rows8 = (NCH + cols - 1) // cols
    W = cols * (cell8 + pad) + pad
    H = rows8 * (cell16 + pad) + pad
    img = Image.new("RGB", (W, H), (16, 24, 32))
    px = img.load()
    for i, g in enumerate(glyphs8):
        cx = pad + (i % cols) * (cell8 + pad)
        cy = pad + (i // cols) * (cell16 + pad)
        for y in range(cell16):
            for x in range(cell8):
                idx = y * (cell8 // 8) + (x // 8)
                bit = (g[idx] >> (7 - (x % 8))) & 1
                if bit:
                    px[cx + x, cy + y] = (120, 230, 190)
    img = img.resize((img.width * 2, img.height * 2), Image.NEAREST)
    img.save(OUT_PNG)
    print("preview ->", OUT_PNG)


def main():
    g8 = build(8, 16, 12, 2)
    g16 = build(16, 32, 26, 3)
    emit("Font8x16", g8, 8, 16)
    print("wrote", OUT_C)
    preview(g8, g16)
    # 16x32 字库存到独立文件，避免单文件过大
    data16 = os.path.join(ROOT, "Core", "Src", "bsp_lcd_font16.c")
    lines = [
        "/* 本文件由 Tools/gen_font.py 自动生成，勿手工修改。 */",
        '#include "bsp_lcd.h"',
        "",
        "const uint8_t Font16x32[%d][%d] = {" % (NCH, 64),
    ]
    for i, g in enumerate(g16):
        lines.append("    { %s },  /* 0x%02X */" % (",".join("0x%02X" % b for b in g), CHAR_FIRST + i))
    lines.append("};")
    lines.append("")
    with open(data16, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print("wrote", data16)


if __name__ == "__main__":
    main()
