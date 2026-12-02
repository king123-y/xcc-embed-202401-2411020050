/**
  ******************************************************************************
  * @file    bsp_smg.h
  * @brief   6 位共阳数码管（74HC573 x2 挂在 FSMC 数据总线上）
  ******************************************************************************
  * 锁存方式见 main.h 中 SMG_LATCH_ADDR 的说明：
  *   FSMC 写周期把 16 位数据送到 D0..D15，A0 在周期末尾产生下降沿，
  *   同时锁存「段码（低字节）」与「位选（高字节）」。
  ******************************************************************************
  */
#ifndef __BSP_SMG_H
#define __BSP_SMG_H

#include "main.h"

#define SMG_DIGITS  6U

void SMG_Init(void);
void SMG_SetTime(uint8_t hour, uint8_t minute, uint8_t second);
void SMG_SetMask(uint8_t blink_group_mask, uint8_t blank_all);
void SMG_ScanISR(void);

#endif /* __BSP_SMG_H */
