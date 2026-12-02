/**
  ******************************************************************************
  * @file    bsp_key.c
  * @brief   3x4 矩阵按键扫描 + 20 ms 消抖
  *
  * 硬件：行 PE4/PE5/PE6（推挽输出，逐行拉低），列 PE0..PE3（上拉输入）。
  * 注意：PE0/PE1 在 FSMC 里是 NBL0/NBL1，本工程不使用字节使能，
  *       因此这两脚不配置成 FSMC 复用，直接当普通上拉输入用。
  ******************************************************************************
  */
#include "bsp_key.h"

typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
} key_pin_t;

static const key_pin_t ROW[3] = {
    { KEY_ROW1_GPIO_Port, KEY_ROW1_Pin },
    { KEY_ROW2_GPIO_Port, KEY_ROW2_Pin },
    { KEY_ROW3_GPIO_Port, KEY_ROW3_Pin }
};

static const key_pin_t COL[4] = {
    { KEY_COL1_GPIO_Port, KEY_COL1_Pin },
    { KEY_COL2_GPIO_Port, KEY_COL2_Pin },
    { KEY_COL3_GPIO_Port, KEY_COL3_Pin },
    { KEY_COL4_GPIO_Port, KEY_COL4_Pin }
};

static uint8_t  s_raw_last;
static uint8_t  s_stable;
static uint32_t s_change_tick;
static uint32_t s_scan_tick;

static void row_release_all(void)
{
    GPIO_InitTypeDef g = {0};
    uint8_t i;

    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    for (i = 0; i < 3U; i++) {
        g.Pin = ROW[i].pin;
        HAL_GPIO_Init(ROW[i].port, &g);
    }
}

static uint8_t scan_matrix(void)
{
    uint8_t r, c;
    uint8_t code = KEY_NONE;
    GPIO_InitTypeDef g = {0};

    for (r = 0; r < 3U; r++) {
        row_release_all();

        g.Pin = ROW[r].pin;
        g.Mode = GPIO_MODE_OUTPUT_PP;
        g.Pull = GPIO_NOPULL;
        g.Speed = GPIO_SPEED_FREQ_LOW;
        HAL_GPIO_Init(ROW[r].port, &g);
        HAL_GPIO_WritePin(ROW[r].port, ROW[r].pin, GPIO_PIN_RESET);

        /* 等列线稳定（约几十微秒足够，矩阵无电容补偿需求） */
        for (volatile uint32_t d = 0; d < 400U; d++) {
            __NOP();
        }

        for (c = 0; c < 4U; c++) {
            if (HAL_GPIO_ReadPin(COL[c].port, COL[c].pin) == GPIO_PIN_RESET) {
                code = (uint8_t)(r * 4U + c + 1U);
            }
        }

        HAL_GPIO_WritePin(ROW[r].port, ROW[r].pin, GPIO_PIN_SET);
    }

    row_release_all();
    return code;
}

void KEY_Init(void)
{
    GPIO_InitTypeDef g = {0};
    uint8_t i;

    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    for (i = 0; i < 4U; i++) {
        g.Pin = COL[i].pin;
        HAL_GPIO_Init(COL[i].port, &g);
    }
    row_release_all();

    s_raw_last = KEY_NONE;
    s_stable = KEY_NONE;
    s_change_tick = HAL_GetTick();
    s_scan_tick = HAL_GetTick();
}

uint8_t KEY_Scan(void)
{
    uint32_t now = HAL_GetTick();
    uint8_t raw;
    uint8_t event = KEY_NONE;

    if ((now - s_scan_tick) < 5U) {
        return KEY_NONE;
    }
    s_scan_tick = now;

    raw = scan_matrix();

    if (raw != s_raw_last) {
        s_raw_last = raw;
        s_change_tick = now;
        return KEY_NONE;
    }

    if ((now - s_change_tick) < 20U) {
        return KEY_NONE;
    }

    if (raw != s_stable) {
        s_stable = raw;
        if (raw != KEY_NONE) {
            event = raw;
        }
    }

    return event;
}
