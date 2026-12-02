/**
  ******************************************************************************
  * @file    bsp_dht11.c
  * @brief   DHT11 单总线驱动
  *
  * 时序：主机拉低 >=18 ms -> 释放总线 -> DHT11 应答 80 us 低 + 80 us 高
  *       随后 40 bit：每 bit 50 us 低 + 高电平 26~28 us(0) / 70 us(1)
  * 测宽：EXTI 双边沿中断里读 DWT->CYCCNT（168 MHz），按 50 us 门限判 0/1。
  * 说明：DHT11 分辨率是 1 ℃ / 1 %RH，小数位恒为 0；协议仍按 ×10 传输，
  *       便于以后换 DHT22 时不改协议。
  ******************************************************************************
  */
#include "bsp_dht11.h"

#define CYCLES_PER_US      168U
#define DHT_ONE_THRESHOLD  (50U * CYCLES_PER_US)   /* >50us 判为 1 */
#define DHT_READ_TIMEOUT   12U                      /* ms */

static volatile uint8_t  s_active;
static volatile uint8_t  s_bit_idx;
static volatile uint8_t  s_rise_cnt;
static volatile uint32_t s_fall_cyc;
static volatile uint32_t s_rise_cyc;
static volatile uint8_t  s_bits[40];

static void pin_output_low(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = DHT11_Pin;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_GPIO_Port, &g);
    HAL_GPIO_WritePin(DHT11_GPIO_Port, DHT11_Pin, GPIO_PIN_RESET);
}

static void pin_input_exti(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = DHT11_Pin;
    g.Mode = GPIO_MODE_IT_RISING_FALLING;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_GPIO_Port, &g);
}

void DHT11_Init(void)
{
    /* 使能 DWT 周期计数器（Cortex-M4 内核自带，不占外设） */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    s_active = 0U;
    s_bit_idx = 0U;
    s_rise_cnt = 0U;

    /* EXTI 的端口映射在 SYSCFG 里，必须先开 SYSCFG 时钟，
       否则 EXTICR 写入无效，EXTI13 仍指向 PA13（HAL_GPIO_Init 不会替你开） */
    __HAL_RCC_SYSCFG_CLK_ENABLE();

    pin_input_exti();
    __HAL_GPIO_EXTI_CLEAR_IT(DHT11_Pin);

    /* 边沿捕获优先级最高：数码管扫描（1 kHz）与串口都不能把脉宽测量挤歪 */
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

void DHT11_EdgeISR(void)
{
    uint32_t now;
    uint32_t width;
    uint8_t  level;

    if (!s_active) {
        return;
    }

    now = DWT->CYCCNT;
    level = (HAL_GPIO_ReadPin(DHT11_GPIO_Port, DHT11_Pin) == GPIO_PIN_SET) ? 1U : 0U;

    if (level != 0U) {
        /* 上升沿：记下高电平起点 */
        s_rise_cyc = now;
        s_rise_cnt++;
        return;
    }

    /* 下降沿：高电平宽度 = now - s_rise_cyc
       第 1 个高电平是 80 us 应答（不是数据），从第 2 个开始才是 bit */
    if (s_rise_cnt >= 2U && s_bit_idx < 40U) {
        width = now - s_rise_cyc;
        s_bits[s_bit_idx] = (width > DHT_ONE_THRESHOLD) ? 1U : 0U;
        s_bit_idx++;
        if (s_bit_idx >= 40U) {
            s_active = 0U;
        }
    }
}

dht_status_t DHT11_Read(int16_t *t10, int16_t *h10)
{
    uint8_t raw[5];
    uint8_t i;
    uint8_t sum;
    uint32_t t0;

    if (t10 == NULL || h10 == NULL) {
        return DHT_ERR_BUSY;
    }

#ifdef DHT11_FAULT_INJECT
    /* 故障注入开关（仅供 T7 测试副本使用）：
       在 Keil 的 C/C++ → Define 里加 DHT11_FAULT_INJECT 重新编译，
       每次采样都会走「校验和错误」分支，用来验证「保留旧值 + 标错」，
       正式固件不要定义这个宏。 */
    return DHT_ERR_CHECKSUM;
#endif

    /* 1. 起始信号 */
    s_active = 0U;
    pin_output_low();
    HAL_Delay(20);

    /* 2. 释放总线，准备捕获 */
    s_bit_idx = 0U;
    s_rise_cnt = 0U;
    s_fall_cyc = DWT->CYCCNT;
    s_rise_cyc = s_fall_cyc;
    __HAL_GPIO_EXTI_CLEAR_IT(DHT11_Pin);
    pin_input_exti();
    s_active = 1U;

    /* 3. 等 40 bit 收完（最长约 5 ms） */
    t0 = HAL_GetTick();
    while (s_active && ((HAL_GetTick() - t0) < DHT_READ_TIMEOUT)) {
        /* 空等，采样在中断里完成 */
    }
    s_active = 0U;

    if (s_bit_idx < 40U) {
        return (s_rise_cnt == 0U) ? DHT_ERR_NO_RESPONSE : DHT_ERR_TIMEOUT;
    }

    /* 4. 组包 + 校验 */
    for (i = 0; i < 5U; i++) {
        raw[i] = 0U;
    }
    for (i = 0; i < 40U; i++) {
        raw[i / 8U] = (uint8_t)((raw[i / 8U] << 1) | s_bits[i]);
    }

    sum = (uint8_t)(raw[0] + raw[1] + raw[2] + raw[3]);
    if (sum != raw[4]) {
        return DHT_ERR_CHECKSUM;
    }

    *h10 = (int16_t)((uint16_t)raw[0] * 10U + raw[1]);
    *t10 = (int16_t)((uint16_t)raw[2] * 10U + raw[3]);

    return DHT_OK;
}
