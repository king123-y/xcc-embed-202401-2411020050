# 实验七 · DHT11 采集 + 串口上报 + 电脑 HTTP 网关 + 手机网页

> ## ⚠️ 先看这一条：工程路径必须全英文
>
> µVision（5.21）在把工程路径传给 ArmClang 时会按 UTF-8 传字节，而 `实验七`
> 这类中文目录名在 GBK 代码页下会解码失败，报：
> `ArmClang.exe: error: unable to execute command: Unable to convert command-line to UTF-16 (0x459)`
> —— 每个文件都这样，一个都编不过。
>
> 实验要求原文也写了：**「将工程放入简短英文路径，例如 D:\STM32Labs」**。
> 所以本工程请放在 `D:\embed\lab7\Spark_DHT11_Web` 这类**纯英文**路径下编译；
> 放在 `D:\embed\实验七\...` 里只作存档，**不要在这种路径下点 Build**。

STM32F407ZGT6（星火开发板）从零实现：LCD 本地显示、6 位数码管走时、DHT11 采集、
USART1 文本协议上报、电脑端 Python 网关（HTTP 8765）、手机浏览器查看真实温湿度并校时。

> 本工程不依赖第 11 / 17 章参考源码，所有驱动（FSMC+ILI9341、74HC573 数码管、
> DHT11 单总线、矩阵按键、文本协议）均为本包内实现。硬件依据是 `原理图.pdf`
> （见 `Docs/引脚表.md` 的逐条出处）。

---

## 1. 目录结构

```
Spark_DHT11_Web/
├─ Spark_DHT11_Web.ioc          CubeMX 工程（时钟/引脚/FSMC/TIM/USART/NVIC）
├─ MDK-ARM/
│  ├─ Spark_DHT11_Web.uvprojx   Keil MDK 工程（37 个文件，含 ST HAL）
│  └─ startup_stm32f407xx.s     ARM 汇编启动文件
├─ Core/
│  ├─ Inc/                      头文件（main.h 里是全部引脚宏与总线地址）
│  └─ Src/
│     ├─ main.c                 时钟树 + 初始化顺序
│     ├─ fmc.c                  FSMC NE4 = LCD（HAL_SRAM，16 位）
│     ├─ bsp_bus.c              数码管专用伪 bank NE1（不接器件的 CS）
│     ├─ bsp_lcd.c              ILI9341 驱动 + 字库引用
│     ├─ bsp_lcd_font.c         8x16 ASCII 点阵（脚本生成）
│     ├─ bsp_lcd_font16.c       16x32 ASCII 点阵（脚本生成）
│     ├─ bsp_smg.c              6 位共阳数码管动态扫描（TIM7 1 kHz）
│     ├─ bsp_dht11.c            DHT11 单总线（EXTI + DWT 测宽）
│     ├─ bsp_key.c              3x4 矩阵按键 + 20 ms 消抖
│     ├─ clk.c                  TIM6 软件日历（无 RTC）
│     ├─ proto.c                ENV / ACK / ERR / TIME / BOOT 文本协议
│     ├─ app.c                  业务层（1 Hz 采样、显示、按键调时、上报）
│     ├─ gpio.c / tim.c / usart.c / stm32f4xx_it.c / stm32f4xx_hal_msp.c
├─ Drivers/                     ST 官方 HAL + CMSIS（F4 V1.28.3 / HAL 1.8.5）
├─ Host/
│  ├─ server.py                 串口网关 + HTTP:8765（含 --demo 演示模式）
│  └─ web/index.html            深色科技风网页（趋势/最值/时效/校时）
├─ Tools/
│  ├─ gen_font.py               点阵字库生成脚本（可复现）
│  └─ font_preview.png          字库预览
└─ Docs/
   ├─ 引脚表.md                  每个引脚的网络名与依据
   ├─ 协议说明.md                帧格式、时序、为什么弃用旧二进制 ACK
   ├─ CubeMX配置清单.md          逐项对照表（手动核对用）
   ├─ 验收记录.md                T1–T10 记录表 + 分层测试方法
   └─ webpage.png                网页实际渲染截图
```

---

## 2. 环境要求

| 项目 | 版本 | 说明 |
|---|---|---|
| STM32CubeMX | 6.x（本工程由 6.17.0 的格式书写） | 打开 `.ioc` 核对引脚 |
| Keil MDK | 5.32 及以上 | 工程按 MDK-ARM V5.32 生成 |
| ARM Compiler | 6（AC6） | 工程已选 AC6，C99，勾选 MicroLIB |
| STM32F4 器件包 | 2.15 及以上 | `Options for Target → Device` 选 `STM32F407ZGTx` |
| Python | 3.9+（3.7 亦可运行） | 上位机；需 `pip install pyserial` |

---

## 3. 编译与下载（Keil）

1. 双击 `MDK-ARM/Spark_DHT11_Web.uvprojx`。
2. 打开 `Options for Target`：
   - **Device**：`STM32F407ZGTx`（Flash 1 MB）；
   - **Target**：ARM Compiler 选 **Use default compiler version 6**，勾选 **Use MicroLIB**；
   - **C/C++**：C99；预处理宏已有 `USE_HAL_DRIVER, STM32F407xx`；包含路径已有
     `../Core/Inc`、HAL 的 `Inc`/`Inc/Legacy`、CMSIS 的 `Device/.../Include`、`CMSIS/Include`；
   - **Debug**：CMSIS-DAP，SW 接口，时钟可先用 1 MHz；
   - **Flash Download**：算法选 `STM32F4xx 1MB Flash`，起始 `0x08000000`，大小 `0x100000`，
     勾选 Reset and Run。
3. **F7 编译**，应为 0 error；**F8 下载**后按复位，程序独立运行。
4. 若 Keil 报 `cannot open source input file "stm32f4xx_hal.h"`，说明包含路径被改动过，
   按上面第 2 步补回。

> 工程里 `Drivers/` 是 ST 官方库（与 CubeMX 生成的一致），不要删除；
> 自己的代码全在 `Core/`，CubeMX 重新生成不会覆盖 `bsp_*.c` 与 `app.c`/`proto.c`/`clk.c`。

### 3.1 已做过的编译验证（用你机器上的 MDK）

本包交付前已用 `D:\MDK5` 里的 **ARM Compiler 6.5** 把 36 个源文件全部编译并链接通过：

| 项目 | 结果 |
|---|---|
| 编译 | 36 / 36 个 .c 通过（`armclang -std=c99 -Wall`，0 error 0 warning） |
| 链接 | `armlink` + `startup_stm32f407xx.s`（`__MICROLIB`）+ `mc_w.l`，**exit 0** |
| 复位向量 | `0x08000000` = 初始 SP，`0x08000004` = `Reset_Handler`（0x08001F3D，Thumb 位已置） |
| 代码 | Code 43 024 B + RO 8 680 B + RW 16 B ≈ **51.7 KB Flash** |
| 数据 | RW 16 B + ZI 1 832 B + 栈 1 KB ≈ **2.9 KB RAM**（余量充足） |

> ⚠️ 如果你的 Keil 是 **MDK-Lite**（32 KB 代码限制），51.5 KB 会触发 `L6040`。
> 本机安装的是 MDK Plus；若你是 Lite，可把 `bsp_lcd_font16.c` 换成 8×16 放大 2 倍
> 绘制（省约 6 KB），或申请正式 License。

---

## 4. 上电后板上表现

| 位置 | 内容 |
|---|---|
| LCD 上半部 | `2026-11-29` / `12:53:19`（16×32 点阵），每秒刷新 |
| LCD 中部 | `TEMP 20.8C`、`HUMI 63.0%`（有效值保留，失败不清零） |
| LCD 下部 | `SENSOR OK / SEQ n / FAIL n`、`SYNC OK 12:53:19`、`AGE 0s UP 00:12:34` |
| 6 位数码管 | `HH MM SS`（DS1 在左），1 kHz 扫描 |
| 采样节奏 | 每 2 s 采一次 DHT11（手册要求 ≥1 s），ENV 仍每秒一帧，重复帧 `seq` 相同 |
| 按键 | K1 进入/切换（时→分→退出）；K2 加；K3 减；K4 确认（正常模式下秒清零） |

- 复位后时钟初值为 `2026-01-01 00:00:00`，且 `SYNC --  WAITING PC TIME`；
- **日期不会自动跨日**（实验要求的功能边界）；跨过 23:59:59 后时间回到 00:00:00，日期不变。

---

## 5. 上位机与网页

```powershell
cd D:\embed\实验七\Spark_DHT11_Web\Host
py -m pip install pyserial
python server.py --list                 # 看有哪些串口
python server.py --port COM5            # 正常模式
python server.py --demo                 # 无硬件演示（合成数据）
```

- 电脑浏览器：`http://127.0.0.1:8765`
- 手机浏览器：手机与电脑连同一个热点，访问 `http://<电脑IPv4>:8765`
  （`ipconfig` 查电脑 IP，例如 `http://192.168.1.247:8765`）；
- 页面上的 `使用上位机时间校准开发板` 会 POST `/api/settime`：
  服务端先发 8 个 `0xFF` 复位组包边界，再发 `TIME,YYYYMMDDhhmmss`，
  **HTTP 202 只表示已排队**，页面下方出现 `开发板已确认校时：…` 才算成功。

> 串口只被 `server.py` 打开一次；网页每秒只读服务端内存缓存，不会重开串口、不会重新采样。
> 这正是实验要求里「网页每秒请求缓存」的含义。

### 5.1 手机打不开网页时的 5 步排查

1. **服务真的起来了吗**：启动后控制台会打印两行地址，`本机: http://127.0.0.1:8765` 和
   `手机: http://192.168.x.x:8765`；`--auto` 找不到串口会直接报错退出（板子没插/没烧录时先 `--demo`）。
2. **是不是同一个网**：手机和电脑必须连同一个热点/路由器；电脑开热点时用热点网卡的 IP。
3. **防火墙**：右键管理员运行 `Host\allow_firewall.cmd`（放行 TCP 8765 入站）。
4. **地址对不对**：别用教师截图里的 `192.168.1.247`，那是别人的电脑；用你自己控制台打印的 IP。
5. **同一台机器先自测**：电脑浏览器开 `http://127.0.0.1:8765`，能开说明服务和页面没问题，
   剩下的只可能是网络/防火墙。

一键启动：双击 `Host\start.cmd`（菜单 1 真机 / 2 演示 / 3 列串口）。

---

## 6. 两个关键设计（评审重点）

### 6.1 数码管为什么能挂在 FSMC 上

原理图 Latch 区：U4/U5 两片 74HC573 的 **D 输入直接并在 FSMC_D0..D15**，
LE 接在 **NE3 片选**回路上，OE 接地。因此一次 16 位写 NE3 就会同时锁存：

- 低字节 `D0..D7` → U4 → `Seg_a..Seg_dp`（共阳，低有效）
- 高字节 `D8..D13` → U5 → `DS_Bit1..DS_Bit6`（PNP 位选，低有效）

**这是被实板证实过的**：实验六（UartDhtLab）固件就是把 16 位字写到 `0x68000000`，
数码管正常走字。所以本工程与它保持一致：`SMG_LATCH_ADDR = 0x68000000`，
`PG10` 配成 `FSMC_NE3`（不是普通 GPIO）。

背光三极管 Q7 也挂在这条 NE3 回路上：NE3 空闲为高 → PNP 截止 → BLK 被 R60 拉低 →
背光常亮。所以本工程不需要（也不能）再用软件控制背光。

### 6.2 DHT11 为什么不用阻塞延时

`bsp_dht11.c` 用 **EXTI 双边沿 + DWT->CYCCNT（168 MHz）** 测高电平宽度，
主循环只做 18 ms 起始低电平与结果等待；40 个 bit 的判定全部在中断里完成，
不会因为 1 kHz 数码管扫描或串口中断把 26 µs / 70 µs 判错。
EXTI 的 NVIC 优先级设为 1，高于 TIM7(3) 与 USART1(2)。

---

## 7. 排错顺序（按实验要求的“分层定位”）

1. **本地层**：LCD 有没有显示？数码管有没有走字？
   - 都不动 → 先查 168 MHz 时钟（`SystemClock_Config`）与 `HAL_Init`；
   - 只有数码管不亮 → 看 `PF0` 上有没有 1 kHz 脉冲（示波器/逻辑分析仪），
     没有则检查 `BSP_Bus_Init()` 是否在 `MX_FSMC_Init()` 之后被调用。
2. **数据层**：LCD 上温度是否是真实值（用手捂传感器应上升）？
3. **链路层**：串口助手 115200 打开，应每秒出现 `ENV,...`；
4. **网关层**：`python server.py --port COM5` 后，`http://127.0.0.1:8765/api/state` 是否有 JSON；
5. **展示层**：手机访问 IP:8765；点校时看是否出现 `ACK,TIME,OK`。

---

## 8. 已知假设（实板若不符，只改一处）

| 假设 | 位置 | 不符时的现象 | 怎么改 |
|---|---|---|---|
| 数码管锁存 = NE3（`0x68000000`），PG10 = FSMC_NE3 | `main.h: SMG_LATCH_ADDR`、`fmc.c` | 数码管全灭 | 已由实板照片证实，一般不用改 |
| 位序 DS1..DS6 = 从左到右 | `bsp_smg.c: SMG_ScanISR` 的 `1U << idx` | 数字左右颠倒 | 改成 `1U << (5 - idx)` |
| 段码 a..g,dp = D0..D7，低有效 | `bsp_smg.c: SEG_CA` + 取反 | 笔画错乱 | 调整 `SEG_CA` 位序或去掉取反 |
| 按键行 = PE4/PE5/PE6，列 = PE0..PE3 | `main.h`、`bsp_key.c` | 按键无反应 | 按原理图 Key 区改 `ROW[]/COL[]` |
| 背光常亮（NE3 空闲高） | `fmc.c` / 硬件 | 屏幕不亮 | 检查 PG10 是否配成 FSMC_NE3 |

---

## 9. 相关文档

- 协议与「为什么不能沿用旧二进制 ACK」：`Docs/协议说明.md`
- 每个引脚的原理图出处：`Docs/引脚表.md`
- CubeMX 逐项核对：`Docs/CubeMX配置清单.md`
- T1–T10 验收记录与分层测试：`Docs/验收记录.md`
