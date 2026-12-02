/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    gpio.c
  * @brief   GPIO 初始化（CubeMX 生成风格，用户代码放在 USER CODE 区）
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"

void MX_GPIO_Init(void);

void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* GPIO 端口时钟 */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();

    /* 背光：PG10 现在必须留给 FSMC_NE3（数码管锁存沿 + 背光常亮），
       不再作为普通 GPIO；这里只初始化 LED。 */
    HAL_GPIO_WritePin(GPIOF,
                      LED1_Pin | LED2_Pin | LED3_Pin | LED4_Pin |
                      LED5_Pin | LED6_Pin | LED7_Pin,
                      GPIO_PIN_SET);
    GPIO_InitStruct.Pin = LED1_Pin | LED2_Pin | LED3_Pin | LED4_Pin |
                          LED5_Pin | LED6_Pin | LED7_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);

    /* 按键与 DHT11 的引脚模式分别在 KEY_Init() / DHT11_Init() 里设置，
       因为它们在运行期需要在「输入」与「输出」之间切换。 */
}
