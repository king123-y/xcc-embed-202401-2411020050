/**
  ******************************************************************************
  * @file    app.c
  * @brief   实验七业务层
  *
  * 正常运行时每秒做一次：
  *   软件时钟 +1 s -> 读一次 DHT11 -> 更新数码管 -> 刷新 LCD -> 发一帧 ENV
  * 传感器失败时：
  *   保留上一次有效读数，状态置 ERR / 超过 7 s 置 STALE，并补发一帧 ERR
  ******************************************************************************
  */
#include "app.h"
#include "bsp_lcd.h"
#include "bsp_smg.h"
#include "bsp_dht11.h"
#include "bsp_key.h"
#include "clk.h"
#include "proto.h"

#include <stdio.h>

#define STALE_MS  7000U

typedef struct {
    uint32_t seq;              /* 有效样本序号 */
    int16_t  t10;
    int16_t  h10;
    uint8_t  have_sample;      /* 是否已经有过一次有效读数 */
    uint8_t  sensor_ok;        /* 最近一次采样是否成功 */
    uint32_t last_ok_tick;     /* 最近一次有效样本的 tick */
    uint32_t fail_cnt;
    uint8_t  edit_mode;        /* 0=正常 1=调时 2=调分 */
    uint8_t  sync_ok;          /* 是否已成功校时 */
    char     sync_text[20];    /* 最近一次成功校时的时分秒 */
} app_state_t;

static app_state_t s_app;
static volatile uint8_t s_tick1s;
static uint32_t s_sec_cnt;

/* 配色直接取自实验六（UartDhtLab）源码，和参考照片一致：
   上半屏白底 + 蓝字标题，下半屏纯蓝底 + 白字，时间绿条 + 红字 */
#define LCD_WHITE   0xFFFFU
#define LCD_BLUE    0x001FU
#define LCD_GREEN   0x07E0U
#define LCD_RED     0xF800U

static const char *const WEEKDAY_NAME[7] = {
    "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY", "SUNDAY"
};

/* 8x16 居中输出 */
static void lcd_center(uint8_t y, const char *s, uint16_t fg, uint16_t bg)
{
    uint16_t w = (uint16_t)(strlen(s) * 8U);
    uint16_t x = (w >= LCD_W) ? 0U : (uint16_t)((LCD_W - w) / 2U);
    LCD_Text(x, y, s, fg, bg, 1);
}

/* 把一行 8x16 文本补空格到固定长度，冲掉上一帧更长的残留 */
static void pad_to(char *buf, size_t len)
{
    size_t n = strlen(buf);
    while (n < len) {
        buf[n++] = ' ';
    }
    buf[len] = '\0';
}

/* 固定版面：上白下蓝、标题、绿条（上电画一次） */
static void lcd_static(void)
{
    LCD_Fill(0, 0, (uint16_t)(LCD_W - 1U), 119U, LCD_WHITE);   /* 上半屏白 */
    LCD_Fill(0, 120, (uint16_t)(LCD_W - 1U), (uint16_t)(LCD_H - 1U), LCD_BLUE); /* 下半屏蓝 */
    lcd_center(24, "USART Clock + DHT11 Monitor", LCD_BLUE, LCD_WHITE);
    LCD_Fill(80, 62, 239, 97, LCD_GREEN);                      /* 时间绿条 160x36 */
}

/* 每秒只刷可变区域：时间 / 日期 / 温度 / 湿度 / 状态 */
static void lcd_update(void)
{
    char buf[40];
    clk_time_t now;
    size_t n;

    CLK_Get(&now);

    /* 时间：绿条内，红色 16x32 */
    (void)snprintf(buf, sizeof(buf), "%02u:%02u:%02u",
                   (unsigned)now.hour, (unsigned)now.minute,
                   (unsigned)now.second);
    LCD_Text16(96, 64, buf, LCD_RED, LCD_GREEN);

    /* 日期 + 星期：白底蓝字 */
    (void)snprintf(buf, sizeof(buf), "%04u-%02u-%02u  %s",
                   (unsigned)now.year, (unsigned)now.month, (unsigned)now.day,
                   WEEKDAY_NAME[(now.weekday >= 1U && now.weekday <= 7U)
                                ? (uint8_t)(now.weekday - 1U) : 0U]);
    pad_to(buf, 22U);
    lcd_center(100, buf, LCD_BLUE, LCD_WHITE);

    /* Temp: 20.8 C  —— 蓝底白字 */
    if (s_app.have_sample) {
        int32_t ta = (s_app.t10 < 0) ? -(int32_t)s_app.t10 : (int32_t)s_app.t10;
        (void)snprintf(buf, sizeof(buf), "Temp: %s%lu.%lu C",
                       (s_app.t10 < 0) ? "-" : "",
                       (unsigned long)(ta / 10), (unsigned long)(ta % 10));
    } else {
        (void)snprintf(buf, sizeof(buf), "Temp: --.- C");
    }
    pad_to(buf, 18U);
    LCD_Text(16, 124, buf, LCD_WHITE, LCD_BLUE, 1);

    /* Humi: 48.0 %RH */
    if (s_app.have_sample) {
        int32_t ha = (s_app.h10 < 0) ? -(int32_t)s_app.h10 : (int32_t)s_app.h10;
        (void)snprintf(buf, sizeof(buf), "Humi: %lu.%lu %%RH",
                       (unsigned long)(ha / 10), (unsigned long)(ha % 10));
    } else {
        (void)snprintf(buf, sizeof(buf), "Humi: --.- %%RH");
    }
    pad_to(buf, 18U);
    LCD_Text(16, 150, buf, LCD_WHITE, LCD_BLUE, 1);

    /* DHT11: OK / ERR / STALE */
    {
        const char *st = "WAIT";
        if (s_app.have_sample && s_app.sensor_ok) {
            st = "OK";
        } else if (s_app.fail_cnt > 0U) {
            uint32_t age = (HAL_GetTick() - s_app.last_ok_tick) / 1000U;
            st = (age > (STALE_MS / 1000U)) ? "STALE" : "ERR";
        }
        (void)snprintf(buf, sizeof(buf), "DHT11: %s", st);
        n = strlen(buf);
        while (n < 14U) {
            buf[n++] = ' ';
        }
        buf[14] = '\0';
        LCD_Text(16, 208, buf, LCD_WHITE, LCD_BLUE, 1);
    }
}

static const char *env_status(void)
{
    uint32_t age;

    if (!s_app.have_sample) {
        return s_app.fail_cnt > 0U ? "ERR" : "STALE";
    }
    if (s_app.sensor_ok) {
        return "OK";
    }
    age = (HAL_GetTick() - s_app.last_ok_tick) / 1000U;
    return (age > (STALE_MS / 1000U)) ? "STALE" : "ERR";
}

static void sample_once(void)
{
    int16_t t10 = 0;
    int16_t h10 = 0;
    dht_status_t st;

    st = DHT11_Read(&t10, &h10);

    if (st == DHT_OK) {
        s_app.t10 = t10;
        s_app.h10 = h10;
        s_app.have_sample = 1U;
        s_app.sensor_ok = 1U;
        s_app.last_ok_tick = HAL_GetTick();
        s_app.seq++;
        if (s_app.fail_cnt > 0U) {
            PROTO_SendErr("SENSOR_RECOVERED", "OK");
        }
    } else {
        s_app.fail_cnt++;
        if (s_app.sensor_ok) {
            /* 故障注入/接线松动的第一秒补一帧 ERR，便于上位机记录时刻 */
            PROTO_SendErr("SENSOR", (st == DHT_ERR_CHECKSUM) ? "CHECKSUM" :
                                    (st == DHT_ERR_NO_RESPONSE) ? "NO_RESPONSE" : "TIMEOUT");
        }
        s_app.sensor_ok = 0U;
    }
}

static void one_second(void)
{
    clk_time_t now;

    if (s_app.edit_mode == 0U) {
        CLK_Tick1s();
    }

    CLK_Get(&now);
    SMG_SetTime(now.hour, now.minute, now.second);

    /* DHT11 数据手册要求两次采样间隔 >= 1 s（原实验取 2 s 更稳）。
       这里每 2 s 真正采一次样，但 ENV 仍然每秒发一帧：
       没有新样本的那一秒重复上一帧（seq 不变），上位机按 seq 去重即可。 */
    s_sec_cnt++;
    if ((s_sec_cnt & 1U) != 0U) {
        sample_once();
    }

    PROTO_SendEnv(s_app.seq, s_app.t10, s_app.h10, env_status(), HAL_GetTick());

    lcd_update();
}

static void handle_key(uint8_t k)
{
    clk_time_t now;

    if (k == KEY_K1) {
        s_app.edit_mode = (uint8_t)((s_app.edit_mode + 1U) % 3U);
    } else if (k == KEY_K2) {
        if (s_app.edit_mode == 1U) {
            CLK_Adjust(0U, 1);
        } else if (s_app.edit_mode == 2U) {
            CLK_Adjust(1U, 1);
        }
    } else if (k == KEY_K3) {
        if (s_app.edit_mode == 1U) {
            CLK_Adjust(0U, -1);
        } else if (s_app.edit_mode == 2U) {
            CLK_Adjust(1U, -1);
        }
    } else if (k == KEY_K4) {
        if (s_app.edit_mode == 0U) {
            CLK_Get(&now);
            CLK_Adjust(2U, (int8_t)(-(int8_t)now.second));   /* 秒清零 */
        } else {
            s_app.edit_mode = 0U;
            s_app.sync_ok = 0U;
        }
    }

    CLK_Get(&now);
    SMG_SetTime(now.hour, now.minute, now.second);

    if (s_app.edit_mode == 0U) {
        SMG_SetMask(0U, 0U);
    } else if (s_app.edit_mode == 1U) {
        SMG_SetMask(0x01U, 0U);        /* 时闪烁 */
    } else {
        SMG_SetMask(0x02U, 0U);        /* 分闪烁 */
    }
}

void App_Tick1Hz(void)
{
    s_tick1s = 1U;
}

void App_OnTimeSync(uint8_t ok, int code)
{
    clk_time_t now;
    (void)code;

    if (ok) {
        CLK_Get(&now);
        (void)snprintf(s_app.sync_text, sizeof(s_app.sync_text), "%02u:%02u:%02u",
                       (unsigned)now.hour, (unsigned)now.minute, (unsigned)now.second);
        s_app.sync_ok = 1U;
        s_app.edit_mode = 0U;
        SMG_SetMask(0U, 0U);
        lcd_update();
    } else {
        s_app.sync_ok = 0U;
        (void)snprintf(s_app.sync_text, sizeof(s_app.sync_text), "REJECTED");
        lcd_update();
    }
}

void App_Init(void)
{
    memset(&s_app, 0, sizeof(s_app));
    s_app.sync_ok = 0U;
    s_app.last_ok_tick = HAL_GetTick();

    CLK_Init();
    DHT11_Init();
    KEY_Init();
    SMG_Init();

    LCD_Init();          /* ILI9341 上电序列 + 清屏 + 点亮背光 */
    lcd_static();
    lcd_update();

    SMG_SetTime(0, 0, 0);
    PROTO_SendBoot();
}

void App_Task(void)
{
    uint8_t k;

    if (s_tick1s) {
        s_tick1s = 0U;
        one_second();
    }

    k = KEY_Scan();
    if (k != KEY_NONE) {
        handle_key(k);
    }

    PROTO_Poll();
}
