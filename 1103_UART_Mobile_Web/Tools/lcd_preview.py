#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""按 app.c 的坐标/配色画一张 LCD 版式预览（320x240），烧录前核对用。

用法： python Tools/lcd_preview.py
产物： Docs/lcd_preview.png
"""
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, "Docs", "lcd_preview.png")

W, H = 320, 240
WHITE = (255, 255, 255)
BLUE = (0x00, 0x00, 0xFF)      # 0x001F
GREEN = (0x00, 0xFF, 0x00)     # 0x07E0
RED = (0xFF, 0x00, 0x00)       # 0xF800

F8 = ImageFont.truetype(r"C:\Windows\Fonts\consola.ttf", 12)
F16 = ImageFont.truetype(r"C:\Windows\Fonts\consola.ttf", 26)


def center(d, y, text, font, cell_w, fill):
    x = max(0, (W - len(text) * cell_w) // 2)
    d.text((x, y), text, font=font, fill=fill)


def main():
    img = Image.new("RGB", (W, H), WHITE)
    d = ImageDraw.Draw(img)

    d.rectangle([0, 120, W - 1, H - 1], fill=BLUE)     # 下半屏蓝
    d.rectangle([80, 62, 239, 97], fill=GREEN)         # 时间绿条

    center(d, 22, "USART Clock + DHT11 Monitor", F8, 8, BLUE)
    d.text((96, 64), "09:41:44", font=F16, fill=RED)
    center(d, 98, "2026-11-28  THURSDAY", F8, 8, BLUE)

    d.text((16, 122), "Temp: 20.8 C", font=F8, fill=WHITE)
    d.text((16, 148), "Humi: 74.0 %RH", font=F8, fill=WHITE)
    d.text((16, 206), "DHT11: OK", font=F8, fill=WHITE)

    img.save(OUT)
    print(OUT, img.size)


if __name__ == "__main__":
    main()
