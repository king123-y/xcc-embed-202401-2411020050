/**
  ******************************************************************************
  * @file    bsp_lcd.c
  * @brief   ILI9341 320x240 驱动（16 位 8080 并口，FSMC NE4）
  *
  * 硬件连接（原理图 LCD1）：
  *   CS   = FSMC_NE4 (PG12)      RS = FSMC_A6 (PF12)
  *   WR   = FSMC_NWE (PD5)       RD = FSMC_NOE (PD4)
  *   D0..D15 = FSMC_D0..D15
  *   BLK  = PG10 经 PNP(Q7) 驱动，低电平点亮
  *   16 位模式下 FSMC_A6 对应 HADDR[7]，所以 RAM 地址 = 基址 + 0x80
  ******************************************************************************
  */
#include "bsp_lcd.h"

#define LCD_REG_WR(t)   do { *(volatile uint16_t *)LCD_REG_ADDR = (uint16_t)(t); } while (0)
#define LCD_DAT_WR(t)   do { *(volatile uint16_t *)LCD_RAM_ADDR = (uint16_t)(t); } while (0)

static void LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    LCD_REG_WR(0x2A);
    LCD_DAT_WR((uint16_t)(x0 >> 8)); LCD_DAT_WR((uint16_t)(x0 & 0xFF));
    LCD_DAT_WR((uint16_t)(x1 >> 8)); LCD_DAT_WR((uint16_t)(x1 & 0xFF));

    LCD_REG_WR(0x2B);
    LCD_DAT_WR((uint16_t)(y0 >> 8)); LCD_DAT_WR((uint16_t)(y0 & 0xFF));
    LCD_DAT_WR((uint16_t)(y1 >> 8)); LCD_DAT_WR((uint16_t)(y1 & 0xFF));

    LCD_REG_WR(0x2C);
}

void LCD_Backlight(uint8_t on)
{
    /* 本板背光由 NE3 回路控制：NE3 空闲为高 -> Q7(PNP) 截止 -> BLK 被 R60 拉低
       -> 背光常亮（实板已确认）。PG10 已交给 FSMC_NE3，不能再当 GPIO 用，
       所以这里保留接口但不再操作引脚。 */
    (void)on;
}

void LCD_Init(void)
{
    /* 该 2.8" 面板（240x320）在实验六里已调通，这里沿用同一组厂商参数。
       关键：MADCTL = 0x68（MX|MV|BGR）才是横屏 320x240；
       写成 0x48 只是 MX|BGR，没有 MV -> 仍是 240 列，右边会被切掉。 */
    LCD_REG_WR(0x01);                 /* SWRESET */
    HAL_Delay(120);

    LCD_REG_WR(0xCF); LCD_DAT_WR(0x00); LCD_DAT_WR(0xC1); LCD_DAT_WR(0x30);
    LCD_REG_WR(0xED); LCD_DAT_WR(0x64); LCD_DAT_WR(0x03); LCD_DAT_WR(0x12); LCD_DAT_WR(0x81);
    LCD_REG_WR(0xE8); LCD_DAT_WR(0x85); LCD_DAT_WR(0x10); LCD_DAT_WR(0x7A);
    LCD_REG_WR(0xCB); LCD_DAT_WR(0x39); LCD_DAT_WR(0x2C); LCD_DAT_WR(0x00);
                      LCD_DAT_WR(0x34); LCD_DAT_WR(0x02);
    LCD_REG_WR(0xF7); LCD_DAT_WR(0x20);
    LCD_REG_WR(0xEA); LCD_DAT_WR(0x00); LCD_DAT_WR(0x00);
    LCD_REG_WR(0xC0); LCD_DAT_WR(0x1B);
    LCD_REG_WR(0xC1); LCD_DAT_WR(0x01);
    LCD_REG_WR(0xC5); LCD_DAT_WR(0x30); LCD_DAT_WR(0x30);
    LCD_REG_WR(0xC7); LCD_DAT_WR(0xB7);

    LCD_REG_WR(0x36); LCD_DAT_WR(0x68);   /* MADCTL: MX|MV|BGR -> 横屏 320x240 */
    LCD_REG_WR(0x3A); LCD_DAT_WR(0x55);   /* RGB565 */

    LCD_REG_WR(0xB1); LCD_DAT_WR(0x00); LCD_DAT_WR(0x1A);
    LCD_REG_WR(0xB6); LCD_DAT_WR(0x0A); LCD_DAT_WR(0xA2);
    LCD_REG_WR(0xF2); LCD_DAT_WR(0x00);
    LCD_REG_WR(0x26); LCD_DAT_WR(0x01);

    LCD_REG_WR(0xE0);
    LCD_DAT_WR(0x0F); LCD_DAT_WR(0x2A); LCD_DAT_WR(0x28); LCD_DAT_WR(0x08);
    LCD_DAT_WR(0x0E); LCD_DAT_WR(0x08); LCD_DAT_WR(0x54); LCD_DAT_WR(0xA9);
    LCD_DAT_WR(0x43); LCD_DAT_WR(0x0A); LCD_DAT_WR(0x0F); LCD_DAT_WR(0x00);
    LCD_DAT_WR(0x00); LCD_DAT_WR(0x00); LCD_DAT_WR(0x00);

    LCD_REG_WR(0xE1);
    LCD_DAT_WR(0x00); LCD_DAT_WR(0x15); LCD_DAT_WR(0x17); LCD_DAT_WR(0x07);
    LCD_DAT_WR(0x11); LCD_DAT_WR(0x06); LCD_DAT_WR(0x2B); LCD_DAT_WR(0x56);
    LCD_DAT_WR(0x3C); LCD_DAT_WR(0x05); LCD_DAT_WR(0x10); LCD_DAT_WR(0x0F);
    LCD_DAT_WR(0x3F); LCD_DAT_WR(0x3F); LCD_DAT_WR(0x0F);

    LCD_REG_WR(0x11);                 /* SLPOUT */
    HAL_Delay(120);
    LCD_REG_WR(0x29);                 /* DISPON */
    HAL_Delay(20);

    LCD_Clear(COLOR_BG);
}

void LCD_Fill(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    uint32_t n;

    if (x0 > x1) { uint16_t t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { uint16_t t = y0; y0 = y1; y1 = t; }
    if (x1 >= LCD_W) { x1 = LCD_W - 1; }
    if (y1 >= LCD_H) { y1 = LCD_H - 1; }

    LCD_SetWindow(x0, y0, x1, y1);
    n = (uint32_t)(x1 - x0 + 1) * (uint32_t)(y1 - y0 + 1);
    while (n--) {
        LCD_DAT_WR(color);
    }
}

void LCD_Clear(uint16_t color)
{
    LCD_Fill(0, 0, LCD_W - 1, LCD_H - 1, color);
}

void LCD_DrawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= LCD_W || y >= LCD_H) {
        return;
    }
    LCD_SetWindow(x, y, x, y);
    LCD_DAT_WR(color);
}

void LCD_HLine(uint16_t x, uint16_t y, uint16_t len, uint16_t color)
{
    if (len == 0U || y >= LCD_H) {
        return;
    }
    if (x >= LCD_W) {
        return;
    }
    if ((uint32_t)x + len > LCD_W) {
        len = (uint16_t)(LCD_W - x);
    }
    LCD_Fill(x, y, (uint16_t)(x + len - 1U), y, color);
}

void LCD_VLine(uint16_t x, uint16_t y, uint16_t len, uint16_t color)
{
    if (len == 0U || x >= LCD_W) {
        return;
    }
    if (y >= LCD_H) {
        return;
    }
    if ((uint32_t)y + len > LCD_H) {
        len = (uint16_t)(LCD_H - y);
    }
    LCD_Fill(x, y, x, (uint16_t)(y + len - 1U), color);
}

void LCD_Frame(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    LCD_HLine(x0, y0, (uint16_t)(x1 - x0 + 1U), color);
    LCD_HLine(x0, y1, (uint16_t)(x1 - x0 + 1U), color);
    LCD_VLine(x0, y0, (uint16_t)(y1 - y0 + 1U), color);
    LCD_VLine(x1, y0, (uint16_t)(y1 - y0 + 1U), color);
}

/* 画一个 8x16（scale 倍）字符，背景一并填充，避免撕裂 */
void LCD_Char(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg, uint8_t scale)
{
    const uint8_t *glyph;
    uint16_t w, h, i, j;
    uint8_t code = (uint8_t)ch;

    if (code < 32U || code > 126U) {
        code = (uint8_t)'?';
    }
    if (scale == 0U) {
        scale = 1U;
    }
    glyph = Font8x16[code - 32];

    w = (uint16_t)(8U * scale);
    h = (uint16_t)(16U * scale);
    if ((uint32_t)x + w > LCD_W || (uint32_t)y + h > LCD_H) {
        return;
    }

    LCD_SetWindow(x, y, (uint16_t)(x + w - 1U), (uint16_t)(y + h - 1U));
    for (i = 0; i < 16U; i++) {
        uint8_t bits = glyph[i];
        uint8_t r;
        for (r = 0; r < scale; r++) {          /* 源行按 scale 纵向重复 */
            for (j = 0; j < 8U; j++) {
                uint16_t color = ((bits >> (7U - j)) & 0x01U) ? fg : bg;
                uint8_t k;
                for (k = 0; k < scale; k++) {  /* 横向重复 */
                    LCD_DAT_WR(color);
                }
            }
        }
    }
}

void LCD_Text(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t scale)
{
    while (*s) {
        LCD_Char(x, y, *s, fg, bg, scale);
        x = (uint16_t)(x + 8U * scale);
        s++;
    }
}

void LCD_Char16(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg)
{
    const uint8_t *glyph;
    uint16_t i, j;
    uint8_t code = (uint8_t)ch;

    if (code < 32U || code > 126U) {
        code = (uint8_t)'?';
    }
    if ((uint32_t)x + 16U > LCD_W || (uint32_t)y + 32U > LCD_H) {
        return;
    }
    glyph = Font16x32[code - 32];

    LCD_SetWindow(x, y, (uint16_t)(x + 15U), (uint16_t)(y + 31U));
    for (i = 0; i < 32U; i++) {
        for (j = 0; j < 16U; j++) {
            uint8_t b = glyph[i * 2U + (j / 8U)];
            LCD_DAT_WR(((b >> (7U - (j % 8U))) & 0x01U) ? fg : bg);
        }
    }
}

void LCD_Text16(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg)
{
    while (*s) {
        LCD_Char16(x, y, *s, fg, bg);
        x = (uint16_t)(x + 16U);
        s++;
    }
}
