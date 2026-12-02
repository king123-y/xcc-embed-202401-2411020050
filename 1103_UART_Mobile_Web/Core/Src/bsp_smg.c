/**
  ******************************************************************************
  * @file    bsp_smg.c
  * @brief   6 位共阳数码管动态扫描（TIM7 1 kHz 中断里调用）
  *
  * 位序：DS1(左) .. DS6(右) = 时十、时个、分十、分个、秒十、秒个
  * 段码：bit0..bit6 = a..g，bit7 = dp；共阳 -> 段码低有效
  * 位选：D8..D13 -> DS_Bit1..DS_Bit6，经 PNP 驱动 -> 低有效
  ******************************************************************************
  */
#include "bsp_smg.h"

/* 共阳段码表（a..g,dp，1 = 点亮），使用时取反输出 */
static const uint8_t SEG_CA[10] = {
    0x3F, /* 0 */
    0x06, /* 1 */
    0x5B, /* 2 */
    0x4F, /* 3 */
    0x66, /* 4 */
    0x6D, /* 5 */
    0x7D, /* 6 */
    0x07, /* 7 */
    0x7F, /* 8 */
    0x6F  /* 9 */
};

static uint8_t s_digit[SMG_DIGITS];
static uint8_t s_blink_mask;   /* bit0: 时, bit1: 分, bit2: 秒，置 1 则该组闪烁 */
static uint8_t s_blank_all;

void SMG_Init(void)
{
    uint8_t i;
    for (i = 0; i < SMG_DIGITS; i++) {
        s_digit[i] = 0U;
    }
    s_blink_mask = 0U;
    s_blank_all = 0U;
    *(volatile uint16_t *)SMG_LATCH_ADDR = 0x3F00U;   /* 全灭 */
}

void SMG_SetTime(uint8_t hour, uint8_t minute, uint8_t second)
{
    s_digit[0] = (uint8_t)(hour / 10U);
    s_digit[1] = (uint8_t)(hour % 10U);
    s_digit[2] = (uint8_t)(minute / 10U);
    s_digit[3] = (uint8_t)(minute % 10U);
    s_digit[4] = (uint8_t)(second / 10U);
    s_digit[5] = (uint8_t)(second % 10U);
}

void SMG_SetMask(uint8_t blink_group_mask, uint8_t blank_all)
{
    s_blink_mask = (uint8_t)(blink_group_mask & 0x07U);
    s_blank_all = blank_all ? 1U : 0U;
}

void SMG_ScanISR(void)
{
    static uint8_t idx;
    uint16_t word;
    uint8_t d;
    uint8_t hi;

    d = s_digit[idx];

    /* 是否让这一位熄灭：整屏熄灭 / 该组处于闪烁的暗相 */
    if ((d > 9U) || s_blank_all ||
        ((s_blink_mask >> (idx / 2U)) & 0x01U)) {
        hi = 0x3FU;                     /* 6 位全关 */
        word = (uint16_t)((uint16_t)hi << 8);
    } else {
        uint8_t seg = (uint8_t)~SEG_CA[d];               /* 共阳：段码取反 */
        if ((idx == 1U) || (idx == 3U)) {
            seg = (uint8_t)(seg & 0x7FU);                 /* 第 2、4 位点小数点 -> HH.MM.SS */
        }
        hi = (uint8_t)(0x3FU & (uint8_t)~(uint8_t)(1U << idx));  /* 只开当前位 */
        word = (uint16_t)(((uint16_t)hi << 8) | seg);
    }

    *(volatile uint16_t *)SMG_LATCH_ADDR = word;

    idx++;
    if (idx >= SMG_DIGITS) {
        idx = 0U;
    }
}
