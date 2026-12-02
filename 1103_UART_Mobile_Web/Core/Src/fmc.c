/**
  ******************************************************************************
  * @file    fmc.c
  * @brief   FSMC 初始化：NE4 = LCD（16 位），NE3 = 数码管锁存（16 位）
  *
  * NE3 只用于“把 16 位段码/位选写到 74HC573”，没有真正的存储器件：
  *   PG10 作为 FSMC_NE3 输出，写周期末尾的片选上升沿就是锁存沿。
  *   背光三极管 Q7 也挂在这条回路上，NE3 空闲高电平 -> 背光常亮。
  ******************************************************************************
  */
#include "main.h"

SRAM_HandleTypeDef hsram3;   /* NE3 : 数码管 */
SRAM_HandleTypeDef hsram4;   /* NE4 : LCD     */

void MX_FSMC_Init(void)
{
    FSMC_NORSRAM_TimingTypeDef Timing = {0};

    /* ---------------- NE3：数码管 ---------------- */
    hsram3.Instance = FSMC_NORSRAM_DEVICE;
    hsram3.Extended = FSMC_NORSRAM_EXTENDED_DEVICE;
    hsram3.Init.NSBank = FSMC_NORSRAM_BANK3;              /* 0x68000000 */
    hsram3.Init.DataAddressMux = FSMC_DATA_ADDRESS_MUX_DISABLE;
    hsram3.Init.MemoryType = FSMC_MEMORY_TYPE_SRAM;
    hsram3.Init.MemoryDataWidth = FSMC_NORSRAM_MEM_BUS_WIDTH_16;
    hsram3.Init.BurstAccessMode = FSMC_BURST_ACCESS_MODE_DISABLE;
    hsram3.Init.WaitSignalPolarity = FSMC_WAIT_SIGNAL_POLARITY_LOW;
    hsram3.Init.WrapMode = FSMC_WRAP_MODE_DISABLE;
    hsram3.Init.WaitSignalActive = FSMC_WAIT_TIMING_BEFORE_WS;
    hsram3.Init.WriteOperation = FSMC_WRITE_OPERATION_ENABLE;
    hsram3.Init.WaitSignal = FSMC_WAIT_SIGNAL_DISABLE;
    hsram3.Init.ExtendedMode = FSMC_EXTENDED_MODE_DISABLE;
    hsram3.Init.AsynchronousWait = FSMC_ASYNCHRONOUS_WAIT_DISABLE;
    hsram3.Init.WriteBurst = FSMC_WRITE_BURST_DISABLE;

    Timing.AddressSetupTime = 0;
    Timing.AddressHoldTime = 2;
    Timing.DataSetupTime = 15;
    Timing.BusTurnAroundDuration = 0;
    Timing.CLKDivision = 2;
    Timing.DataLatency = 2;
    Timing.AccessMode = FSMC_ACCESS_MODE_A;

    if (HAL_SRAM_Init(&hsram3, &Timing, &Timing) != HAL_OK) {
        Error_Handler();
    }

    /* ---------------- NE4：LCD ---------------- */
    hsram4.Instance = FSMC_NORSRAM_DEVICE;
    hsram4.Extended = FSMC_NORSRAM_EXTENDED_DEVICE;
    hsram4.Init.NSBank = FSMC_NORSRAM_BANK4;              /* 0x6C000000 */
    hsram4.Init.DataAddressMux = FSMC_DATA_ADDRESS_MUX_DISABLE;
    hsram4.Init.MemoryType = FSMC_MEMORY_TYPE_SRAM;
    hsram4.Init.MemoryDataWidth = FSMC_NORSRAM_MEM_BUS_WIDTH_16;
    hsram4.Init.BurstAccessMode = FSMC_BURST_ACCESS_MODE_DISABLE;
    hsram4.Init.WaitSignalPolarity = FSMC_WAIT_SIGNAL_POLARITY_LOW;
    hsram4.Init.WrapMode = FSMC_WRAP_MODE_DISABLE;
    hsram4.Init.WaitSignalActive = FSMC_WAIT_TIMING_BEFORE_WS;
    hsram4.Init.WriteOperation = FSMC_WRITE_OPERATION_ENABLE;
    hsram4.Init.WaitSignal = FSMC_WAIT_SIGNAL_DISABLE;
    hsram4.Init.ExtendedMode = FSMC_EXTENDED_MODE_DISABLE;
    hsram4.Init.AsynchronousWait = FSMC_ASYNCHRONOUS_WAIT_DISABLE;
    hsram4.Init.WriteBurst = FSMC_WRITE_BURST_DISABLE;

    /* 168 MHz 下 3 + 15 拍 ≈ 107 ns，ILI9341 写周期要求 ≥ 66 ns */
    Timing.AddressSetupTime = 3;
    Timing.AddressHoldTime = 2;
    Timing.DataSetupTime = 15;
    Timing.BusTurnAroundDuration = 0;
    Timing.CLKDivision = 2;
    Timing.DataLatency = 2;
    Timing.AccessMode = FSMC_ACCESS_MODE_A;

    if (HAL_SRAM_Init(&hsram4, &Timing, &Timing) != HAL_OK) {
        Error_Handler();
    }
}

void HAL_SRAM_MspInit(SRAM_HandleTypeDef *hsram)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    if (hsram->Instance != FSMC_NORSRAM_DEVICE) {
        return;
    }

    __HAL_RCC_FSMC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();

    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF12_FSMC;

    /* D0/D1/D2/D3/D13/D14/D15 */
    GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_8 |
                          GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* NOE / NWE */
    GPIO_InitStruct.Pin = GPIO_PIN_4 | GPIO_PIN_5;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* D4..D12 */
    GPIO_InitStruct.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
                          GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
                          GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

    /* A6 -> LCD 的 RS */
    GPIO_InitStruct.Pin = GPIO_PIN_12;
    HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);

    /* NE3(PG10) -> 数码管锁存 + 背光；NE4(PG12) -> LCD 片选 */
    GPIO_InitStruct.Pin = GPIO_PIN_10 | GPIO_PIN_12;
    HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);
}
