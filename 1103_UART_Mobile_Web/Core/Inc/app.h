/**
  ******************************************************************************
  * @file    app.h
  * @brief   业务层：1 Hz 采样、LCD 显示、数码管、按键调时、ENV 上报
  ******************************************************************************
  */
#ifndef __APP_H
#define __APP_H

#include "main.h"

void App_Init(void);
void App_Task(void);
void App_Tick1Hz(void);                       /* TIM6 中断里置位 */
void App_OnTimeSync(uint8_t ok, int code);    /* 协议层校时结果回调 */

#endif /* __APP_H */
