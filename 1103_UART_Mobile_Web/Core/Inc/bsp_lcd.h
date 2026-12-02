/**
  ******************************************************************************
  * @file    bsp_lcd.h
  * @brief   ILI9341 320x240 16 位并口屏驱动（FSMC bank1 / NE4）
  ******************************************************************************
  */
#ifndef __BSP_LCD_H
#define __BSP_LCD_H

#include "main.h"

#define LCD_W   320U
#define LCD_H   240U

/* ---- RGB565 主题色（深色科技风） ---- */
#define COLOR_BG        0x0841U   /* 近黑深蓝底 */
#define COLOR_PANEL     0x10A2U   /* 面板底 */
#define COLOR_LINE      0x2945U   /* 分隔线 */
#define COLOR_TEXT      0xCE79U   /* 正文灰白 */
#define COLOR_DIM       0x632CU   /* 次要文字 */
#define COLOR_CYAN      0x07FFU   /* 主强调色 */
#define COLOR_TEAL      0x2FE6U   /* 青绿（温度） */
#define COLOR_BLUE      0x4D9FU   /* 蓝（湿度） */
#define COLOR_AMBER     0xFD20U   /* 警示 */
#define COLOR_RED       0xF800U   /* 故障 */
#define COLOR_GREEN     0x07E0U   /* 正常 */

/* 8x16 与 16x32 ASCII 点阵（Tools/gen_font.py 生成） */
extern const uint8_t Font8x16[95][16];
extern const uint8_t Font16x32[95][64];

void LCD_Init(void);
void LCD_Backlight(uint8_t on);

void LCD_Fill(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);
void LCD_Clear(uint16_t color);
void LCD_DrawPixel(uint16_t x, uint16_t y, uint16_t color);
void LCD_HLine(uint16_t x, uint16_t y, uint16_t len, uint16_t color);
void LCD_VLine(uint16_t x, uint16_t y, uint16_t len, uint16_t color);
void LCD_Frame(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);

void LCD_Char(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg, uint8_t scale);
void LCD_Text(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t scale);
void LCD_Char16(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg);
void LCD_Text16(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg);

#endif /* __BSP_LCD_H */
