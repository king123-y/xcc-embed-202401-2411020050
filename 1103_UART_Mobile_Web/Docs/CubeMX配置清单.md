# CubeMX 配置清单（逐项核对）

`.ioc` 已按下列参数写好，正常情况直接打开即可。若你的 CubeMX 版本提示
"重新生成"，请照本表核对；生成后**只需保证下面这些项没被改掉**，
业务代码都在 `bsp_*.c / app.c / proto.c / clk.c`，不受重新生成影响。

---

## 1. 工程

| 项 | 值 |
|---|---|
| MCU | `STM32F407ZGTx`（LQFP144，STM32F407Z(E-G)Tx） |
| 工具链 | MDK-ARM V5.32 |
| 固件包 | STM32Cube FW_F4 V1.28.3（HAL 1.8.5） |
| 工程名 | `Spark_DHT11_Web` |
| 应用结构 | 复制所有库（Copy all used libraries） |

## 2. 时钟树（Clock Configuration）

| 项 | 值 |
|---|---|
| HSE | 8 MHz（Crystal/Ceramic Resonator） |
| PLL Source | HSE |
| PLLM / PLLN / PLLP / PLLQ | 8 / 336 / 2 / 7 |
| SYSCLK | 168 MHz |
| AHB Prescaler | /1 → HCLK 168 MHz |
| APB1 Prescaler | /4 → 42 MHz，**APB1 Timer = 84 MHz** |
| APB2 Prescaler | /2 → 84 MHz |
| Flash Latency | 5 WS |
| Voltage Scale | Scale 1 |

> 关键：**不能**沿用旧例程的 HSI 16 MHz。TIM6/TIM7 的分频值全部按 APB1 定时器 84 MHz 算。

## 3. 引脚（Pinout）

| 引脚 | 信号 | 模式 |
|---|---|---|
| PH0 / PH1 | RCC_OSC_IN / OUT | HSE 外部晶振 |
| PA13 / PA14 | SYS_JTMS-SWDIO / JTCK-SWCLK | Serial Wire |
| PA9 / PA10 | USART1_TX / RX | Asynchronous，115200 8N1 |
| PD14 PD15 PD0 PD1 PE7 PE8 PE9 PE10 PE11 PE12 PE13 PE14 PE15 PD8 PD9 PD10 | FSMC_D0..D15 | AF12 |
| PD4 / PD5 | FSMC_NOE / FSMC_NWE | AF12 |
| PG12 | FSMC_NE4 | Nor/Psram Chip Select 4 |
| PF12 | FSMC_A6 | AF12（LCD 的 RS） |
| PF0 | FSMC_A0 | AF12（数码管 573 的 LE） |
| PG10 | FSMC_NE3 | Nor/Psram Chip Select 3（数码管锁存 + 背光） |
| PC13 | GPXTI13，Label=`DHT11_DATA` | EXTI 双边沿 + 上拉 |
| PE4/PE5/PE6 | GPIO_Output，`KEY_ROW1..3` | 推挽 |
| PE0/PE1/PE2/PE3 | GPIO_Input，`KEY_COL1..4` | 上拉 |
| PF1..PF7 | GPIO_Output，`LED1..7` | 推挽，初始高 |

> 注意三点：
> 1. **PG10 必须配成 FSMC_NE3**（数码管 573 的锁存沿由它产生，实板已验证）；
> 2. **PE0/PE1 不要配成 FSMC_NBL0/NBL1**，否则按键列读不到（16 位访问不需要字节使能）；
> 3. **PF0 不需要配成 FSMC_A0**（本工程不用 A0 锁存），保持默认即可。

## 4. FSMC

| 项 | 值 |
|---|---|
| Memory type | SRAM |
| Data width | 16 bits |
| Bank | NE4（0x6C000000）= LCD；NE3（0x68000000）= 数码管 |
| Extended mode | Disable（读写同一组时序） |
| Address setup time | 3 HCLK |
| Data setup time | 15 HCLK |
| Bus turnaround | 0 |
| Write operation | Enable |

---

## 5. TIM6（1 Hz 采样时基）

| 项 | 值 |
|---|---|
| Clock source | Internal Clock |
| Prescaler | 8399 |
| Counter Period | 9999 |
| Auto-reload preload | Disable |
| NVIC | TIM6_DAC_IRQn 使能，优先级 2 |

计算：84 MHz / 8400 = 10 kHz；10 kHz / 10000 = 1 Hz。

## 6. TIM7（1 kHz 数码管扫描）

| 项 | 值 |
|---|---|
| Prescaler | 83 |
| Counter Period | 999 |
| NVIC | TIM7_IRQn 使能，优先级 3 |

计算：84 MHz / 84 = 1 MHz；1 MHz / 1000 = 1 kHz（6 位 → 166 Hz 刷新）。

## 7. USART1

| 项 | 值 |
|---|---|
| Mode | Asynchronous |
| Baud | 115200 |
| Word / Parity / Stop | 8 / None / 1 |
| Hardware flow | None |
| NVIC | USART1_IRQn 使能，优先级 2 |

## 8. NVIC 总表

| 中断 | 优先级 | 用途 |
|---|---|---|
| EXTI line[15:10] | 1 | DHT11 边沿捕获（要最高） |
| USART1 | 2 | 协议接收 |
| TIM6_DAC | 2 | 1 Hz |
| TIM7 | 3 | 数码管扫描 |

## 9. 重新生成时的注意事项

1. CubeMX 会生成 `Core/Src/fmc.c` 的 `MX_FSMC_Init()`——本工程保留它（只配置 NE4）；
2. 数码管的伪 bank 在 `bsp_bus.c` 的 `BSP_Bus_Init()`，**不归 CubeMX 管**，
   `main.c` 的 `USER CODE 2` 区里已调用，重新生成不会丢；
3. `main.c` 里业务初始化都放在 `USER CODE BEGIN 2` / `BEGIN 3` 区，重新生成后仍在；
4. 如果 CubeMX 把 `main.c` 里的 `SystemClock_Config()` 改回 HSI，务必按第 2 节改回 168 MHz。
