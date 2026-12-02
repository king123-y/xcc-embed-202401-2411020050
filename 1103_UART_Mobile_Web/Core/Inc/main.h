/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.h
  * @brief   实验七：DHT11 采集 + LCD 显示 + USART1 文本协议 + 电脑 HTTP 网关
  *          目标芯片 STM32F407ZGT6（星火开发板，LQFP144）
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <string.h>

/* ==========================================================================
 * 引脚分配（全部来自 原理图.pdf，见 Docs/引脚表.md）
 * ========================================================================== */

/* LCD 背光：PG10 经 PNP(Q7) 驱动，低电平点亮（注意：不能配成 FSMC_NE3） */
#define LCD_BLK_Pin             GPIO_PIN_10
#define LCD_BLK_GPIO_Port       GPIOG

/* DHT11 单总线数据：PC13，4.7K 上拉 */
#define DHT11_Pin               GPIO_PIN_13
#define DHT11_GPIO_Port         GPIOC

/* 3x4 按键矩阵：行 PE4/PE5/PE6（输出），列 PE0/PE1/PE2/PE3（输入上拉） */
#define KEY_ROW1_Pin            GPIO_PIN_4
#define KEY_ROW1_GPIO_Port      GPIOE
#define KEY_ROW2_Pin            GPIO_PIN_5
#define KEY_ROW2_GPIO_Port      GPIOE
#define KEY_ROW3_Pin            GPIO_PIN_6
#define KEY_ROW3_GPIO_Port      GPIOE

#define KEY_COL1_Pin            GPIO_PIN_0
#define KEY_COL1_GPIO_Port      GPIOE
#define KEY_COL2_Pin            GPIO_PIN_1
#define KEY_COL2_GPIO_Port      GPIOE
#define KEY_COL3_Pin            GPIO_PIN_2
#define KEY_COL3_GPIO_Port      GPIOE
#define KEY_COL4_Pin            GPIO_PIN_3
#define KEY_COL4_GPIO_Port      GPIOE

/* 8 个 LED：PF1..PF7（PF0 被 FSMC_A0 占用，同时是数码管锁存沿） */
#define LED1_Pin                GPIO_PIN_1
#define LED1_GPIO_Port          GPIOF
#define LED2_Pin                GPIO_PIN_2
#define LED2_GPIO_Port          GPIOF
#define LED3_Pin                GPIO_PIN_3
#define LED3_GPIO_Port          GPIOF
#define LED4_Pin                GPIO_PIN_4
#define LED4_GPIO_Port          GPIOF
#define LED5_Pin                GPIO_PIN_5
#define LED5_GPIO_Port          GPIOF
#define LED6_Pin                GPIO_PIN_6
#define LED6_GPIO_Port          GPIOF
#define LED7_Pin                GPIO_PIN_7
#define LED7_GPIO_Port          GPIOF

/* ==========================================================================
 * 外部总线地址
 * ==========================================================================
 * LCD：FSMC bank1 / NE4（PG12），16 位，RS = FSMC_A6（PF12）
 *      16 位模式下 FSMC_A6 对应 HADDR[7]，故数据地址偏移 0x80
 * ========================================================================== */
#define LCD_BANK_BASE           ((uint32_t)0x6C000000U)
#define LCD_REG_ADDR            (LCD_BANK_BASE)
#define LCD_RAM_ADDR            (LCD_BANK_BASE + 0x80U)

/* 数码管：两片 74HC573 的数据输入直接挂在 FSMC_D0..D15 上，
 *         LE 接 FSMC_A0（PF0），OE 接地。
 *         写一个 16 位字到「任意 bank 的 A0=1 地址」即可在写周期末尾产生
 *         锁存沿。这里刻意选未接器件的伪 bank NE1(0x60000000)，
 *         避免锁存数据被 LCD 的 CS(NE4) 当成 ILI9341 命令收下。
 *         低字节 D0..D7  -> U4 -> Seg_a..Seg_dp（低有效）
 *         高字节 D8..D13 -> U5 -> DS_Bit1..DS_Bit6（低有效，PNP 位选）
 * ========================================================================== */
#define SMG_BANK_BASE           ((uint32_t)0x68000000U)
#define SMG_LATCH_ADDR          (SMG_BANK_BASE)

/* 为什么是 NE3（0x68000000），而不是 A0=1 的伪 bank：
 * 实板照片证明「实验六/UartDhtLab」固件把 16 位字写到 NE3、且数码管正常走字，
 * 说明两片 74HC573 的锁存沿由 NE3 片选（写周期末尾的上升沿）产生。
 * 因此这里的地址必须与它一致，PG10 也必须配成 FSMC_NE3（不是 GPIO 背光）。 */

/* 句柄 */
extern UART_HandleTypeDef huart1;
extern TIM_HandleTypeDef  htim6;
extern TIM_HandleTypeDef  htim7;

void Error_Handler(void);

/* usart.c 提供：重新挂上 USART1 的单字节中断接收 */
void USART1_StartRx(void);

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
