/**
  ******************************************************************************
  * @file    proto.c
  * @brief   USART1 文本协议实现
  ******************************************************************************
  */
#include "proto.h"
#include "app.h"
#include "clk.h"

#include <stdio.h>

extern UART_HandleTypeDef huart1;

static volatile char    s_line[PROTO_LINE_MAX];
static volatile uint8_t s_len;
static volatile uint8_t s_ready;
static char             s_work[PROTO_LINE_MAX];
static volatile uint32_t s_rx_total;

static void proto_tx(const char *buf, uint16_t len)
{
    (void)HAL_UART_Transmit(&huart1, (uint8_t *)buf, len, 100U);
}

static void proto_puts(const char *s)
{
    proto_tx(s, (uint16_t)strlen(s));
}

static void proto_u32(uint32_t v, char *out)
{
    char tmp[11];
    uint8_t i = 0U;
    uint8_t j = 0U;

    if (v == 0U) {
        out[0] = '0';
        out[1] = '\0';
        return;
    }
    while (v > 0U && i < 10U) {
        tmp[i++] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    while (i > 0U) {
        out[j++] = tmp[--i];
    }
    out[j] = '\0';
}

static void proto_i16(int16_t v, char *out)
{
    if (v < 0) {
        out[0] = '-';
        proto_u32((uint32_t)(-(int32_t)v), out + 1);
    } else {
        proto_u32((uint32_t)v, out);
    }
}

void PROTO_Init(void)
{
    s_len = 0U;
    s_ready = 0U;
    s_rx_total = 0U;
    USART1_StartRx();
}

void PROTO_RxISR(uint8_t byte)
{
    s_rx_total++;

    /* 0xFF 是上位机的重同步探测字节：直接丢弃并清空半行 */
    if (byte == 0xFFU || byte == 0x00U) {
        s_len = 0U;
        return;
    }
    if (byte == (uint8_t)'\r') {
        return;
    }
    if (byte == (uint8_t)'\n') {
        if (s_len > 0U && !s_ready) {
            s_line[s_len] = '\0';
            s_ready = 1U;
        }
        s_len = 0U;
        return;
    }
    if (s_len < (PROTO_LINE_MAX - 1U)) {
        s_line[s_len++] = (char)byte;
    } else {
        s_len = 0U;             /* 超长行：丢弃并等待下一个换行 */
    }
}

uint32_t PROTO_RxTotal(void)
{
    return s_rx_total;
}

/* ---------------- 发送 ---------------- */

void PROTO_SendEnv(uint32_t seq, int16_t t10, int16_t h10,
                   const char *status, uint32_t uptime_ms)
{
    char buf[80];
    char n1[12];
    char n2[12];
    char n3[12];

    proto_u32(seq, n1);
    proto_i16(t10, n2);
    proto_i16(h10, n3);

    (void)snprintf(buf, sizeof(buf), "ENV,%s,%s,%s,%s", n1, n2, n3,
                   (status != NULL) ? status : "ERR");
    proto_puts(buf);
    proto_u32(uptime_ms, n1);
    proto_puts(",");
    proto_puts(n1);
    proto_puts("\r\n");
}

void PROTO_SendAck(const char *cmd, const char *result, const char *detail)
{
    proto_puts("ACK,");
    proto_puts((cmd != NULL) ? cmd : "?");
    proto_puts(",");
    proto_puts((result != NULL) ? result : "ERR");
    if (detail != NULL && detail[0] != '\0') {
        proto_puts(",");
        proto_puts(detail);
    }
    proto_puts("\r\n");
}

void PROTO_SendErr(const char *code, const char *detail)
{
    proto_puts("ERR,");
    proto_puts((code != NULL) ? code : "UNKNOWN");
    proto_puts(",");
    proto_puts((detail != NULL) ? detail : "-");
    proto_puts("\r\n");
}

void PROTO_SendBoot(void)
{
    proto_puts("BOOT,SPARK_DHT11_WEB,1.0\r\n");
}

/* ---------------- 解析 ---------------- */

static uint8_t time_parse(const char *p, clk_time_t *out)
{
    uint32_t v = 0U;
    uint8_t i;

    /* 必须正好 14 位十进制数字 */
    for (i = 0U; i < 14U; i++) {
        if (p[i] < '0' || p[i] > '9') {
            return 1U;                      /* 格式错误 */
        }
    }
    if (p[14] != '\0') {
        return 1U;
    }

    v = 0U;
    for (i = 0U; i < 4U; i++) {
        v = v * 10U + (uint32_t)(p[i] - '0');
    }
    out->year = (uint16_t)v;

    v = 0U;
    for (i = 4U; i < 6U; i++) {
        v = v * 10U + (uint32_t)(p[i] - '0');
    }
    out->month = (uint8_t)v;

    v = 0U;
    for (i = 6U; i < 8U; i++) {
        v = v * 10U + (uint32_t)(p[i] - '0');
    }
    out->day = (uint8_t)v;

    v = 0U;
    for (i = 8U; i < 10U; i++) {
        v = v * 10U + (uint32_t)(p[i] - '0');
    }
    out->hour = (uint8_t)v;

    v = 0U;
    for (i = 10U; i < 12U; i++) {
        v = v * 10U + (uint32_t)(p[i] - '0');
    }
    out->minute = (uint8_t)v;

    v = 0U;
    for (i = 12U; i < 14U; i++) {
        v = v * 10U + (uint32_t)(p[i] - '0');
    }
    out->second = (uint8_t)v;
    out->weekday = 0U;

    return 0U;
}

static void handle_time(const char *payload)
{
    clk_time_t t;
    int rc;

    /* payload 必须同时带 '%' 之外的额外字符检查：长度在 time_parse 内判断 */
    if (time_parse(payload, &t) != 0U) {
        PROTO_SendAck("TIME", "ERR", "FORMAT");
        App_OnTimeSync(0U, -1);
        return;
    }

    rc = CLK_Set(&t);
    if (rc != 0) {
        PROTO_SendAck("TIME", "ERR", (rc == -3) ? "INVALID_DATE" :
                                       (rc == -1) ? "YEAR_RANGE" : "FIELD_RANGE");
        App_OnTimeSync(0U, rc);
        return;
    }

    {
        char detail[24];
        clk_time_t now;
        CLK_Get(&now);
        (void)snprintf(detail, sizeof(detail), "%04u-%02u-%02u %02u:%02u:%02u",
                       (unsigned)now.year, (unsigned)now.month, (unsigned)now.day,
                       (unsigned)now.hour, (unsigned)now.minute, (unsigned)now.second);
        PROTO_SendAck("TIME", "OK", detail);
        App_OnTimeSync(1U, 0);
    }
}

static void handle_line(char *line)
{
    if (strncmp(line, "TIME,", 5U) == 0) {
        handle_time(line + 5);
        return;
    }
    if (strncmp(line, "PING", 4U) == 0) {
        PROTO_SendAck("PING", "OK", "PONG");
        return;
    }
    /* 未知命令：明确回 ERR，便于上位机记录 */
    PROTO_SendErr("CMD_UNKNOWN", line);
}

void PROTO_Poll(void)
{
    uint8_t i;

    if (!s_ready) {
        return;
    }
    for (i = 0U; i < (PROTO_LINE_MAX - 1U); i++) {
        s_work[i] = s_line[i];
        if (s_line[i] == '\0') {
            break;
        }
    }
    s_work[PROTO_LINE_MAX - 1U] = '\0';
    s_ready = 0U;

    handle_line(s_work);
}
