/**
  ******************************************************************************
  * @file    proto.h
  * @brief   USART1 统一文本协议（ENV / ACK / ERR / TIME / BOOT）
  ******************************************************************************
  * 全部为 ASCII，行结束符 "\r\n"，字段用逗号分隔。
  *
  *   板 -> 电脑
  *     ENV,<seq>,<t_x10>,<h_x10>,<OK|ERR|STALE>,<uptime_ms>
  *     ACK,<cmd>,<OK|ERR>,<detail>
  *     ERR,<code>,<detail>
  *     BOOT,<fw>,<ver>                     上电/复位后主动上报一次
  *
  *   电脑 -> 板
  *     TIME,<YYYYMMDDhhmmss>               14 位数字
  *     0xFF x N                            重新同步（清空半行，探测组包边界）
  *
  * 为什么不能沿用旧版「7 字节二进制 + 7 字节递增 ACK」：
  *   1) 旧 ACK 没有任何帧头/帧尾，与周期上报的 ENV 文本混在同一条流里
  *      无法切分，只要丢一个字节，后面的「递增」校验就永久错位；
  *   2) 旧 ACK 只能证明「收到了 7 个字节」，不能证明「这次校时用的是
  *      哪一个具体日期时间」，也无法携带拒绝原因；
  *   3) 文本帧自带分隔符，逐行解析天然可重同步，且人能直接看懂。
  ******************************************************************************
  */
#ifndef __PROTO_H
#define __PROTO_H

#include "main.h"

#define PROTO_LINE_MAX  96U

void PROTO_Init(void);
void PROTO_RxISR(uint8_t byte);          /* UART 接收中断里调用 */
void PROTO_Poll(void);                   /* 主循环里调用，解析完整行 */

void PROTO_SendEnv(uint32_t seq, int16_t t10, int16_t h10,
                   const char *status, uint32_t uptime_ms);
void PROTO_SendAck(const char *cmd, const char *result, const char *detail);
void PROTO_SendErr(const char *code, const char *detail);
void PROTO_SendBoot(void);

uint32_t PROTO_RxTotal(void);

#endif /* __PROTO_H */
