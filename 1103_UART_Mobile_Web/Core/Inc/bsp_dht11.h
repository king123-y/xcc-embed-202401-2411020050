/**
  ******************************************************************************
  * @file    bsp_dht11.h
  * @brief   DHT11 单总线驱动（PC13 + EXTI + DWT 周期计数测宽）
  ******************************************************************************
  */
#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

#include "main.h"

typedef enum {
    DHT_OK = 0,
    DHT_ERR_NO_RESPONSE = 1,
    DHT_ERR_TIMEOUT = 2,
    DHT_ERR_CHECKSUM = 3,
    DHT_ERR_BUSY = 4
} dht_status_t;

void DHT11_Init(void);

/* 阻塞式完成一次采样：拉低 18 ms -> 释放 -> 等 40 bit（约 5 ms 内结束）。
 * 返回 DHT_OK 时 t10 / h10 为放大 10 倍的温度/湿度。 */
dht_status_t DHT11_Read(int16_t *t10, int16_t *h10);

/* 由 EXTI15_10 中断调用 */
void DHT11_EdgeISR(void);

#endif /* __BSP_DHT11_H */
