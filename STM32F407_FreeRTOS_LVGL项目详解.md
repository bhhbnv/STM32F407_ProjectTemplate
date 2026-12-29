# STM32F407 FreeRTOS + LVGL 综合项目详解

> 分析对象：`D:\FreeRTOS_LVGL_v11.3.0\STM32F407_ProjectTemplate`（2026-12-28 从桌面迁到 D 盘；12-17 前原名 `FreeRTOS &LVGL_project 升级V11.3.0`）
> 初稿：2026-12-13；最后更新：**2026-12-29（土壤探头换为电容式 v2.0 MK011169；审计复核：eide.yml IROM 改回 0x100000 并重建验证；12-27 芯片型号确认为 STM32F407VGT6，工程配置统一 VGTx / 1 MB）**
> 文档定位：当前实现的说明书；按会话的变更时间线见同目录《FreeRTOS_LVGL_project_全过程记录.md》

---

## 目录

1. [项目概述](#一项目概述)
2. [快速信息卡](#二快速信息卡)
3. [目录结构](#三目录结构)
4. [技术栈与版本](#四技术栈与版本)
5. [系统架构](#五系统架构)
6. [启动流程](#六启动流程)
7. [FreeRTOS 任务设计](#七freertos-任务设计)
8. [LVGL 与 GUI 设计](#八lvgl-与-gui-设计)
9. [硬件资源与引脚分配](#九硬件资源与引脚分配)
10. [各外设驱动详解](#十各外设驱动详解)
11. [数据流与同步关系](#十一数据流与同步关系)
12. [息屏与低功耗设计](#十二息屏与低功耗设计)
13. [配套文档与资源表](#十三配套文档与资源表)
14. [工程配置与编译结果](#十四工程配置与编译结果)
15. [已知问题与代码审查观察](#十五已知问题与代码审查观察)
16. [如何打开、编译与烧录](#十六如何打开编译与烧录)
17. [二次开发指南](#十七二次开发指南)
18. [附录](#十八附录)

---

## 一、项目概述

这是一个面向 **STM32F407VGT6** 的嵌入式综合项目，基于 **STM32F4xx 标准外设库（StdPeriph）**，在 **FreeRTOS V11.3.0** 上运行 **LVGL 8.2.0**，驱动一块 240×320 SPI 触摸屏。

系统功能：

1. **环境监测**：DHT11 温湿度（PB12）、3 路土壤湿度（ADC1 扫描 + DMA）、2 路人体红外（SR501，PC1/PC2）；光照传感器已停用。
2. **执行输出**：5 路继电器（PD0/PD1/PD3/PD4/PD5，推挽输出，低电平触发，上电默认释放）。
3. **GPS 定位**：DX-GP22 GNSS 模块，解析 NMEA，显示时间（UTC+8）与四大系统卫星颗数（屏幕中部 4 个标签已改作土壤2/3、人体1/2，不再显示经纬度/速度/日期）。
4. **ESP32 网关上联**：UART5 跑二进制帧协议（`0xAA 0x55 + ver + type + seq + len + JSON + CRC16/MODBUS`），上报传感器/心跳，接收 0x81 指令等下行帧（见 10.10）。ESP32 网关工程在上级目录：`..\ESP32-S3N16R8\`。
5. **触摸屏界面**：顶部温度/湿度/土壤1；中部 4 行显示土壤2/土壤3/人体1/人体2；再下是时间与卫星颗数、ESP32 连接状态；底部 4 个开关控制继电器1~4（开=吸合/关=释放）；右侧竖直滑块调背光；按键可息屏/亮屏。

文件夹名里的 “V11.3.0” 指 FreeRTOS 内核版本（`tskKERNEL_VERSION_NUMBER "V11.3.0"`）；LVGL 实际为 8.2.0。

---

## 二、快速信息卡

| 项目 | 内容 |
| --- | --- |
| 主控芯片 | STM32F407VGT6（Cortex-M4F，1 MB Flash / 128 KB SRAM，100 引脚） |
| 工程模板 | `STM32F407_ProjectTemplate` |
| 开发环境 | Keil MDK-ARM Plus 5.43，ARMCC V5.06 update 7（AC5）；VS Code + EIDE 亦可 |
| 构建系统 | Keil `Project.uvprojx`；EIDE 配置 `.eide/eide.yml` |
| 固件库 | STM32F4xx 标准外设库（StdPeriph），非 HAL |
| 实时操作系统 | FreeRTOS V11.3.0，抢占式调度，`heap_4`，总堆 20 KB，tick 1000 Hz |
| GUI 框架 | LVGL 8.2.0，16 位色，UI 由 NXP GUI Guider 生成 |
| 显示 | 240×320 SPI TFT（SPI1 + DMA2_Stream3），TIM4_CH3 PWM 调背光（PB8） |
| 触摸 | FT6336 电容触摸，软件 I2C（PD10/PE13），INT=PE2 |
| 传感器 | DHT11（单总线 PB12）；土壤湿度×3（电容式 v2.0 / MK011169，PA1/PC0/PC3 → ADC1_IN1/IN10/IN13，DMA2_Stream0）；人体红外×2（PC1/PC2） |
| 执行器 | 继电器×5（PD0/PD1/PD3/PD4/PD5，低电平触发） |
| 通信 | USART1 调试（PA9/PA10）、UART5 ESP32 网关（PC12/PD2）、USART3 GPS（PB10/PB11） |
| 当前编译状态 | 0 Error / 0 Warning |
| 固件占用（2026-12-20） | Code 177,452 B + RO 138,736 B ≈ 308.8 KB Flash；RW 820 B + ZI 95,044 B ≈ 93.6 KB RAM |
| 构建时间 | 2026-12-20（`Objects/Project.hex`、`build/LVGL/Project.hex`） |

---

## 三、目录结构

```text
FreeRTOS_LVGL_v11.3.0/
├── 新大陆云平台网关接入需求文档.md
├── ESP32-S3N16R8/                    # ESP32-S3 网关（ESP-IDF v5.3.6 工程，独立于本工程）
└── STM32F407_ProjectTemplate/
    ├── FreeRTOS_LVGL_project_全过程记录.md
    ├── STM32F407_FreeRTOS_LVGL项目详解.md
    ├── User/
    │   ├── main.c                    # 15 行入口：APP_Init() + while(1)
    │   └── my_chinese_font.c         # 约 729 KB 自定义中文点阵字库（12-20 重生成，含 卫响云）
    ├── APP/                          # 应用层
    │   ├── APP.c / APP.h             # 全局初始化、lv_ui 实例、lcd_state；公共头文件
    │   ├── freertos_app.c/.h         # 5 个 RTOS 任务、共享变量、ui_set_label()
    │   ├── APP_led.h / APP_key.h     # LED/按键 函数指针接口
    │   ├── APP_dht11.h               # DHT11 接口
    │   ├── APP_SoilHumidity.h        # 土壤湿度接口（3 通道，GetPercent/GetRaw）
    │   ├── APP_HumanIR.h             # 人体红外接口（2 路）
    │   ├── APP_relay.h               # 继电器接口（RELAY_Struct：Init/On/Off/Toggle/Get）
    │   ├── app_uplink.c/.h           # 上行帧调度（0x01 传感器 / 0x02 心跳 / 0x03 ACK / 0x04 执行结果）
    │   ├── app_downlink.c/.h         # 下行帧处理（0x81 指令 / 0x82 对时 / 0x83 配置 / 0x84 心跳应答）
    │   ├── APP_uart.h / APP_wifi.h   # 串口 / WiFi 接口
    │   ├── app_gps.h                 # GPS 数据模型 + 设备对象
    │   ├── APP_light.h               # 光照接口（已停用，未包含、未编译）
    │   ├── APP_oled.h / APP_ap3216c.h / APP_exti_key.h   # 遗留：仅声明，未实现/未编译
    ├── bsp/                          # 板级驱动层
    │   ├── BSP_lcd/  BSP_ft6336/     # LCD（GPIO+SPI1+DMA+TIM4 PWM）、触摸（软 I2C+EXTI）
    │   ├── BSP_dht11/                # DHT11 温湿度（单总线 PB12）
    │   ├── BSP_SoilHumidity/         # 土壤湿度（ADC1 3 通道扫描 + DMA2_Stream0）
    │   ├── BSP_HumanIR/              # 人体红外（PC1/PC2 输入下拉）
    │   ├── BSP_relay/                # 继电器 ×5（PD0/PD1/PD3/PD4/PD5）
    │   ├── BSP_led/ BSP_key/         # LED、按键
    │   ├── BSP_UART/                 # USART1 调试串口
    │   ├── BSP_wifi/                 # UART5 硬件（DMA 收发 + IDLE 中断）
    │   ├── BSP_wifi_uart/            # 帧协议：CRC16 / 组帧 / 字节流解析状态机
    │   ├── bsp_gps/                  # USART3 GPS + DMA + NMEA 解析
    │   ├── BSP_delay/                # 延时（DWT / TIM6）
    │   └── BSP_light/                # 光照驱动（已停用，文件保留、不参与编译）
    ├── libraries/
    │   ├── CMSIS/                    # Cortex-M4 CMSIS + 启动文件
    │   ├── STM32F4xx_StdPeriph_Driver/
    │   └── src/
    │       ├── generated/            # GUI Guider：gui_guider、setup_scr_screen、events_init、fonts…
    │       ├── custom/               # GUI Guider 自定义层
    │       └── main.c                # GUI Guider PC 模拟器入口（不参与 MCU 编译）
    ├── Middlewares/LVGL/             # LVGL 8.2.0 + 移植层 + 官方 demo
    ├── FreeRTOS/                     # V11.3.0 内核 + FreeRTOSConfig.h + heap_4 + ARM_CM4F 端口
    ├── module/                       # stm32f4xx_conf.h、stm32f4xx_it.c
    ├── project/MDK(V5)/              # Keil 工程；.eide/ .vscode/；Objects/ Listings/ build/
    ├── docs/                         # STM32_ADC_DMA_AI对话公式手册.md/.xlsx
    ├── ADC_Resource_Table.xlsx
    └── 配置使用情况.xlsx
```

---

## 四、技术栈与版本

| 层次 | 组件 | 版本 / 配置 |
|---|---|---|
| 硬件 | STM32F407VGT6 | Cortex-M4F，168 MHz 最大主频 |
| 启动 | `startup_stm32f40xx.s` | ARM 汇编启动文件 |
| 固件库 | STM32F4xx StdPeriph | 编译宏 `USE_STDPERIPH_DRIVER, STM32F40_41xxx, NDEBUG` |
| RTOS | FreeRTOS | **V11.3.0**，`heap_4`，tick 1000 Hz，最大优先级 5 |
| GUI | LVGL | **8.2.0**，16 bpp，32 KB 内存池 |
| UI 生成 | NXP GUI Guider | 生成 `gui_guider` / `setup_scr_screen` / `events_init` |
| 编译器 | ARMCC | V5.06 update 7（AC5），C99，优化等级 -O3 |
| 工程 | Keil MDK | 5.43，器件包 STM32F4xx_DFP 2.17.1 |
| 字体 | `my_chinese_font.c` | 自定义中文点阵字库（约 729 KB 源码，12-20 用 lv_font_conv 重生成，555 字形） |

---

## 五、系统架构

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

设备接口用**函数指针结构体**封装，例如 `LED.On(LED1)`、`DHT11_Struct.Data(&t,&h)`、`GPS_Dev.WaitForNewData(...)`、`RELAY_Struct.On(i)`；业务代码不直接碰寄存器。

---

## 六、启动流程

`User/main.c`：

```c
volatile uint8_t g_dma_ready = 1;      // LCD 刷屏 DMA 完成标志
void LCD_DMA_TC_Callback(void) { g_dma_ready = 1; }

int main(void)
{
    APP_Init();
    while(1);
}
```

`APP_Init()`（`APP/APP.c`）依次执行：

1. **中断分组**：`NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4)`（4 位抢占优先级）。
2. **人机接口**：`LCD_Init()` → `LED.Init()` → `KEY.Init()`。
3. **传感器与执行器**：`DHT11_Struct.Init()` → `SOIL_Struct.Init()` → `HumanIR_Struct.Init()` → `RELAY_Struct.Init()`。
4. **通信接口**：`UART.Init(115200)`（USART1 调试）→ `GPS_Dev.Init(9600)`（USART3）→ `WIFI.Init(115200)`（UART5）。
5. **LVGL 移植层**：`lv_init()` → `lv_port_disp_init()` → `lv_port_indev_init()` → `events_init(&guider_ui)`。
6. **RTOS 启动**：`FreeRTOS_App_Init()` 建互斥锁、创建 5 个任务、调用 `vTaskStartScheduler()`（不返回）。

---

## 七、FreeRTOS 任务设计

### 7.1 配置摘要（`FreeRTOS/include/FreeRTOSConfig.h`）

| 配置项 | 值 | 说明 |
|---|---|---|
| `configUSE_PREEMPTION` | 1 | 抢占式调度 |
| `configTICK_RATE_HZ` | 1000 | 1 ms 一个 tick |
| `configMAX_PRIORITIES` | 5 | 优先级 0~4 |
| `configMINIMAL_STACK_SIZE` | 130 | 最小任务栈（字） |
| `configTOTAL_HEAP_SIZE` | 20 × 1024 | 20 KB 堆（`heap_4`） |
| `configUSE_MUTEXES` | 1 | 互斥锁 |
| `configUSE_RECURSIVE_MUTEXES` | 1 | 递归互斥锁 |
| `configUSE_COUNTING_SEMAPHORES` | 1 | 计数信号量 |
| `configUSE_TIMERS` | 1 | 软件定时器 |
| `configCHECK_FOR_STACK_OVERFLOW` | 0 | 未开栈溢出检测 |
| `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY` | 5 | 中断优先级 ≥5 才能调用 FromISR API |

### 7.2 任务列表（`APP/freertos_app.c`）

| 任务函数 | 名称 | 优先级 | 栈（字） | 栈（约） | 周期/阻塞 | 职责 |
|---|---|---|---|---|---|---|
| `vTaskUI` | UI_Task | 3 | 1024 | 4 KB | 10 ms | 首次 `setup_ui()` 并置 `ui_ready=1`；亮屏时循环 `lv_timer_handler()` |
| `vTaskKey` | Key_Task | 4 | 256 | 1 KB | 20 ms | 扫描按键：KEY1~4 翻转 LED1~4；键值 5 切换亮/息屏（触摸休眠+背光） |
| `vTaskSensor` | Sensor_Task | 4 | 512 | 2 KB | 20 ms | 读 3 路土壤/2 路人体红外并刷屏；DHT11 成功才更新温湿度 |
| `vTaskGPS` | GPS_Task | 4 | 1024 | 4 KB | 1.5 s 超时 | 等待并解析 GPS，刷新时间与卫星颗数标签 |
| `vTaskWifi` | Wifi_Task | 4 | 512 | 2 KB | 10 ms 轮询 | UART5 帧收发：`WifiUart_Feed` + `Downlink_Process/Uplink_Process`；刷 ESP32 状态标签、模式开关、继电器1~4 屏幕开关（`update_relay_ui()`）；1 s 打印 UART1 调试行 |

> 栈大小以 **word（4 字节）** 为单位，1024 表示约 4 KB。

### 7.3 任务间同步与共享数据

全局共享变量定义在 `freertos_app.c`：

```c
volatile float    g_env_temp;    // 温度
volatile float    g_env_humi;    // 湿度
volatile float    g_env_soil[3]; // 土壤湿度百分比（土壤1/2/3）
volatile uint8_t  g_env_human;   // 人体红外位图：bit0 = SR501-1，bit1 = SR501-2
```

同步机制：

| 机制 | 句柄 | 保护对象 |
|---|---|---|
| 互斥锁 | `xGuiMutex` | 所有 LVGL UI 操作（LVGL 非线程安全） |
| 二值信号量 | GPS 内部信号量 | USART3 IDLE 帧接收完成 |
| 二值信号量 | UART/WiFi 内部信号量 | IDLE 帧接收完成 |

UI 刷新统一通过 `freertos_app.c` 里的静态辅助函数完成，避免每个任务重复写判断与加锁：

```c
/* UI 未就绪或息屏时跳过；文本没变时不调 lv_label_set_text（避免 LVGL 堆反复 free/alloc） */
static uint8_t ui_set_label(lv_obj_t *label, const char *text)
{
    if (ui_ready != 1 || lcd_state != 1) return 0;
    if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) != pdTRUE) return 0;
    const char *cur = lv_label_get_text(label);
    if (cur == NULL || strcmp(cur, text) != 0)
    {
        lv_label_set_text(label, text);
    }
    xSemaphoreGive(xGuiMutex);
    return 1;
}
```

- `ui_ready`：`setup_ui()` 完成后才置 1，防止在控件创建前访问空指针。
- `lcd_state`：1 亮屏 / 0 息屏；息屏时数据任务不持锁、不刷屏，UI 任务也不跑 `lv_timer_handler()`。
- 文本去抖：LVGL 8.2 的 `lv_label_set_text()` 每次调用都会 free + alloc 重设文本并对整个标签区域 `lv_obj_invalidate()`；`vTaskSensor` 每 20 ms 调 5 次，内容多数不变，改为 strcmp 相同就跳过，既省 CPU 也避免 LVGL 堆持续抖动。
- `update_esp_link_label()`：按 `Uplink_GetLinkState()` 的状态变化刷 `screen_label_esp`（息屏时保持待更新，亮屏后补刷）。
- `update_esp_mode_ui()`：按 0x84 里的 `mode`（`Downlink_GetEspMode()`）设置 `screen_sw_mode` 选中状态并刷 `screen_label_mode`（AI / 云端），用 `ui_set_switch()` 程序改开关状态（不触发 VALUE_CHANGED）。0x05 待确认期间（`Uplink_IsModePending()`）跳过，保持用户翻转后的即时显示；用户翻过开关会置 `s_mode_ui_dirty`（`App_ModeUi_Invalidate()`），使下一次 0x84 即使 mode 与上次显示相同也强制回写一次（请求失败/未连接时拨回实际模式）。

---

## 八、LVGL 与 GUI 设计

### 8.1 LVGL 配置（`lv_conf.h`）

| 配置 | 值 | 说明 |
|---|---|---|
| `LV_COLOR_DEPTH` | 16 | RGB565 |
| `LV_MEM_CUSTOM` | 0 | LVGL 内置内存池 |
| `LV_MEM_SIZE` | 32 KB | LVGL 动态内存 |
| `LV_DISP_DEF_REFR_PERIOD` | 30 ms | 默认刷新周期 |
| `LV_INDEV_DEF_READ_PERIOD` | 5 ms | 输入设备读取周期 |
| `LV_TICK_CUSTOM` | 1 | tick 来自 `xTaskGetTickCount()` |
| `LV_USE_GPU_STM32_DMA2D` | 0 | 未使用 DMA2D |
| `LV_USE_LOG` | 0 | 关闭日志 |

显示缓冲：`static lv_color_t buf_1[240 * 40];`（40 行单缓冲）。刷屏链路：`disp_flush()` → 等 `g_dma_ready` → `LCD_Fill_DMA()` → DMA2_Stream3 传输完成中断置 `g_dma_ready` → `lv_disp_flush_ready()`。

### 8.2 界面布局（`setup_scr_screen.c`）

屏幕 240×320，背景 `#7bc1f5 → #8761a4` 横向渐变。

| 区域 | 控件 | 位置 | 内容 |
|---|---|---|---|
| 顶部 | `screen_label_5/6/7` | (4,4)(4,22)(4,40) | 固定文本：温度: / 湿度: / 土壤1: |
| 顶部 | `screen_label_temp/humi/light` | x=75，y=4/22/40 | 实时数值：温度 / 湿度 / 土壤湿度1（0~100） |
| 中部 | `screen_label_lat/lon` | (4,58)(4,76) | 显示 土壤2 / 土壤3 |
| 中部 | `screen_label_speed/date` | (4,94)(4,112) | 显示 人体1 / 人体2（0/1） |
| 中部 | `screen_label_time` | (4,130) | GPS 时间；无数据时「状态: 模块无响应」 |
| 中部 | `screen_label_gps/bds/glo/gal/sats` | y=146~210 | 四大卫星系统颗数 + 总数 |
| 中下 | `screen_label_esp` | (4,230)，128×18 | 「ESP32: 未连接 / 连接正常 / 连接断开」（12-19 新增；12-20 缩到 128 给模式控件让位） |
| 中下 | `screen_label_mode` | (132,230)，48×18 | ESP32 模式标签：「云端」/「AI」（12-20 新增） |
| 中下 | `screen_sw_mode` | (188,229)，45×20 | ESP32 模式开关：检查=AI，未检查=云端（12-20 新增） |
| 底部 | `screen_sw_1/2/3/4` | y=253，x=10/67/124/181 | 4 个开关，控制继电器1~4（开=吸合 / 关=释放） |
| 底部 | `screen_label_1/2/3/4` | y=283，58×17，x=4/61/118/175 | 「继电器1~4」，字体 `my_chinese_font` |
| 右侧 | `screen_slider_1` | (215,40)，6×170 | 背光滑块，范围 50~1000，默认 500 |

- 中部 4 个标签沿用 GPS 预留控件名（lat/lon/speed/date），实际显示土壤2/土壤3/人体1/人体2；`vTaskGPS` 不再写这 4 个标签。
- `screen_sw_3/4`、`screen_label_3/4` 的创建块在 12-20 审计中整理为 1→2→3→4 顺序（参数未变）。
- 底部 4 个开关**只控制继电器1~4**，不再控制 LED；继电器5 只能经下行帧 0x81（ch=5 或 ch=0）控制。
- 12-21：屏幕开关与继电器是双向同步的——开关→继电器由 `events_init.c` 的 VALUE_CHANGED 回调完成；继电器→开关由 `vTaskWifi` 每轮调 `update_relay_ui()`，比对 `RELAY_Struct.Get(0..3)` 后把 `screen_sw_1~4` 的 `LV_STATE_CHECKED` 拨到一致（云端 0x81 指令、duration 到点自动 Off 都会触发；`lv_obj_add_state/clear_state` 不触发事件，不会二次操作继电器；息屏时不写、亮屏后补上）。继电器5 无屏幕控件。
- 所有中文/℃ 标签统一使用内嵌字库 `my_chinese_font`。
- 12-20：`screen_sw_mode` 切换 ESP32 运行模式（开=AI、关=云端），事件里只调用 `Uplink_RequestModeSet()`，由 `vTaskWifi` 发 0x05 帧；界面状态由 0x84 的 `mode` 字段经 `update_esp_mode_ui()` 同步（开关位置 + 标签文字）。12-21 起事件里先把 `screen_label_mode` 立即改为 "AI"/"云端" 并调 `App_ModeUi_Invalidate()`；0x05 带重试，未连接时翻转不生效，接通后由 0x84 同步回来。
- 12-20：LVGL 性能监控（33 FPS / 50% CPU 小窗）通过 `lv_conf.h` 的 `LV_USE_PERF_MONITOR_POS = LV_ALIGN_TOP_RIGHT` 移到右上角，不再遮挡底部「继电器4」标签。

### 8.3 事件绑定（`events_init.c`）

| 控件 | 事件 | 动作 |
|---|---|---|
| `screen_sw_1` | `LV_EVENT_VALUE_CHANGED` | ON→`RELAY_Struct.On(0)`、OFF→`Off(0)`（继电器1） |
| `screen_sw_2` | 同上 | ON→`On(1)`、OFF→`Off(1)`（继电器2） |
| `screen_sw_3` | 同上 | ON→`On(2)`、OFF→`Off(2)`（继电器3） |
| `screen_sw_4` | 同上 | ON→`On(3)`、OFF→`Off(3)`（继电器4） |
| `screen_sw_mode` | 同上 | ON→`Uplink_RequestModeSet(1)`（AI）、OFF→`Uplink_RequestModeSet(0)`（云端） |
| `screen_slider_1` | 同上 | `LCD_SetBrightness(value)` |

绑定函数是 `events_init_screen(ui)`（在 `setup_scr_screen()` 末尾调用）；`events_init(ui)` 为空函数，是 GUI Guider 框架的保留入口。

### 8.4 中文字体

`User/my_chinese_font.c` 约 729 KB（555 个字形），是 RO 数据的主要来源之一。12-17 因显示「土壤」「人体」，用 `lv_font_conv 1.5.3` + `simhei.ttf` 按原参数（16 px、bpp8、no-compress）重生成（符号表 = 原表 + 土壤体），文件由 795,154 → 724,978 字节。12-20 因屏幕「状态: 模块无响应」的「响」和「总计卫星数」的「卫」缺字，再次重生成（符号表 + 卫响云，新增模式标签用的「云端」），文件为 729,331 字节。

---

## 九、硬件资源与引脚分配

数据来源：`配置使用情况23.xlsx`（2026-12-17 新版）与各 BSP 头文件交叉核对。

### 9.1 GPIO 总表

| 序号 | 外设 | 端口 | 引脚 | 功能 | 工作模式 | 备注 |
|---|---|---|---|---|---|---|
| 1 | 人体红外1（SR501） | GPIOC | PC1 | 信号输入 | 输入，下拉 | 检测到人输出高电平 |
| 2 | 人体红外2（SR501） | GPIOC | PC2 | 信号输入 | 输入，下拉 | 同上 |
| 3 | 土壤湿度1 | GPIOA | PA1 | 模拟输入 | AN | ADC1_IN1 |
| 4 | 土壤湿度2 | GPIOC | PC0 | 模拟输入 | AN | ADC1_IN10 |
| 5 | 土壤湿度3 | GPIOC | PC3 | 模拟输入 | AN | ADC1_IN13 |
| 6~10 | 继电器1~5 | GPIOD | PD0/PD1/PD3/PD4/PD5 | 控制输出 | 推挽输出 | 低电平触发，上电默认高（不吸合） |
| 11 | DHT11 | GPIOB | PB12 | DATA | 开漏输出/上拉输入 | 单总线，4.7kΩ 上拉 |
| 12~13 | ESP32 网关 | GPIOC/PD | PC12 / PD2 | TX / RX | AF_UART5 | 115200，DMA 收发 |
| 14~15 | GPS | GPIOB | PB10 / PB11 | TX / RX | AF_USART3 | 9600，DMA 接收 |
| 16~19 | LCD | GPIOA/B/E/D | PA5(SCK)/PB5(MOSI)/PE14(CS)/PD14(DC)/PE1(RST) | SPI1 / GPIO | — | 见 10.1 |
| 20 | LCD 背光 | GPIOB | PB8 | PWM | AF_TIM4 | TIM4_CH3，1 kHz |
| 21~24 | LED1~4 | GPIOE | PE4/PE5/PE6/PE7 | 推挽输出 | 无上下拉 | 高电平点亮 |
| 25~28 | KEY1~4 | GPIOE | PE9/PE10/PE11/PE12 | 输入 | 无上下拉 | 代码按高电平按下判断（待实测） |
| 29~31 | LCD_KEY1~3 | GPIOA/E/C | PA0 / PE8 / PC13 | 输入 | 无上下拉 | 键值 5/6/7；同样按高电平判断（待实测） |
| 32~34 | 触摸 FT6336 | GPIOD/E | PD10(SCL)/PE13(SDA)/PE2(INT) | — | 软件 I2C + EXTI | 地址 0x70 |
| 35~36 | 调试串口 | GPIOA | PA9 / PA10 | TX/RX | AF_USART1 | 115200，DMA |
| — | 已释放 | GPIOB | PB1、PB6、PB7 | — | — | 旧土壤/旧 DHT11/SHT3x 引脚，现空闲 |

### 9.2 ADC 分配

| 传感器 | ADC | 通道 | 引脚 | 模式 | DMA |
|---|---|---|---|---|---|
| 土壤湿度1 | ADC1 | IN1 | PA1 | 扫描/连续转换 | DMA2_Stream0_Channel0，循环搬运 3 值数组 |
| 土壤湿度2 | ADC1 | IN10 | PC0 | 扫描/连续转换 | 同上 |
| 土壤湿度3 | ADC1 | IN13 | PC3 | 扫描/连续转换 | 同上 |

### 9.3 DMA 分配

| 控制器 | Stream | Channel | 外设 | 方向 | 模式 | 用途 |
|---|---|---|---|---|---|---|
| DMA2 | Stream0 | Ch0 | ADC1 | 外设→内存 | 循环 | 土壤湿度 3 通道采样 |
| DMA2 | Stream2 | Ch4 | USART1 | 外设→内存 | 正常 | 调试串口接收 |
| DMA2 | Stream3 | Ch3 | SPI1 | 内存→外设 | 正常 | LCD 刷屏 |
| DMA2 | Stream7 | Ch4 | USART1 | 内存→外设 | 正常 | 调试串口发送 |
| DMA1 | Stream0 | Ch4 | UART5 | 外设→内存 | 正常 | ESP32 接收 |
| DMA1 | Stream1 | Ch4 | USART3 | 外设→内存 | 正常 | GPS 接收 |
| DMA1 | Stream7 | Ch4 | UART5 | 内存→外设 | 正常 | ESP32 发送 |

### 9.4 其他外设

| 外设 | 配置 | 用途 |
|---|---|---|
| SPI1 | 主机，仅发送，8 位，CPOL=0，CPHA=1，预分频 2 | LCD 数据 |
| TIM4_CH3 | PB8，1 kHz PWM | LCD 背光亮度 |
| EXTI2 | PE2，下降沿 | FT6336 触摸中断（预留） |
| 单总线 | PB12，开漏输出/上拉输入，DWT 周期计数器计时 | DHT11 |
| 软件 I2C | PD10/PE13，约 100 kHz | FT6336，地址 0x70 |

---

## 十、各外设驱动详解

### 10.1 LCD 与背光（`BSP_lcd.c/.h`）

- 引脚：`LCD_CS`=PE14，`LCD_DC`=PD14，`LCD_RST`=PE1；SPI1 单向发送、8 位、预分频 2。
- DMA 刷屏：`LCD_Fill_DMA()` 设窗口后用 DMA2_Stream3_Channel3 搬像素到 SPI1->DR；TC 中断回调 `LCD_DMA_TC_Callback()` 置 `g_dma_ready`。
- 背光：TIM4_CH3（PB8）1 kHz PWM，`LCD_SetBrightness()` 调占空比（滑块 50~1000）；`LCD_Backlight_Off()` 写 0。

### 10.2 触摸 FT6336（`BSP_ft6336.c/.h`）

- 软件 I2C：SCL=PD10，SDA=PE13，地址 `0x70`；读 `0x02` 点数/状态、`0x03` 起 X/Y。
- 中断：PE2 / EXTI2 下降沿，`FT6336_EXTI_Callback()` 为 `__weak` 预留（未重写，触摸由 LVGL 每 5 ms 轮询）。
- 低功耗：`FT6336_Close()` 写 PMODE=0x03 深度休眠，引脚切模拟输入（切断内部上下拉）；`FT6336_WakeUp()` 恢复。

### 10.3 DHT11 温湿度（`BSP_dht11.c/.h`）

- 单总线 DATA=PB12；开漏输出 + 外/板载 4.7kΩ 上拉。当前板子读不到（诊断码见下）。
- 时序：主机拉低 20 ms → 释放 → 应答低 ~83 µs + 高 ~87 µs → 40 bit（高位在前）→ 校验和。
- 数据：`湿度整数, 湿度小数, 温度整数, 温度低字节(bit7 符号位)` + 校验；换算 `humi = raw[0]+raw[1]*0.1f`，`temp = raw[2]+(raw[3]&0x7F)*0.1f`，bit7 为 1 则取负。
- 微秒计时：DWT 周期计数器；位读取阶段 `taskENTER_CRITICAL()` 保护（约 4 ms，12-17 提前到释放总线之前）。
- 采样周期：驱动内部限制 2 s 一次、上电等 2 s，期间返回缓存值，`vTaskSensor` 仍 20 ms 轮询。
- 诊断（12-17 晚）：`g_dht11_err`（1 空闲低 / 2 等应答低超时 / 3,4 应答异常 / 5 数据位超时 / 6 校验失败）、`g_dht11_raw[5]`；`DHT11_DEBUG=1` 时失败约每 2 s 经 UART1 打 `[DHT11] err=N raw=...`。

### 10.4 光照传感器 —— 已停用

- 原硬件：PC0 / ADC1_IN10（该脚 12-17 起分配给土壤湿度2）。
- 12-17 起不再初始化、不再读取；12-20 审计已把 `BSP_light.c` 从 `Project.uvprojx` / `eide.yml` 移除、`APP.h` 去掉 `BSP_light.h`/`APP_light.h`。`bsp/BSP_light/` 与 `APP/APP_light.h` 文件仍保留但不参与编译。

### 10.5 土壤湿度（`BSP_SoilHumidity.c/.h`）

- 3 路：PA1/ADC1_IN1、PC0/ADC1_IN10、PC3/ADC1_IN13，模拟输入。
- 采样：ADC1 扫描（Rank: IN1→IN10→IN13）+ 连续转换 + DMA2_Stream0_Channel0 循环搬运，缓冲区 `Soil_ADC_Value[3]`。
- 接口：`SOIL_Struct.GetPercent(ch)`（0~100%）、`SOIL_Struct.GetRaw(ch)`（原始值 0~4095），ch = 0/1/2。
- 探头（12-29 换）：**电容式土壤湿度传感器 v2.0（TELESKY MK011169 / HW-390）**，三线 GND/VCC/AOUT，**本板除继电器外所有传感器统一 VCC=3.3V 供电**（与 ADC 参考 VDDA 同源，比例式测量；模块支持 3.3~5.5V），AOUT 0~3.0V（12 位 ADC、3.3V 参考下 3.0V 约对应 raw 3723），越湿输出越低；插入深度不超过板上红色警戒线。
- 两点标定（12-17 晚）：`percent = (raw - dry) * 100 / (wet - dry)` 截断 0~100；`SOIL_CAL_DRY_1~3`、`SOIL_CAL_WET_1~3` 定义在 `BSP_SoilHumidity.h`，12-29 起默认 2081/1041 是占位（手册示例 Air=520 / Water=260 是 Arduino 10 位、5V 供电；3.3V 供电按电源比例换算到 12 位：520/1023×4095≈2081、260/1023×4095≈1041；方向相反就对调）。串口实测 3.3V 供电下 raw 约 1489/1348/1230，低于占位湿点，屏上会显示 100，需按实测重标。
- 标定方法：看 UART1 每秒的 `SoilRaw:a,b,c`，空气读数填 DRY、浸水读数填 WET，重新编译。
- 土壤3 未接传感器时 PC3 悬空会漂移；可后续加通道掩码禁用（未做）。

### 10.6 人体红外（`BSP_HumanIR.c/.h`）

- 2 路 SR501：PC1 / PC2，输入下拉，检测到人=高电平。
- 接口：`HumanIR_Struct.Get(index)`（0/1 返回 0/1）。
- 使用：`vTaskSensor` 合成 `g_env_human` 位图（bit0=SR501-1，bit1=SR501-2），由帧协议 0x01 上报；UART1 每秒打印 `Human:%d`。

### 10.7 继电器（`BSP_relay.c/.h`、`APP_relay.h`）

- 5 路：PD0 / PD1 / PD3 / PD4 / PD5（PD2 被 UART5_RX 占用），推挽输出。
- 低电平触发：写 0 吸合、写 1 释放；`Init` 先置高（`RELAY_PIN_MASK`）再切推挽输出，避免复位期间误吸合。
- 接口：`RELAY_Struct.Init() / On(i) / Off(i) / Toggle(i) / Get(i)`，i=0~4 对应继电器1~5，`Get()` 返回 1=吸合。
- 控制途径：
  - 屏幕底部开关 `screen_sw_1~4` 控制继电器1~4（开=吸合/关=释放，见 8.3）；
  - 下行帧 0x81 指令控制（ch=1~5 单路、ch=0 全部；action=on/off/toggle；duration_ms>0 到点自动 Off）；
  - 上行 0x01 的 `relay[5]` 数组与 0x02 的 `relay` 位图反映实际状态；
  - 继电器实际状态由 `vTaskWifi` 的 `update_relay_ui()` 回写到屏幕开关 `screen_sw_1~4`（只同步 1~4，继电器5 无控件）。
- 12-17 晚曾用单字节命令 `0x05~0x09` / `0x55~0x99` 控制继电器——**历史方案，12-19 起已被帧协议取代**。

### 10.8 LED 与按键（`BSP_led.c`、`BSP_key.c`）

**LED**：PE4~PE7 推挽输出，无上下拉，高电平点亮；接口 `Init / On / Off / Toggle`。

**按键**：

- KEY1~4：PE9~PE12，无上下拉输入；`key_Scan()` 按**高电平**判断按下。
- LCD_KEY1~3：PA0 / PE8 / PC13，共用同一套无上下拉输入配置；`key_Scan()` 同样按高电平判断（与早期“低电平按下/内部上拉”设想不一致，注释已按现状写并标注待实测）。
- 防抖：静态状态机，按下沿只返回一次键值（1~7），松开后恢复。

| 键值 | 动作（`vTaskKey`） |
|---|---|
| 1~4 | 翻转 LED1~LED4 |
| 5 | 整屏息屏/亮屏（触摸休眠/唤醒 + 背光关/开） |
| 6、7 | 驱动实现，任务未处理 |

### 10.9 调试串口 UART1（`BSP_UART.c`、`APP_uart.h`）

- PA9/PA10，115200；DMA 收发 + IDLE 空闲中断 + 信号量；接口 `Init / Receive / TransmitDMA / Printf`。
- 当前输出：每秒 `Human:%d SoilRaw:a,b,c`；DHT11 诊断开时失败每 2 s 打 `[DHT11] err=N raw=...`。

### 10.10 ESP32 网关串口与帧协议（`BSP_wifi`、`BSP_wifi_uart`、`app_uplink`、`app_downlink`）

- **硬件**：UART5，TX=PC12，RX=PD2，115200 8N1；DMA RX=DMA1_Stream0_Channel4，TX=DMA1_Stream7_Channel4，IDLE 中断 + 信号量。
- **帧格式**（多字节大端；CRC16 覆盖 ver~payload，低字节在前）：

| 字段 | 长度 | 说明 |
|---|---|---|
| 帧头 | 2 B | `0xAA 0x55` |
| 版本 | 1 B | `0x01` |
| 类型 | 1 B | 见下表 |
| 序号 | 2 B | 0~65535 循环；ACK 沿用下行指令帧的 seq |
| 载荷长度 | 2 B | 0~1024 |
| 载荷 | N B | JSON（UTF-8），解析缓冲末尾补 `\0` 供最简字段扫描 |
| CRC16 | 2 B | CRC-16/MODBUS（初值 0xFFFF，多项式 0xA001） |

- **消息类型**：

| 类型 | 方向 | 名称 | 说明 |
|---|---|---|---|
| `0x01` | STM32→ESP32 | 传感器数据 | 周期 5 s + 变化立即上报（最小间隔 200 ms） |
| `0x02` | STM32→ESP32 | 心跳/状态 | 每 10 s：`{"state":1,"relay":位图,"fw":"1.0.0","uptime":秒}`；ESP32 必须回 0x84 |
| `0x03` | STM32→ESP32 | 指令应答 | `{"cmd_id":"...","result":0}`（seq 沿用指令帧） |
| `0x04` | STM32→ESP32 | 执行结果 | `{"ts":..,"cmd_id":..,"ch":..,"action":"..","result":0,"state":..}` |
| `0x05` | STM32→ESP32 | 模式设置 | `{"mode":0\|1}`（0=cloud 1=ai，12-20 新增）：ESP32 调 `gw_mode_set()` 切模式并写 NVS；由屏幕 `screen_sw_mode` 触发。**确认与重试**（12-21）：发出后进入待确认，收到与请求相符的 0x84 mode 即确认；1 s 超时未确认则重发（新 seq），最多重发 3 次；重试耗尽仍未确认→放弃等待，之后任何 0x84 都接受（靠心跳收敛）。等待期间与请求不符的 0x84 mode 视为在途旧心跳回包，忽略。ESP32 侧约定处理 0x05 成功后立即主动发一条 0x84 作为确认。未连接时翻转开关不会生效，接通后由 0x84 自动同步 |
| `0x81` | ESP32→STM32 | 执行器指令 | `{"cmd_id":"..","ch":1~5 或 0=全部,"action":"on/off/toggle","duration_ms":0}` |
| `0x82` | ESP32→STM32 | 时间同步 | `{"ts":Unix秒}`，校准 `Uplink_GetTime()`（未同步时 ts=0） |
| `0x83` | ESP32→STM32 | 配置下发 | `{"report_ms":..,"heartbeat_ms":..}`，限幅后生效，回 ACK |
| `0x84` | ESP32→STM32 | 心跳应答 | `{"online":N,"mode":0\|1}`：刷新链路保活；`mode` 同步屏幕模式开关/标签（12-20 加）。0x05 待确认期间与请求不符的 mode 被忽略（在途旧心跳回包），相符的即为 0x05 的确认（12-21 加） |

- **0x01 载荷示例**：

```json
{"ts":1766000000,"dev":"stm32f407-01","sensors":{"temp":26.4,"humi":58.2,"soil1":45,"soil2":38,"soil3":52,"human":1,"human1":1,"human2":0},"relay":[0,0,1,0,0]}
```

- **结果码**：0 成功 / 1 通道非法 / 2 执行失败 / 3 未知指令或非法帧；CRC 错/未知类型回 NACK。`duration_ms>0` 到点自动释放（`Downlink_Process()`，截断最长 24 h）。
- **链路状态**：收到任意有效帧调用 `Uplink_NotifyRx()`；连续 3 个心跳周期（默认 30 s）无有效帧判离线。`Uplink_GetLinkState()` 返回 0 未连接 / 1 连接正常 / 2 连接断开，`vTaskWifi` 状态变化时刷 `screen_label_esp`。
- **模块划分**：
  - `bsp/BSP_wifi_uart/`：`WifiUart_CRC16 / BuildFrame / SendFrame / Feed`（字节流状态机，可跨分片拼帧，异常字节自动重同步）；
  - `APP/app_uplink.c/.h`：传感器/心跳组帧、周期与变化上报、时间基准、ACK/执行结果、`Uplink_GetRelayBitmap()`、`Uplink_RequestModeSet()`（0x05 请求，`Uplink_Process` 发出；`send_mode_set()` 首发/重发共用，1 s 超时重发最多 3 次）、`Uplink_CheckEspModeReport()`（0x84 mode 确认/过滤）、`Uplink_IsModePending()`（0x05 在途判定）；
  - `APP/app_downlink.c/.h`：0x81/0x82/0x83/0x84 处理（0x84 解析 `mode` → 经 `Uplink_CheckEspModeReport()` 过滤/确认 → `Downlink_GetEspMode()`）、最简 JSON 字段扫描、duration 定时；
  - `freertos_app.c` 的 `vTaskWifi`：收字节 → `WifiUart_Feed` → `Downlink_Process/Uplink_Process` → 刷 ESP32 状态标签与模式开关标签 → `update_relay_ui()` 把继电器1~4 状态同步到屏幕开关 → UART1 每秒调试行。
- **ESP32 侧工程**：`..\ESP32-S3N16R8\`（ESP-IDF v5.3.6，含 `gw_link`/`gw_protocol`/`gw_cloud`/`gw_ai`/`gw_mode` 等）；接线：ESP32 GPIO18(RX)←PC12、GPIO17(TX)→PD2、共地。12-20 ESP32 侧已实现 0x05 处理（`handle_mode_set` → `gw_mode_set`）与 0x84 的 `mode` 字段。

### 10.11 GPS（`bsp_gps.c/.h`、`app_gps.h`）

- 硬件：DX-GP22 GNSS，USART3（PB10/PB11），9600。
- 接收：DMA1_Stream1_Channel4，1024 B 缓冲；USART3 IDLE 中断判定一帧结束。
- 解析：`$GNRMC/$GPRMC`（时间/日期/经纬度/速度/有效性）、`$GNGGA/$GPGGA`、`GSV`（按 talker 统计各系统卫星数）、`GSA`（按 system ID 统计）。
- 任务中 `(hour + 8) % 24` 转北京时间；`GPS_Data_t` 字段含时间、经纬度、`speed_kmh`、`course`、`is_valid`、各系统卫星数与总数（当前仅用时间与卫星数）。
- 接口：`GPS_Dev.Init(baud)`、`GPS_Dev.WaitForNewData(&data, timeout_ms)`、`GPS_Dev.GetLatest(&data)`。
- 当前模块无响应（屏幕显示「状态: 模块无响应」），待查接线/模块。

---

## 十一、数据流与同步关系

```text
                ┌───────────────┐
   DHT11 ──────►│               │
   土壤×3 ─────►│  vTaskSensor  │──► g_env_* 全局变量 ──► vTaskWifi ──► UART5 帧协议 ──► ESP32
   人体红外×2 ─►│  (4, 512W)    │
                │               │──► LVGL labels（ui_set_label 持 xGuiMutex）
                └───────────────┘
                ┌───────────────┐
   GPS 模块 ────►│  vTaskGPS     │──► 时间 / 卫星颗数 labels
                │  (4, 1024W)   │
                └───────────────┘
                ┌───────────────┐
   按键/屏幕 ───►│  vTaskKey     │──► LED（KEY1~4）/ 息屏 / 背光
                └───────────────┘
                ┌───────────────┐
   触摸 + 引擎 ◄─│  vTaskUI      │──► lv_timer_handler()（仅亮屏）
                │  (3, 1024W)   │
                └───────────────┘
   屏幕开关1~4 / 下行 0x81 ──► RELAY_Struct ──► 继电器1~5
   继电器1~4 实际状态 ──► update_relay_ui()（vTaskWifi）──► 屏幕开关1~4
```

- 所有写 LVGL 的地方都经 `ui_set_label()` 持 `xGuiMutex` 并检查 `ui_ready`/`lcd_state`。
- 息屏时数据任务只更新全局变量，不刷 UI；帧上报照常进行；亮屏后下一次刷新补上最新值。

---

## 十二、息屏与低功耗设计

按键 5 翻转 `lcd_state`：

**息屏**：`FT6336_Close()`（PMODE=0x03 深度休眠 + 引脚切模拟输入）→ `LCD_Backlight_Off()`（TIM4 比较值 0）→ UI 任务停止 `lv_timer_handler()` → 数据任务不持锁不刷屏。

**亮屏**：持锁读滑块记忆亮度 → `FT6336_WakeUp()` → `LCD_SetBrightness(mem_brightness)`。

只是“显示子系统低功耗”：FreeRTOS 任务、传感器采集、GPS、帧上报仍运行。

---

## 十三、配套文档与资源表

| 文件 | 内容 |
| --- | --- |
| `docs/STM32_ADC_DMA_AI对话公式手册.md`（+ xlsx） | ADC+DMA 10 种配置场景、提问模板、避坑、速查表（约 2 万字符） |
| `ADC_Resource_Table.xlsx` | STM32F4 引脚↔ADC 通道、ADC↔DMA 映射、项目占用 |
| `配置使用情况.xlsx` | 12-15 版全项目资源总表（GPIO/ADC/SPI/USART/I2C/DMA/TIM/EXTI） |
| `..\配置使用情况23.xlsx`（桌面） | 12-17 版引脚重构方案（Sheet1 端口、Sheet2 ADC），本文第九章依据 |
| `..\新大陆云平台网关接入需求文档.md` | STM32↔ESP32 帧协议与云平台接入需求（第 6、7 章） |
| `..\ESP32-S3N16R8\*.md` | ESP32 网关工程详解与全过程记录 |

---

## 十四、工程配置与编译结果

### 14.1 Keil 工程

| 项 | 值 |
|---|---|
| 工程文件 | `project/MDK(V5)/Project.uvprojx` |
| Target 名称 | `LVGL` |
| Device | `STM32F407VGTx` |
| CPU | Cortex-M4，FPU2，IROM 0x08000000/1024 KB，IRAM 0x20000000/128 KB |
| 编译宏 | `USE_STDPERIPH_DRIVER, STM32F40_41xxx, NDEBUG` |
| 优化 / 标准 | -O3，C99；Misc Controls 含 `--no_multibyte_chars` |
| 输出 | `Objects/Project.axf`、`Objects/Project.hex` |
| 器件包 | `.pack/Keil/STM32F4xx_DFP.2.17.1` |

### 14.2 构建日志摘要（2026-12-21，VS Code + EIDE）

```text
Compiler:   Armcc.exe V5.06 update 7 (build 960)（EIDE unify_builder，目标 LVGL）
Program Size: Code=177668  RO-data=138736  RW-data=832  ZI-data=95048
0 Error / 0 Warning
```

（同源码用 Keil `UV4 -b` 曾验证 0 Error / 0 Warning：Code=177436 RO=138732 RW=824 ZI=95048（12-20 模式开关版）；此后 EIDE 与 Keil 未再同步复跑，只认 EIDE 构建。）

| 区域 | 占用 | 容量 |
|---|---|---|
| Flash（Code + RO + RW 初值） | ≈ 309.4 KB | 1024 KB（30.2%） |
| RAM（RW + ZI） | ≈ 93.6 KB | 128 KB |

### 14.3 构建产物

- `project/MDK(V5)/Objects/Project.axf`（约 5.4 MB，含调试信息）、`Project.hex`
- `project/MDK(V5)/build/LVGL/Project.hex/.axf/.s19`（EIDE 产物）
- `Project.build_log.htm`、`Listings/Project.map`

同目录还有旧 `W25Q128_*` 工程产物（历史遗留，与本工程无关）。

---

## 十五、已知问题与代码审查观察

### 15.1 注释与实现不一致（低风险，易误导）

1. **FreeRTOS 版权头仍是 V9.0.0**：`FreeRTOSConfig.h` 开头为 V9.0.0 说明，内核实际 V11.3.0。
2. **堆大小注释过期**：`configTOTAL_HEAP_SIZE` 注释写“总大小 75KB”，实际 `20 * 1024`。

### 15.2 遗留文件（不参与编译）

| 文件 | 状态 |
|---|---|
| `APP/APP_oled.h` / `APP_ap3216c.h` / `APP_exti_key.h` | 只有接口声明，无实现、未编译 |
| `bsp/BSP_light/`、`APP/APP_light.h` | 光照已停用；12-20 起已移出工程与 include |
| `libraries/src/main.c` | GUI Guider PC 模拟器入口，不参与 MCU 构建 |
| `Middlewares/LVGL/GUI_APP/demos/*` | 官方 demo，仅 `lv_demo_stress.h` 被 `APP.h` include，未调用 |

### 15.3 LCD 按键电平定义（待实测）

- `key_Init()` 给 KEY1~4 与 LCD_KEY1~3 的都是无上下拉输入；`key_Scan()` 全部按 `== 1`（高电平）判按下。
- 12-20 已把 `bsp_key.c` 注释改为与现状一致并标注“待实测确认”，未改动电平判断。
- 目前键值 5（PA0，息屏/亮屏）能正常用，说明实物大致匹配高电平有效；6/7 未使用。

### 15.4 `events_init()` 为空（非缺陷）

实际绑定在 `events_init_screen()`，由 `setup_scr_screen()` 调用。

### 15.5 土壤湿度标定

- 探头（12-29 换）：电容式土壤湿度传感器 v2.0（TELESKY MK011169 / HW-390），统一 VCC=3.3V 供电，AOUT 0~3.0V，越湿输出越低。
- 两点线性标定 `(raw - dry) * 100 / (wet - dry)`；`SOIL_CAL_DRY_x` / `SOIL_CAL_WET_x` 默认 2081/1041（手册示例 520/260 从 5V 换算到 3.3V 供电的 12 位值）仍是占位值，需按 `SoilRaw` 实测填。
- 土壤3 未接时 PC3 悬空，读数漂移。

### 15.6 WiFi 协议（已解决）

12-19 起 UART5 为二进制帧协议（帧头+CRC16），旧裸 JSON / 单字节命令已废弃，见 10.10。

### 15.7 触摸 EXTI 回调未使用

`FT6336_EXTI_Callback()` 为 `__weak` 未重写；触摸由 LVGL 每 5 ms 轮询。

### 15.8 任务栈与阻塞时间

- `vTaskSensor` 循环 20 ms；DHT11 每 2 s 才真正通信一次（20 ms 起始延时 + 约 4 ms 关中断）。
- 土壤湿度 ADC1+DMA 连续搬运，`GetPercent()` 直接读缓冲区，无阻塞采样。
- 若增加慢速传感器，建议拆独立任务。

### 15.9 12-20 审计整改记录

已清理：`setup_scr_screen.c` 误写字体行与占位注释、`vTaskGPS` 死代码、重复的 `relay_bitmap()` 与重复的 UI 加锁块（合并为 `Uplink_GetRelayBitmap()` / `ui_set_label()`）、无调用的 `Uplink_IsOnline()`、`BSP_relay.h` 无实现的声明、`BSP_SoilHumidity.h` 未用宏、`BSP_light` 构建项；emoji 与口语化注释已规范化。行为（引脚/协议/UI 参数）未改。

### 15.10 12-20 界面修复与 ESP32 模式开关

- **缺字修复**：字库原本没有「响」「卫」，屏幕显示成「状态: 模块无应」「总计星数: 0 颗」。用 `lv_font_conv 1.5.3` 重生成 `User/my_chinese_font.c`（符号表 + 卫响云，555 字形，729,331 字节）。
- **FPS 遮挡**：LVGL 性能监控默认在右下角（`LV_ALIGN_BOTTOM_RIGHT`），盖住了「继电器4」标签；`lv_conf.h` 增加 `LV_USE_PERF_MONITOR_POS = LV_ALIGN_TOP_RIGHT`。
- **模式开关**：新增 `screen_sw_mode`（(188,229)，45×20）与 `screen_label_mode`（(132,230)，48×18，显示「云端」/「AI」）；开关事件调 `Uplink_RequestModeSet()`，`vTaskWifi` 发 0x05 帧；`app_downlink` 从 0x84 的 `mode` 字段取 ESP32 当前模式，`update_esp_mode_ui()` 同步开关与标签。`screen_label_esp` 宽度 200→128 让位。
- **顶部数值**：DHT11 之前读不到是硬件/接线问题（12-20 下午实机已能读到 12.4C / 46.0%）；土壤1/2/3 = 100 属探头未接或未按 `SoilRaw` 标定，看 UART1 的 `[DHT11] err=N raw=...` 与 `SoilRaw:a,b,c`。

### 15.11 12-20 晚：ui_set_label 文本去抖（实机「三行土壤3」）

- **现象**：实机顶部第三行 `screen_label_7`（应显示「土壤1:」）显示成了「土壤3: 100」（三行都像 土壤3）。
- **排查**：setup 的字符串字面量、`lv_ui` 字段偏移、`vTaskSensor` 传参（反汇编 + map）都正确；全部工程只有 setup 会写 `screen_label_7`。**根因（已实机确认）**：LVGL 8.2 的 `lv_label_set_text()` 每次调用都会 free + alloc 重设文本并整块重绘，`vTaskSensor` 每 20 ms 调 5 次且内容多数不变，造成 LVGL 堆（32KB TLSF）长期抖动、标签文本被异常改写。
- **处理**：`ui_set_label()` 先 `strcmp(lv_label_get_text(label), text)`，相同就跳过 `lv_label_set_text()`；内容变化才写。顺带省 CPU、减少无效重绘。
- **验证**：EIDE 重建 0 Error / 0 Warning，Code=177452 RO=138736 RW=820 ZI=95044；**12-20 晚用户烧录后顶部第三行恢复「土壤1:」，实机确认修复**。若以后再复现，按：① 在 `ui_set_label()` 临时打印 label/旧 text/新 text 指针 ② 开 `LV_USE_MEM_MONITOR` 看堆 max_used/frag_pct，必要时 `LV_MEM_SIZE` 32KB→40/48KB ③ 查字库 glyph 映射 ④ 核对 label_7 与 label_lon 位置无重叠。

### 15.12 12-21 审计 P2 代码化：0x05 重试 + 模式标签即时反馈

- **问题**：`vTaskWifi` 中 `Uplink_Process` 先发 0x02 心跳、后发 0x05。翻 `screen_sw_mode` 那一轮若正好心跳到期，ESP32 先按旧 mode 回 0x84 再处理 0x05；STM32 收到旧 0x84 会让 `update_esp_mode_ui()` 把开关和「AI / 云端」标签拨回旧状态，直到下一次心跳（≤10 s）才纠正。另一问题：0x05 丢了没有任何重试，且标签要等 0x84 才变。
- **处理**：
  - `app_uplink.c` 待确认请求：发 0x05 后进入 pending（请求值 + 重试计数 + deadline）；收到相符 0x84 mode → 确认清除；每次等 1 s 超时未确认 → 重发 0x05（`UPLINK_MODE_SET_WAIT_MS=1000`，最多重发 `UPLINK_MODE_SET_MAX_RETRY=3` 次）；耗尽 → 清 pending，之后任何 0x84 都接受。
  - `app_downlink.c` 0x84 的 `mode` 先经 `Uplink_CheckEspModeReport()`：pending 期间不符者忽略（在途旧心跳回包），相符者确认。
  - `events_init.c` `screen_sw_mode` 事件：`lv_event_get_user_data(e)` 拿 `ui`，立即 `lv_label_set_text(screen_label_mode, "AI"/"云端")`，并调 `App_ModeUi_Invalidate()`。
  - `freertos_app.c` `update_esp_mode_ui()`：`Uplink_IsModePending()` 期间跳过；`s_mode_ui_dirty` 时（用户翻过开关）即使 mode 与上次显示相同也强制回写一次，请求失败/未连接时把开关+标签拨回实际模式。
- **配套**：ESP32 侧处理 0x05 成功后立即主动回一条 0x84 作为确认（已由审计会话同步 ESP32 侧），正常几十 ms 确认并停止重试。
- **验证**：EIDE 全量重建 0 Error / 0 Warning，Code=177668 RO=138736 RW=832 ZI=95048（未上机）。

---

## 十六、如何打开、编译与烧录

### 16.1 打开工程

Keil MDK 5.43 打开 `project/MDK(V5)/Project.uvprojx`，Target=`LVGL`，Device=`STM32F407VGTx`。

### 16.2 编译（Keil）

菜单 `Project → Build Target`（F7），或命令行 `D:\Keil_v5\UV4\UV4.exe -b Project.uvprojx -o build.log`；输出在 `project/MDK(V5)/Objects/`。

### 16.3 烧录

Keil `Flash → Download`（F8，CMSIS-DAP/ST-Link）；或用 `Objects/Project.hex` 经 STM32CubeProgrammer 烧录。

### 16.4 串口观察

- **USART1（PA9/PA10，115200）**：每秒 `Human:x SoilRaw:a,b,c`；DHT11 失败每 2 s 打 `[DHT11] err=N raw=...`。
- **UART5（PC12/PD2，115200）**：STM32↔ESP32 二进制帧（0xAA 0x55 … CRC16），不是明文 JSON 流。
- **USART3（PB10/PB11，9600）**：GPS NMEA 原始语句。

### 16.5 VS Code + EIDE（2026-12-19 起）

- 工作区：`project/MDK(V5)/Project.code-workspace`（VS Code 配置选 `STM32` profile）
- 配置：`.eide/eide.yml`（target `LVGL`，AC5）；`C_FLAGS/CXX_FLAGS` 必须含 `--no_multibyte_chars`
- 编译：EIDE 状态栏 Build，或 `Ctrl+Shift+B`；也可命令行 `unify_builder.exe -p build\LVGL\builder.params --rebuild`（全量约 8~19 秒）
- 产物：`project/MDK(V5)/build/LVGL/`（`Project.axf/.hex/.s19/.map`、`compile_commands.json`）
- 烧录：EIDE Flash（OpenOCD，interface cmsis-dap，target stm32f4x）
- IntelliSense：EIDE cpptools Provider；`incList` 含 `D:/Keil_v5/ARM/ARMCC/include`、`defineList` 含 `__CC_ARM`；**不要**设 `C_Cpp.default.compileCommands`
- 调试：F5 选 `Cortex Debug: OpenOCD (CMSIS-DAP)`（`launch.json` 已配，未接探针未实测）
- 改了 `eide.yml` 要 Reload Window；报 “Busy ! Please wait.” 时删 `build/LVGL/.lock`
- 若 CMake Tools 弹配置失败：工作区设置已将 `cmake.*` 全关；可对扩展选「禁用（工作区）」

---

## 十七、二次开发指南

### 17.1 新增一个传感器

1. `bsp/` 下新建 `BSP_xxx.c/.h`；`APP/` 下新建 `APP_xxx.h` 用函数指针结构体暴露接口。
2. `APP/APP.h` 包含新头文件；`APP_Init()` 中调用 `XXX.Init()`。
3. 在 `vTaskSensor` 中读取并更新全局变量/UI 标签（写 UI 用 `ui_set_label()`）。
4. 用 DMA/中断时确认中断优先级 ≥5 并使用 `FromISR` API；同时把源文件/包含路径加进 `Project.uvprojx` 与 `.eide/eide.yml`。

### 17.2 新增一个 RTOS 任务

```c
xTaskCreate(vTaskNew, "New_Task", 512, NULL, 4, NULL);
```

- 栈以 word 为单位，512 ≈ 2 KB；优先级 0~4（UI 任务为 3）。
- 访问 LVGL 必须走 `ui_set_label()`（或等价的持 `xGuiMutex` + `ui_ready && lcd_state` 判断）。

### 17.3 修改 UI

- 推荐用 GUI Guider 重新生成 `libraries/src/generated/`；手工改时在 `gui_guider.h` 的 `lv_ui` 加成员并在 `setup_scr_screen()` 创建。
- 中文文本必须用 `my_chinese_font`。

### 17.4 更换/扩展网关协议

- 当前 UART5 为二进制帧协议；扩展消息类型时在 `bsp_wifi_uart.h` 增类型常量，在 `app_downlink.c` / `app_uplink.c` 加处理与组帧，并同步 ESP32 侧 `gw_protocol.h`/`gw_link.cpp`。
- `WIFI.Receive / TransmitDMA / Printf` 接口保持不变，替换底层实现即可。

### 17.5 增加低功耗模式

- 当前“息屏”只关显示子系统；STOP/STANDBY 需处理 tick（tickless）、GPIO 电平/模拟输入、关闭未用外设时钟、RTC/EXTI 唤醒等。

---

## 十八、附录

### 18.1 关键全局变量

| 变量 | 定义位置 | 说明 |
|---|---|---|
| `lv_ui guider_ui` | `APP/APP.c` | GUI Guider 界面对象实例 |
| `volatile uint8_t lcd_state` | `APP/APP.c` | 1 亮屏 / 0 息屏 |
| `volatile uint8_t ui_ready` | `APP/freertos_app.c` | UI 初始化完成标志 |
| `SemaphoreHandle_t xGuiMutex` | `APP/freertos_app.c` | LVGL 互斥锁 |
| `g_env_temp / g_env_humi` | `APP/freertos_app.c` | 温度 / 湿度 |
| `g_env_soil[3]` | `APP/freertos_app.c` | 土壤湿度1/2/3 百分比 |
| `g_env_human` | `APP/freertos_app.c` | 人体红外位图（bit0=SR501-1，bit1=SR501-2） |
| `volatile uint8_t g_dma_ready` | `User/main.c` | LCD DMA 完成标志 |
| `g_dht11_err` / `g_dht11_raw[5]` | `bsp/BSP_dht11/BSP_dht11.c` | DHT11 失败原因码与原始字节 |
| `GPS_Dev` / `WIFI` / `UART` | 各自 BSP | GPS / UART5 / USART1 设备对象 |
| `LED` / `KEY` | 各自 BSP | LED / 按键对象 |
| `DHT11_Struct` | `bsp/BSP_dht11/BSP_dht11.c` | 温湿度对象 |
| `SOIL_Struct` | `bsp/BSP_SoilHumidity/BSP_SoilHumidity.c` | 土壤湿度对象（3 通道） |
| `HumanIR_Struct` | `bsp/BSP_HumanIR/BSP_HumanIR.c` | 人体红外对象（2 路） |
| `RELAY_Struct` | `bsp/BSP_relay/BSP_relay.c` | 继电器对象（5 路） |

### 18.2 中断优先级一览

| 中断 | 优先级 | 说明 |
|---|---|---|
| UART1 / UART5 / USART3 | 6 | IDLE 空闲中断 |
| LCD SPI DMA（DMA2_Stream3） | 5 | 刷屏完成 |
| 触摸 EXTI2 | 6 | 预留 |

### 18.3 任务优先级图

```text
优先级 4（最高业务优先级）
├── Key_Task      (256W)
├── Sensor_Task   (512W)
├── GPS_Task      (1024W)
└── Wifi_Task     (512W)

优先级 3
└── UI_Task       (1024W)

优先级 2
└── Timer Service Task（FreeRTOS 软件定时器）

优先级 0
└── IDLE Task
```

### 18.4 文件规模参考

| 部分 | 规模 |
|---|---|
| `APP/` 应用层 | 约 25 KB 源码 |
| `bsp/` 驱动层 | 约 85 KB 源码 |
| `libraries/src/generated/` | UI 与字体，约 1 MB（含 725 KB 中文字库） |
| `FreeRTOS/` | 内核源码约 800 KB |
| `Middlewares/LVGL/` | LVGL 8.2.0 全量源码 |

---

## 结语

这是一个分层的 **STM32F407 + FreeRTOS V11.3.0 + LVGL 8.2.0 + 多传感器 + GPS + ESP32 网关** 工程：应用层 / 驱动层 / 中间件 / 硬件分层清晰，设备接口统一为函数指针结构体；并发安全由 `xGuiMutex` + `ui_ready`/`lcd_state` 门槛保证；当前 0 Error / 0 Warning，Flash 约 307 KB。

后续优先事项：STM32↔ESP32 串口联调、实测土壤标定值、排查 DHT11 与 GPS、确认芯片型号与 LCD 按键电平。
