/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.c
  * @brief   USART1 115200 8N1（PA9/PA10），接收中断逐字节喂给协议层
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "proto.h"

UART_HandleTypeDef huart1;

static uint8_t s_rx_byte;

void MX_USART1_UART_Init(void);

void MX_USART1_UART_Init(void)
{
    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200U;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK) {
        Error_Handler();
    }
}

/* 启动「逐字节中断接收」。接收缓冲是文件内静态变量，
   其它模块只能通过这个函数重新挂接收，不能直接碰 s_rx_byte。 */
void USART1_StartRx(void)
{
    (void)HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1U);
}

/* 收到 1 字节：交给协议层重组行，然后立刻重新挂接收 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        PROTO_RxISR(s_rx_byte);
        USART1_StartRx();
    }
}

/* 线上错误不要停机：清标志后重新挂接收，保证断线/噪声后能自恢复 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        __HAL_UART_CLEAR_OREFLAG(huart);
        __HAL_UART_CLEAR_NEFLAG(huart);
        __HAL_UART_CLEAR_FEFLAG(huart);
        __HAL_UART_CLEAR_PEFLAG(huart);
        USART1_StartRx();
    }
}
