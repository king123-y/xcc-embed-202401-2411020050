/**
  ******************************************************************************
  * @file    clk.c
  * @brief   软件时钟：TIM6 每 1 s 调一次 CLK_Tick1s()
  *
  * 实验要求（功能边界）：基础版不使用 RTC；复位恢复初值，日期不自动跨日，
  * 断电不保持。因此这里只让「时分秒」自然进位，跨过 23:59:59 后回到
  * 00:00:00 而日期保持不变，并且在日界处置「需要重新校时」标志。
  ******************************************************************************
  */
#include "clk.h"

static clk_time_t s_now;
static volatile uint8_t s_set_flag;   /* 上电/复位后是否已被校时 */
static volatile uint8_t s_day_wrap;

static const uint8_t DAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

uint8_t CLK_DaysInMonth(uint16_t year, uint8_t month)
{
    if (month < 1U || month > 12U) {
        return 0U;
    }
    if (month == 2U) {
        uint8_t leap = (uint8_t)(((year % 4U) == 0U && (year % 100U) != 0U) || ((year % 400U) == 0U));
        return (uint8_t)(28U + leap);
    }
    return DAYS[month - 1U];
}

/* 0 = Sunday .. 6 = Saturday（Sakamoto） */
static uint8_t sakamoto(uint16_t y, uint8_t m, uint8_t d)
{
    static const uint8_t t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3U) {
        y -= 1U;
    }
    return (uint8_t)((y + y / 4U - y / 100U + y / 400U + t[m - 1U] + d) % 7U);
}

/* 返回 1..7（周一 = 1） */
uint8_t CLK_Weekday(uint16_t year, uint8_t month, uint8_t day)
{
    uint8_t w = sakamoto(year, month, day);   /* 0=周日 */
    return (uint8_t)((w == 0U) ? 7U : w);
}

void CLK_Init(void)
{
    /* 复位初值：固定一个合法但明显未校时的时刻（2026-01-01 00:00:00） */
    s_now.year = 2026U;
    s_now.month = 1U;
    s_now.day = 1U;
    s_now.hour = 0U;
    s_now.minute = 0U;
    s_now.second = 0U;
    s_now.weekday = CLK_Weekday(s_now.year, s_now.month, s_now.day);
    s_set_flag = 0U;
    s_day_wrap = 0U;
}

void CLK_Get(clk_time_t *out)
{
    if (out == NULL) {
        return;
    }
    *out = s_now;
}

int CLK_Set(const clk_time_t *in)
{
    uint8_t dim;

    if (in == NULL) {
        return -1;
    }
    if (in->year < 2000U || in->year > 2099U) {
        return -1;                       /* 年份越界 */
    }
    if (in->month < 1U || in->month > 12U) {
        return -2;
    }
    dim = CLK_DaysInMonth(in->year, in->month);
    if (in->day < 1U || in->day > dim) {
        return -3;                       /* 日期不存在（含闰年判断） */
    }
    if (in->hour > 23U || in->minute > 59U || in->second > 59U) {
        return -4;
    }

    s_now.year = in->year;
    s_now.month = in->month;
    s_now.day = in->day;
    s_now.hour = in->hour;
    s_now.minute = in->minute;
    s_now.second = in->second;
    s_now.weekday = CLK_Weekday(in->year, in->month, in->day);
    s_set_flag = 1U;
    s_day_wrap = 0U;
    return 0;
}

uint8_t CLK_IsSet(void)
{
    return s_set_flag;
}

void CLK_Adjust(uint8_t field, int8_t delta)
{
    if (field == 0U) {
        int h = (int)s_now.hour + delta;
        while (h < 0) { h += 24; }
        s_now.hour = (uint8_t)(h % 24);
    } else if (field == 1U) {
        int m = (int)s_now.minute + delta;
        while (m < 0) { m += 60; }
        s_now.minute = (uint8_t)(m % 60);
    } else {
        int s = (int)s_now.second + delta;
        while (s < 0) { s += 60; }
        s_now.second = (uint8_t)(s % 60);
    }
}

void CLK_Tick1s(void)
{
    s_now.second++;
    if (s_now.second >= 60U) {
        s_now.second = 0U;
        s_now.minute++;
        if (s_now.minute >= 60U) {
            s_now.minute = 0U;
            s_now.hour++;
            if (s_now.hour >= 24U) {
                s_now.hour = 0U;
                s_day_wrap = 1U;   /* 只置标志，日期不自动跨日 */
            }
        }
    }
}

uint8_t CLK_DayWrapPending(void)
{
    return s_day_wrap;
}
