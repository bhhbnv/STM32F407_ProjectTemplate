# STM32F407 智慧农业终端（FreeRTOS V11.3.0 + LVGL 8.2.0）

本工程是《新大陆云平台网关接入需求文档》的 **STM32 侧** 实现：以 **STM32F407VGT6** 为主控，基于 **STM32F4xx 标准外设库（StdPeriph）**，在 **FreeRTOS V11.3.0** 上运行 **LVGL 8.2.0**，驱动一块 240×320 SPI 电容触摸屏。板端采集温湿度、3 路土壤湿度、2 路人体红外，解析 GPS 定位，驱动 5 路继电器；并通过 UART5 二进制帧协议与 ESP32-S3 网关（配套工程：[bhhbnv/ESP32-S3N16R8](https://github.com/bhhbnv/ESP32-S3N16R8)）通信，由网关上报新大陆云平台并接收云端 / AI 下发的控制指令。

- 主控：**STM32F407VGT6**（Cortex-M4F，1 MB Flash / 128 KB SRAM，100 引脚）
- 固件库：STM32F4xx 标准外设库（非 HAL）
- RTOS：**FreeRTOS V11.3.0**（抢占式调度，`heap_4`，tick 1000 Hz）
- GUI：**LVGL 8.2.0**（16 位色，UI 由 NXP GUI Guider 生成，自定义中文点阵字库）
- 开发环境：Keil MDK 5.43 + ARMCC V5.06 update 7（AC5）；日常开发用 VS Code + EIDE
- 当前构建：0 Error / 0 Warning；Flash 约 309 KB / 1 MB（30.2%），RAM 约 94 KB / 128 KB

---

## 1. 功能概览

1. **环境监测**：DHT11 温湿度（PB12）；3 路土壤湿度（电容式 v2.0 / MK011169，ADC1 扫描 + DMA2_Stream0）；2 路人体红外 SR501（PC1/PC2）；光照传感器已停用。
2. **执行输出**：5 路继电器（PD0/PD1/PD3/PD4/PD5，推挽输出、低电平触发、上电默认释放）；4 路 LED 与 4 个按键；LCD 按键可息屏 / 亮屏。
3. **GPS 定位**：DX-GP22 GNSS 模块，NMEA 解析，屏幕显示北京时间（UTC+8）与四大系统卫星颗数。
4. **ESP32 网关上联**：UART5 跑二进制帧协议（`0xAA 0x55 + ver + type + seq + len + JSON + CRC16/MODBUS`），上报传感器数据 / 心跳，接收 `0x81` 指令等下行帧。
5. **触摸屏界面**：顶部温度 / 湿度 / 土壤1；中部 4 行显示土壤2 / 土壤3 / 人体1 / 人体2；再下是时间、卫星颗数与 ESP32 连接状态；底部 4 个开关控制继电器1~4，另有「云端 / AI」模式开关；右侧竖直滑块调背光。

> 文件夹名中的 “V11.3.0” 指 FreeRTOS 内核版本（`tskKERNEL_VERSION_NUMBER "V11.3.0"`）；LVGL 实际为 8.2.0。

## 2. 硬件资源与引脚分配

数据来源：`配置使用情况23.xlsx`（2026-12-17 新版）与各 BSP 头文件交叉核对。

| 外设 | 端口 | 引脚 | 功能 / 模式 | 备注 |
|---|---|---|---|---|
| 人体红外 1/2（SR501） | GPIOC | PC1 / PC2 | 输入下拉 | 检测到人输出高电平 |
| 土壤湿度 1 | GPIOA | PA1 | AN | ADC1_IN1（电容式 v2.0 / MK011169） |
| 土壤湿度 2 | GPIOC | PC0 | AN | ADC1_IN10 |
| 土壤湿度 3 | GPIOC | PC3 | AN | ADC1_IN13 |
| 继电器 1~5 | GPIOD | PD0 / PD1 / PD3 / PD4 / PD5 | 推挽输出 | 低电平触发，上电默认高（不吸合） |
| DHT11 | GPIOB | PB12 | 开漏输出 / 上拉输入 | 单总线，4.7 kΩ 上拉 |
| ESP32 网关（UART5） | GPIOC / GPIOD | PC12(TX) / PD2(RX) | AF_UART5 | 115200，DMA 收发 |
| GPS（USART3） | GPIOB | PB10(TX) / PB11(RX) | AF_USART3 | 9600，DMA 接收 |
| LCD（SPI1） | GPIOA/B/E/D | PA5(SCK) / PB5(MOSI) / PE14(CS) / PD14(DC) / PE1(RST) | SPI1 + GPIO | 240×320，DMA2_Stream3 |
| LCD 背光 | GPIOB | PB8 | AF_TIM4 | TIM4_CH3，1 kHz PWM |
| LED 1~4 | GPIOE | PE4 / PE5 / PE6 / PE7 | 推挽输出 | 高电平点亮 |
| KEY 1~4 | GPIOE | PE9 / PE10 / PE11 / PE12 | 输入 | 代码按高电平按下判断（待实测） |
| LCD_KEY 1~3 | GPIOA / E / C | PA0 / PE8 / PC13 | 输入 | 键值 5/6/7；键值 5 为息屏 / 亮屏 |
| 触摸 FT6336 | GPIOD / E | PD10(SCL) / PE13(SDA) / PE2(INT) | 软件 I2C + EXTI | 地址 0x70 |
| 调试串口（USART1） | GPIOA | PA9(TX) / PA10(RX) | AF_USART1 | 115200，DMA |

**ADC / DMA 速查**

| 控制器 | Stream / Channel | 外设 | 用途 |
|---|---|---|---|
| DMA2 | Stream0 / Ch0 | ADC1 | 土壤湿度 3 通道循环采样 |
| DMA2 | Stream2 / Ch4 | USART1 | 调试串口接收 |
| DMA2 | Stream3 / Ch3 | SPI1 | LCD 刷屏 |
| DMA2 | Stream7 / Ch4 | USART1 | 调试串口发送 |
| DMA1 | Stream0 / Ch4 | UART5 | ESP32 接收 |
| DMA1 | Stream1 / Ch4 | USART3 | GPS 接收 |
| DMA1 | Stream7 / Ch4 | UART5 | ESP32 发送 |

## 3. 目录结构

```text
STM32F407_ProjectTemplate/
├── User/
│   ├── main.c                      # 入口：APP_Init() + while(1)
│   └── my_chinese_font.c           # 自定义中文点阵字库（555 字形）
├── APP/                            # 应用层
│   ├── APP.c / APP.h               # 全局初始化、lv_ui 实例、lcd_state
│   ├── freertos_app.c/.h           # 5 个 RTOS 任务、共享变量、ui_set_label()
│   ├── APP_dht11.h / APP_SoilHumidity.h / APP_HumanIR.h
│   ├── APP_relay.h / APP_led.h / APP_key.h / APP_uart.h / APP_wifi.h / app_gps.h
│   ├── app_uplink.c/.h             # 上行帧调度（0x01 传感器 / 0x02 心跳 / 0x03 ACK / 0x04 执行结果 / 0x05 模式设置）
│   └── app_downlink.c/.h           # 下行帧处理（0x81 指令 / 0x82 对时 / 0x83 配置 / 0x84 心跳应答）
├── bsp/                            # 板级驱动层
│   ├── BSP_lcd/  BSP_ft6336/       # LCD（GPIO+SPI1+DMA+TIM4 PWM）、触摸（软 I2C+EXTI）
│   ├── BSP_dht11/  BSP_SoilHumidity/  BSP_HumanIR/  BSP_relay/
│   ├── BSP_led/  BSP_key/  BSP_UART/  BSP_delay/
│   ├── BSP_wifi/                   # UART5 硬件（DMA 收发 + IDLE 中断）
│   ├── BSP_wifi_uart/              # 帧协议：CRC16 / 组帧 / 字节流解析状态机
│   ├── bsp_gps/                    # USART3 GPS + DMA + NMEA 解析
│   └── BSP_light/                  # 光照驱动（已停用，不参与编译）
├── libraries/
│   ├── CMSIS/                      # Cortex-M4 CMSIS + 启动文件
│   ├── STM32F4xx_StdPeriph_Driver/
│   └── src/generated/              # GUI Guider 生成：gui_guider、setup_scr_screen、events_init、fonts…
├── Middlewares/LVGL/               # LVGL 8.2.0 + 移植层 + 官方 demo
├── FreeRTOS/                       # V11.3.0 内核 + FreeRTOSConfig.h + heap_4 + ARM_CM4F 端口
├── module/                         # stm32f4xx_conf.h、stm32f4xx_it.c
├── project/MDK(V5)/                # Keil 工程 Project.uvprojx；.eide/、.vscode/、工作区
├── docs/                           # STM32_ADC_DMA_AI对话公式手册.md/.xlsx
├── ADC_Resource_Table.xlsx         # STM32F4 引脚↔ADC / ADC↔DMA 映射
├── 配置使用情况.xlsx / 配置使用情况23.xlsx  # 全项目资源分配总表（23 为 12-17 新版）
├── STM32F407_FreeRTOS_LVGL项目详解.md   # 当前实现说明书
└── FreeRTOS_LVGL_project_全过程记录.md  # 开发全过程记录
```

## 4. 系统架构与任务

```text
┌──────────────────────────────────────────────────────────────┐
│  应用层 APP/                                                │
│  APP_Init()  freertos_app.c(5 任务)  app_uplink/downlink    │
│  guider_ui 界面对象                                          │
├──────────────────────────────────────────────────────────────┤
│  板级驱动层 bsp/                                             │
│  LCD FT6336 DHT11 土壤×3 人体红外×2 继电器×5 LED KEY         │
│  UART WiFi + 帧协议 GPS                                      │
├──────────────────────────────────────────────────────────────┤
│  中间件 / 系统层                                             │
│  FreeRTOS V11.3.0   LVGL 8.2.0   StdPeriph   CMSIS           │
├──────────────────────────────────────────────────────────────┤
│  硬件层 STM32F407VGT6 + 外设模块                              │
└──────────────────────────────────────────────────────────────┘
```

设备接口用**函数指针结构体**封装（如 `LED.On(LED1)`、`DHT11_Struct.Data(&t,&h)`、`RELAY_Struct.On(i)`），业务代码不直接碰寄存器。

**启动流程**（`User/main.c` → `APP_Init()`）：中断分组 → LCD / LED / KEY 初始化 → DHT11 / 土壤 / 人体红外 / 继电器初始化 → UART1(115200) / USART3(9600) / UART5(115200) 初始化 → `lv_init()` + 显示与输入移植层 + `events_init()` → 创建互斥锁与 5 个任务并启动调度器。

**FreeRTOS 任务**（`APP/freertos_app.c`，`heap_4` 总堆 20 KB，tick 1000 Hz）

| 任务 | 优先级 | 栈 | 周期 / 阻塞 | 职责 |
|---|---|---|---|---|
| `vTaskUI` | 3 | 1024 字（约 4 KB） | 10 ms | 首次 `setup_ui()`；亮屏时循环 `lv_timer_handler()` |
| `vTaskKey` | 4 | 256 字（约 1 KB） | 20 ms | 按键扫描：KEY1~4 翻转 LED1~4；键值 5 切换亮 / 息屏 |
| `vTaskSensor` | 4 | 512 字（约 2 KB） | 20 ms | 读 3 路土壤 / 2 路人体红外并刷屏；DHT11 成功才更新温湿度 |
| `vTaskGPS` | 4 | 1024 字（约 4 KB） | 1.5 s 超时 | 解析 GPS，刷新时间与卫星颗数标签 |
| `vTaskWifi` | 4 | 512 字（约 2 KB） | 10 ms 轮询 | UART5 帧收发、上下行处理，刷新 ESP32 状态 / 模式开关 / 继电器开关；1 s 打印调试行 |

- 全部 LVGL 操作用互斥锁 `xGuiMutex` 保护；UI 刷新统一走 `ui_set_label()`（先 `strcmp` 去抖，内容不变不调 `lv_label_set_text()`）。
- 全局共享变量：`g_env_temp`、`g_env_humi`、`g_env_soil[3]`、`g_env_human`（bit0/bit1 对应 SR501-1/2）。

## 5. 与 ESP32 网关的串口协议

**接线**（115200 8N1，必须共地）

| STM32F407（UART5） | 方向 | ESP32-S3（配套工程） |
|---|---|---|
| PC12（UART5_TX） | → | GPIO18（RX） |
| PD2（UART5_RX） | ← | GPIO17（TX） |
| GND | — | GND |

**帧格式**（多字节大端，CRC16 覆盖 ver~payload，低字节在前）

| 字段 | 长度 | 说明 |
|---|---|---|
| 帧头 | 2 B | `0xAA 0x55` |
| 版本 | 1 B | `0x01` |
| 类型 | 1 B | 见下表 |
| 序号 | 2 B | 0~65535 循环；ACK 沿用下行指令帧的 seq |
| 载荷长度 | 2 B | 0~1024 |
| 载荷 | N B | JSON（UTF-8） |
| CRC16 | 2 B | CRC-16/MODBUS（初值 0xFFFF，多项式 0xA001） |

| 类型 | 方向 | 名称 | 说明 |
|---|---|---|---|
| `0x01` | STM32→ESP32 | 传感器数据 | 周期 5 s + 变化上报（最小间隔 200 ms） |
| `0x02` | STM32→ESP32 | 心跳 / 状态 | 每 10 s，ESP32 必须回 0x84 |
| `0x03` | STM32→ESP32 | 指令应答 | `{"cmd_id":"...","result":0}` |
| `0x04` | STM32→ESP32 | 执行结果 | 继电器动作执行结果 |
| `0x05` | STM32→ESP32 | 模式设置 | `{"mode":0\|1}`（0=cloud 1=ai），屏幕模式开关触发；1 s 超时重发，最多 3 次 |
| `0x81` | ESP32→STM32 | 执行器指令 | `{"cmd_id":"..","ch":1~5 或 0=全部,"action":"on/off/toggle","duration_ms":0}` |
| `0x82` | ESP32→STM32 | 时间同步 | `{"ts":Unix秒}` |
| `0x83` | ESP32→STM32 | 配置下发 | `{"report_ms":..,"heartbeat_ms":..}` |
| `0x84` | ESP32→STM32 | 心跳应答 | `{"online":N,"mode":0\|1}`，同步链路状态与模式 |

- 结果码：0 成功 / 1 通道非法 / 2 执行失败 / 3 未知指令或非法帧。
- 链路状态：连续 3 个心跳周期（默认 30 s）无有效帧判离线，屏幕 `ESP32:` 行显示 未连接 / 连接正常 / 连接断开。

## 6. 编译与烧录

### 6.1 VS Code + EIDE（推荐）

- 工作区：`project/MDK(V5)/Project.code-workspace`（VS Code 配置选 `STM32` profile）
- 配置：`.eide/eide.yml`（target `LVGL`，AC5）；`C_FLAGS/CXX_FLAGS` 必须含 `--no_multibyte_chars`
- 编译：EIDE 状态栏 Build，或 `Ctrl+Shift+B`；也可命令行（在 `project/MDK(V5)` 目录）：

```powershell
unify_builder.exe -p build\LVGL\builder.params --rebuild   # 全量约 8~19 秒
```

- 产物：`project/MDK(V5)/build/LVGL/`（`Project.axf/.hex/.s19/.map`、`compile_commands.json`）
- 烧录：EIDE Flash（OpenOCD，interface cmsis-dap，target stm32f4x）
- 注意：改了 `eide.yml` 要 Reload Window；报 “Busy ! Please wait.” 时删 `build/LVGL/.lock`；新增源文件要同时加进 `Project.uvprojx` 和 `.eide/eide.yml`（源文件 + incList + IncludePath）

### 6.2 Keil MDK

- 打开 `project/MDK(V5)/Project.uvprojx`，Target = `LVGL`，Device = `STM32F407VGTx`，编译器 ARMCC V5.06 update 7（AC5），-O3 / C99，宏 `USE_STDPERIPH_DRIVER, STM32F40_41xxx, NDEBUG`
- 编译：`Project → Build Target`（F7），或 `UV4.exe -b Project.uvprojx -o build.log`；产物在 `project/MDK(V5)/Objects/`（`Project.axf`、`Project.hex`）
- 烧录：`Flash → Download`（F8，CMSIS-DAP / ST-Link），或用 `Project.hex` 经 STM32CubeProgrammer 烧录

### 6.3 串口观察

- **USART1（PA9/PA10，115200）**：每秒 `Human:x SoilRaw:a,b,c`；DHT11 失败每 2 s 打 `[DHT11] err=N raw=...`
- **UART5（PC12/PD2，115200）**：STM32↔ESP32 二进制帧（`0xAA 0x55 … CRC16`），不是明文 JSON 流
- **USART3（PB10/PB11，9600）**：GPS NMEA 原始语句

## 7. 配套文档

| 文件 | 内容 |
|---|---|
| [`STM32F407_FreeRTOS_LVGL项目详解.md`](STM32F407_FreeRTOS_LVGL项目详解.md) | 当前实现说明书：系统架构、任务设计、LVGL 界面、引脚与驱动详解、数据流、编译、二次开发指南 |
| [`FreeRTOS_LVGL_project_全过程记录.md`](FreeRTOS_LVGL_project_全过程记录.md) | 开发全过程时间线：各次改动的起因、方案、验证结果与遗留结论 |
| [`docs/STM32_ADC_DMA_AI对话公式手册.md`](docs/STM32_ADC_DMA_AI对话公式手册.md) | ADC+DMA 配置场景、提问模板、避坑与速查表（附 `.xlsx`） |
| `ADC_Resource_Table.xlsx` | STM32F4 引脚↔ADC 通道、ADC↔DMA 映射、项目占用 |
| `配置使用情况23.xlsx` | 12-17 版全项目资源总表（GPIO / ADC / SPI / USART / I2C / DMA / TIM / EXTI） |
| [ESP32-S3N16R8 网关](https://github.com/bhhbnv/ESP32-S3N16R8) | 配套 ESP32-S3 网关工程（ESP-IDF v5.3.6）：新大陆云平台接入、AI 分析、cloud / ai 模式切换 |

## 8. 已知说明与注意事项

- **光照传感器已停用**：`bsp/BSP_light/`、`APP/APP_light.h` 文件保留，但不参与编译。
- **土壤湿度标定**：12-29 三路探头全换为电容式土壤湿度传感器 v2.0（TELESKY MK011169，本板除继电器外所有传感器统一 VCC=3.3V 供电，AOUT 0~3.0V，越湿输出越低）；两点线性标定 `(raw - dry) * 100 / (wet - dry)`，`SOIL_CAL_DRY_x` / `SOIL_CAL_WET_x` 默认 2081 / 1041（手册示例 520/260 从 5V 供电换算到 3.3V 供电的 12 位值）仍是占位值，需按 UART1 打印的 `SoilRaw` 实测填写；土壤3 未接时 PC3 悬空、读数漂移。
- **LCD 按键电平**：代码按高电平按下判断，键值 5（PA0，息屏 / 亮屏）可用，其余待实测确认。
- **GPS 模块**：当前无响应（屏幕显示「状态: 模块无响应」），待查接线 / 模块。
- **遗留文件（不参与编译）**：`APP/APP_oled.h`、`APP/APP_ap3216c.h`、`APP/APP_exti_key.h`、`libraries/src/main.c`（GUI Guider PC 模拟器入口）、`Middlewares/LVGL/GUI_APP/demos/*`（官方 demo）。
- **触摸**：由 LVGL 每 5 ms 轮询，EXTI 回调未使用。
