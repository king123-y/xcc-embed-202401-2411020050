/**
  ******************************************************************************
  * @file    bsp_key.h
  * @brief   3x4 矩阵按键（行 PE4/PE5/PE6，列 PE0..PE3）
  ******************************************************************************
  */
#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "main.h"

/* 键值：1..12 对应 K1..K12（行 1..3 × 列 1..4） */
#define KEY_NONE    0U
#define KEY_K1      1U
#define KEY_K2      2U
#define KEY_K3      3U
#define KEY_K4      4U
#define KEY_K5      5U
#define KEY_K6      6U
#define KEY_K7      7U
#define KEY_K8      8U
#define KEY_K9      9U
#define KEY_K10     10U
#define KEY_K11     11U
#define KEY_K12     12U

void KEY_Init(void);
/* 主循环里反复调用；返回 0 表示无新按键，返回 1..12 表示一次按下事件 */
uint8_t KEY_Scan(void);

#endif /* __BSP_KEY_H */
