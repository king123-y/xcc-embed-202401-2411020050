/**
  ******************************************************************************
  * @file    clk.h
  * @brief   TIM6 驱动的软件日历时钟（无 RTC，复位回初值，日期不自动跨日）
  ******************************************************************************
  */
#ifndef __CLK_H
#define __CLK_H

#include "main.h"

typedef struct {
    uint16_t year;      /* 2000..2099 */
    uint8_t  month;     /* 1..12 */
    uint8_t  day;       /* 1..31 */
    uint8_t  hour;      /* 0..23 */
    uint8_t  minute;    /* 0..59 */
    uint8_t  second;    /* 0..59 */
    uint8_t  weekday;   /* 1..7，1 = 周一 */
} clk_time_t;

void CLK_Init(void);
void CLK_Tick1s(void);
void CLK_Get(clk_time_t *out);
int  CLK_Set(const clk_time_t *in);          /* 返回 0 成功，负数为拒绝原因码 */
uint8_t CLK_IsSet(void);
void CLK_Adjust(uint8_t field, int8_t delta); /* field: 0=时 1=分 2=秒 */
uint8_t CLK_DayWrapPending(void);              /* 是否已跨过日界（日期未自动 +1） */
uint8_t CLK_DaysInMonth(uint16_t year, uint8_t month);
uint8_t CLK_Weekday(uint16_t year, uint8_t month, uint8_t day);

#endif /* __CLK_H */
