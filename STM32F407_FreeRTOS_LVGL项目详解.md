# STM32F407 FreeRTOS + LVGL 综合项目详解

> 分析对象：`C:\Users\PaleYonder\Desktop\FreeRTOS &LVGL_project 升级V11.3.0`
> 分析日期：2026-12-13
> 更新日期：2026-12-15（温湿度传感器由 SHT3x 更换为 DHT11）
> 文档性质：项目源码通读后的结构与实现说明（非官方 README）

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

这是一个面向 **STM32F407VET6** 的嵌入式综合项目模板，基于 **Keil MDK5 + STM32 标准外设库（StdPeriph）**，在 **FreeRTOS V11.3.0** 实时内核之上运行 **LVGL 8.2.0** 图形界面，驱动一块 **240×320 分辨率 SPI 触摸屏**。

系统实现的功能可以概括为四块：

1. **环境监测**：DHT11 温湿度、3 路土壤湿度（ADC1 扫描 + DMA）、2 路人体红外（SR501）；原光照传感器已停用。
2. **执行输出**：5 路继电器（PD0/PD1/PD3/PD4/PD5，推挽输出，低电平触发，上电默认释放）。
3. **GPS 定位**：DX-GP22 GNSS 模块，解析 NMEA 语句，显示日期、时间（UTC+8）、经纬度、速度，以及 GPS / 北斗 / GLONASS / 伽利略四大系统的卫星颗数。
4. **WiFi 上报（12-19 起对接 ESP32 网关）**：通过 UART5 按二进制帧协议（0xAA 0x55 + ver + type + seq + len + JSON + CRC16）向 ESP32 网关上报传感器数据与心跳，并接收执行器指令（0x81）等下行帧；旧版每秒一帧裸 JSON / 单字节命令已废弃。详见 10.10。
5. **触摸屏人机界面**：LVGL 界面显示传感器数据（顶部温度/湿度/土壤湿度1，底部 4 个标签显示土壤湿度2/3 与人体红外1/2 的 0/1），4 个开关控制继电器1~4（开=吸合 / 关=释放），右侧竖直滑块调节背光亮度；实体/LCD 按键可整屏息屏与唤醒。

文件夹名中的 **“升级 V11.3.0”** 指的是 FreeRTOS 内核升级到 **V11.3.0**——`FreeRTOS/tasks.c` 与 `FreeRTOS/include/task.h` 中均明确写有：

```c
#define tskKERNEL_VERSION_NUMBER "V11.3.0"
```

LVGL 的实际版本是 **8.2.0**（`Middlewares/LVGL/GUI/lvgl/lvgl.h` 中 `LVGL_VERSION_MAJOR 8`、`LVGL_VERSION_MINOR 2`、`LVGL_VERSION_PATCH 0`）。

---

## 二、快速信息卡

| 项目     | 内容                                                                              |
| ------ | ------------------------------------------------------------------------------- |
| 主控芯片   | STM32F407VETx（Cortex-M4F，512 KB Flash / 128 KB SRAM，100 引脚）                     |
| 工程模板   | `STM32F407_ProjectTemplate`                                                     |
| 开发环境   | Keil MDK-ARM Plus 5.43，ARMCC V5.06 update 7（AC5 编译器）                            |
| 构建系统   | Keil `.uvprojx`，同时存在 EIDE（`.eide/` + `build/`）配置                                |
| 固件库    | STM32F4xx 标准外设库（StdPeriph），非 HAL                                                |
| 实时操作系统 | FreeRTOS V11.3.0，抢占式调度，`heap_4` 内存管理                                            |
| GUI 框架 | LVGL 8.2.0，16 位色，UI 由 NXP GUI Guider 生成                                         |
| 显示     | 240×320 SPI TFT，SPI1 + DMA2_Stream3 刷屏，TIM4_CH3 PWM 调背光                         |
| 触摸     | FT6336 电容触摸，软件 I2C（PD10/PE13）+ EXTI 中断引脚 PE2                                    |
| 传感器    | DHT11（单总线 PB12）、土壤湿度×3（ADC1 IN1/IN10/IN13 → PA1/PC0/PC3）、人体红外×2（SR501，PC1/PC2）                              |
| 执行器    | 继电器×5（PD0/PD1/PD3/PD4/PD5，低电平触发）                                                 |
| 通信     | USART1 调试、UART5 WiFi、USART3 GPS                                                 |
| 当前编译状态 | 0 Error / 0 Warning                                                             |
| 固件占用   | Code 177,532 B + RO 138,020 B ≈ 308 KB Flash；RW 824 B + ZI 95,040 B ≈ 94 KB RAM |
| 构建时间   | 2026-12-19（`Objects/Project.axf`、`Project.hex`）                           |

---

## 三、目录结构

```text
FreeRTOS_LVGL_v11.3.0/
└── STM32F407_ProjectTemplate/
    ├── User/                         # 用户入口
    │   ├── main.c                    # 15 行入口：APP_Init() + while(1)
    │   └── my_chinese_font.c         # 约 725 KB 自定义中文点阵字库（12-17 重生成，含 土壤体）
    ├── APP/                          # 应用层（自写）
    │   ├── APP.c / APP.h             # 全局初始化、lv_ui 实例、lcd_state
    │   ├── freertos_app.c/.h         # 5 个 RTOS 任务与调度启动
    │   ├── APP_led.h / APP_key.h     # LED/按键 函数指针接口
    │   ├── APP_dht11.h               # DHT11 温湿度接口
    │   ├── APP_light.h               # 光照接口（已停用）
    │   ├── APP_SoilHumidity.h        # 土壤湿度接口（3 通道）
    │   ├── APP_HumanIR.h             # 人体红外接口（2 路）
    │   ├── APP_relay.h               # 继电器接口（5 路）
    │   ├── app_uplink.c/.h           # 12-19 新增：上行帧调度（传感器/心跳/ACK/执行结果）
    │   ├── app_downlink.c/.h         # 12-19 新增：下行帧处理（0x81 指令/0x82 对时/0x83 配置）
    │   ├── APP_uart.h / APP_wifi.h   # 串口/WiFi 接口
    │   ├── app_gps.h                 # GPS 数据模型 + 设备对象
    │   ├── APP_oled.h                # （遗留）OLED 接口，未实现/未编译
    │   ├── APP_ap3216c.h             # （遗留）AP3216C 接口，未实现/未编译
    │   └── APP_exti_key.h            # （遗留）外部按键接口，未实现/未编译
    ├── bsp/                          # 板级驱动层（自写）
    │   ├── BSP_lcd/                  # LCD：GPIO + SPI1 + DMA + TIM4 PWM
    │   ├── BSP_ft6336/               # 触摸：软件 I2C + EXTI + 休眠控制
    │   ├── BSP_dht11/                # DHT11 温湿度（单总线 PB12）
    │   ├── BSP_light/                # 光照（ADC1+DMA），12-17 起已停用，文件保留未初始化
    │   ├── BSP_SoilHumidity/         # 土壤湿度（ADC1 3 通道扫描 + DMA2_Stream0）
    │   ├── BSP_HumanIR/              # 人体红外（GPIO 输入 ×2：PC1/PC2）
    │   ├── BSP_relay/                # 继电器 ×5（PD0/PD1/PD3/PD4/PD5）
    │   ├── BSP_led/ BSP_key/         # LED、按键
    │   ├── BSP_UART/                 # USART1 调试串口
    │   ├── BSP_wifi/                 # UART5 WiFi 串口
    │   ├── BSP_wifi_uart/            # 12-19 新增：STM32↔ESP32 帧协议（CRC16/组帧/解析状态机）
    │   ├── bsp_gps/                  # USART3 GPS + DMA + NMEA 解析
    │   └── BSP_delay/                # 延时
    ├── libraries/
    │   ├── CMSIS/                    # Cortex-M4 CMSIS + 启动文件
    │   ├── STM32F4xx_StdPeriph_Driver/ # ST 标准外设库
    │   └── src/
    │       ├── generated/            # GUI Guider 生成：界面/事件/字体
    │       │   ├── gui_guider.c/.h
    │       │   ├── setup_scr_screen.c
    │       │   ├── events_init.c/.h
    │       │   ├── widgets_init.c/.h
    │       │   └── guider_fonts/ guider_customer_fonts/ images/
    │       ├── custom/               # GUI Guider 自定义层
    │       └── main.c                # GUI Guider PC 模拟器入口（不参与 MCU 编译）
    ├── Middlewares/LVGL/
    │   ├── GUI/lvgl/                 # LVGL 8.2.0 源码 + lv_conf.h
    │   ├── GUI/lvgl/examples/porting # lv_port_disp_template / lv_port_indev_template
    │   └── GUI_APP/demos/            # 官方 demo（benchmark/music/stress/keypad…）
    ├── FreeRTOS/
    │   ├── tasks.c / queue.c / timers.c / event_groups.c / stream_buffer.c / list.c
    │   ├── include/                  # 内核头文件 + FreeRTOSConfig.h
    │   └── portable/
    │       ├── RVDS/ARM_CM4F/        # Cortex-M4F 端口（port.c）
    │       └── MemMang/heap_4.c      # 堆管理方案 4
    ├── module/
    │   ├── stm32f4xx_conf.h          # 标准库外设裁剪配置
    │   ├── stm32f4xx_it.c/.h         # 中断向量服务函数
    ├── project/MDK(V5)/
    │   ├── Project.uvprojx           # Keil 工程（Target: LVGL）
    │   ├── Project.uvoptx / .uvguix.*# 调试与界面布局
    │   ├── .eide/ .vscode/           # EIDE / VS Code 配置
    │   ├── .pack/Keil/STM32F4xx_DFP.2.17.1/  # 器件包
    │   ├── Objects/                  # 编译产物（.axf/.hex/.map/.lst）
    │   ├── Listings/                 # 映射与列表文件
    │   └── build/                    # EIDE 构建缓存
    ├── docs/
    │   ├── STM32_ADC_DMA_AI对话公式手册.md
    │   └── STM32_ADC_DMA_AI对话公式手册.xlsx
    ├── ADC_Resource_Table.xlsx       # ADC 资源与 DMA 映射表
    └── 配置使用情况.xlsx              # 全项目 GPIO/ADC/SPI/USART/I2C/DMA/TIM/EXTI 总表
```

---

## 四、技术栈与版本

| 层次 | 组件 | 版本 / 配置 |
|---|---|---|
| 硬件 | STM32F407VETx | Cortex-M4F，168 MHz 最大主频 |
| 启动 | `startup_stm32f40xx.s` | ARM 汇编启动文件 |
| 固件库 | STM32F4xx StdPeriph | 编译宏 `USE_STDPERIPH_DRIVER, STM32F40_41xxx, NDEBUG` |
| RTOS | FreeRTOS | **V11.3.0**，`heap_4`，tick 1000 Hz，最大优先级 5 |
| GUI | LVGL | **8.2.0**，16 bpp，32 KB 内存池 |
| UI 生成 | NXP GUI Guider | 生成 `gui_guider` / `setup_scr_screen` / `events_init` |
| 编译器 | ARMCC | V5.06 update 7（AC5），C99，优化等级 -O3 |
| 工程 | Keil MDK | 5.43，器件包 STM32F4xx_DFP 2.17.1 |
| 字体 | `my_chinese_font.c` | 自定义中文点阵字库（约 725 KB 源码，12-17 用 lv_font_conv 重新生成） |

---

## 五、系统架构

项目采用清晰的三层结构：

```text
┌──────────────────────────────────────────────────────────────┐
│  应用层 APP/                                                │
│  APP_Init()  freertos_app.c（5 个任务）  guider_ui 界面对象  │
├──────────────────────────────────────────────────────────────┤
│  板级驱动层 bsp/                                             │
│  LCD  FT6336  DHT11  土壤×3  人体红外×2  继电器×5  LED  KEY  │
│  UART  WiFi  GPS                                             │
├──────────────────────────────────────────────────────────────┤
│  中间件 / 系统层                                             │
│  FreeRTOS V11.3.0   LVGL 8.2.0   StdPeriph   CMSIS           │
├──────────────────────────────────────────────────────────────┤
│  硬件层 STM32F407VET6 + 外设模块                              │
└──────────────────────────────────────────────────────────────┘
```

应用层通过**函数指针结构体**实现面向对象式封装，例如：

```c
typedef struct {
    LED_Init    Init;
    LED_Control On;
    LED_Control Off;
    LED_Control Toggle;
} LED_TypeDef;

extern const LED_TypeDef LED;
```

调用形式统一为 `LED.On(LED1)`、`DHT11_Struct.Data(&t, &h)`、`GPS_Dev.WaitForNewData(...)`、`WIFI.Printf(...)`，业务代码不直接依赖底层寄存器细节。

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

`APP_Init()`（`APP/APP.c`）按以下顺序执行：

1. **中断分组**：`NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4)`，4 位抢占优先级、0 位子优先级，符合 FreeRTOS 要求。
2. **HMI 硬件**：`LCD_Init()` → `LED.Init()` → `KEY.Init()`。
3. **传感器**：`DHT11_Struct.Init()` → `LIGHT_Struct.Init()` → `SOIL_Struct.Init()` → `HumanIR_Struct.Init()`。
4. **通信外设**：`UART.Init(115200)` → `GPS_Dev.Init(9600)` → `WIFI.Init(115200)`。
5. **LVGL**：`lv_init()` → `lv_port_disp_init()` → `lv_port_indev_init()` → `events_init(&guider_ui)`。
6. **RTOS 启动**：`FreeRTOS_App_Init()` 创建互斥锁与 5 个任务，调用 `vTaskStartScheduler()`。

> 注意：`vTaskStartScheduler()` 一旦成功启动，MCU 控制权交给调度器，`APP_Init()` 之后的代码不会再执行；`main()` 中的 `while(1)` 实际是“调度器启动失败时”的兜底。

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
| `configUSE_MUTEXES` | 1 | 启用互斥锁 |
| `configUSE_RECURSIVE_MUTEXES` | 1 | 启用递归互斥锁 |
| `configUSE_COUNTING_SEMAPHORES` | 1 | 启用计数信号量 |
| `configUSE_TIMERS` | 1 | 启用软件定时器 |
| `configCHECK_FOR_STACK_OVERFLOW` | 0 | 未开启栈溢出检测 |
| `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY` | 5 | 中断优先级 ≥5 才能调用 FromISR API |

### 7.2 任务列表（`APP/freertos_app.c`）

| 任务函数 | 名称 | 优先级 | 栈（字） | 栈（约） | 周期/阻塞 | 职责 |
|---|---|---|---|---|---|---|
| `vTaskUI` | UI_Task | 3 | 1024 | 4 KB | 10 ms | 首次 `setup_ui()`；循环调用 `lv_timer_handler()` |
| `vTaskKey` | Key_Task | 4 | 256 | 1 KB | 20 ms | 扫描按键 1~5，控制 LED 与息屏/亮屏 |
| `vTaskSensor` | Sensor_Task | 4 | 512 | 2 KB | 20 ms | 读 DHT11 / 3 路土壤湿度 / 2 路人体红外并刷新 UI |
| `vTaskGPS` | GPS_Task | 4 | 1024 | 4 KB | 1.5 s 超时 | 等待并解析 GPS 数据，刷新 UI |
| `vTaskWifi` | Wifi_Task | 4 | 512 | 2 KB | 10 ms 轮询 + 1 s 上报 | WiFi 命令接收与 JSON 上报 |

> 栈大小参数在 Cortex-M 上以 **word（4 字节）** 为单位，因此 1024 表示约 4 KB。

### 7.3 任务间同步与共享数据

全局共享变量定义在 `freertos_app.c`：

```c
volatile float    g_env_temp;    // 温度
volatile float    g_env_humi;    // 湿度
volatile float    g_env_soil[3]; // 土壤湿度百分比（0/1/2 对应 土壤湿度1/2/3）
volatile uint8_t  g_env_human;   // 人体红外状态：bit0 = SR501-1，bit1 = SR501-2
```

同步机制：

| 机制 | 句柄 | 保护对象 |
|---|---|---|
| 互斥锁 | `xGuiMutex` | LVGL 所有 UI 操作（LVGL 非线程安全） |
| 二值信号量 | GPS 内部信号量 | USART3 IDLE 帧接收完成 |
| 二值信号量 | UART/WiFi 内部信号量 | IDLE 帧接收完成 |

> 土壤湿度改为 ADC1 扫描 + DMA 连续搬运后，原来的 ADC EOC 中断与 `xSoilAdcSem` 已删除。

**UI 刷新保护**采用“双重门槛”：

```c
if (ui_ready == 1 && lcd_state == 1)   // 界面已建好 + 屏幕亮着
{
    if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
    {
        lv_label_set_text(...);
        xSemaphoreGive(xGuiMutex);
    }
}
```

- `ui_ready`：只有 `setup_ui()` 执行完成后才置 1，防止任务在控件创建前访问空指针。
- `lcd_state`：1 亮屏 / 0 息屏，息屏时数据任务不抢锁、不刷屏，UI 任务也不跑 `lv_timer_handler()`。

---

## 八、LVGL 与 GUI 设计

### 8.1 LVGL 配置（`lv_conf.h`）

| 配置 | 值 | 说明 |
|---|---|---|
| `LV_COLOR_DEPTH` | 16 | RGB565 |
| `LV_MEM_CUSTOM` | 0 | 使用 LVGL 内置内存池 |
| `LV_MEM_SIZE` | 32 KB | LVGL 动态内存 |
| `LV_DISP_DEF_REFR_PERIOD` | 30 ms | 默认刷新周期 |
| `LV_INDEV_DEF_READ_PERIOD` | 5 ms | 输入设备读取周期 |
| `LV_TICK_CUSTOM` | 1 | tick 来自 `xTaskGetTickCount()` |
| `LV_USE_GPU_STM32_DMA2D` | 0 | 未使用 DMA2D |
| `LV_USE_LOG` | 0 | 关闭日志 |

显示缓冲（`lv_port_disp_template.c`）：

```c
#define MY_DISP_HOR_RES 240
#define MY_DISP_VER_RES 320
static lv_color_t buf_1[240 * 40];   // 40 行单缓冲
```

刷屏链路：`disp_flush()` → 等待 `g_dma_ready` → `LCD_Fill_DMA()` → DMA2_Stream3 传输完成中断 → `LCD_DMA_TC_Callback()` 置位 → `lv_disp_flush_ready()`。

### 8.2 界面布局（`setup_scr_screen.c`）

屏幕 240×320，背景为 `#7bc1f5 → #8761a4` 横向渐变。

| 区域 | 控件 | 位置 | 内容 |
|---|---|---|---|
| 左上 | `screen_label_5/6/7` | (4,4)(4,22)(4,40) | 固定文本：温度: / 湿度: / 土壤1: |
| 左上 | `screen_label_temp/humi/light` | x=75，y=4/22/40 | 实时数值：温度 / 湿度 / 土壤湿度1（0~100） |
| 中部 | `screen_label_lat/lon` | y=58/76 | 原 GPS 纬度/经度占位（默认 Text）→ 现显示 土壤2 / 土壤3 |
| 中部 | `screen_label_speed/date` | y=94/112 | 原 GPS 地面速率/日期占位 → 现显示 人体1 / 人体2（0/1） |
| 中部 | `screen_label_time` | y=130 | 时间（GPS 无数据时显示“状态: 模块无响应”） |
| 中部 | `screen_label_gps/bds/glo/gal/sats` | y=146~210 | 四大卫星系统颗数 + 总数 |
| 底部 | `screen_sw_1/2/3/4` | y=253，x=10/67/124/181 | 4 个开关，控制继电器1~4（12-19 起） |
| 底部 | `screen_label_1/2/3/4` | y=283，58×17，x=4/61/118/175 | 文字「继电器1~4」（12-19 改为中文字库 `my_chinese_font`） |
| 底部 | `screen_label_esp` | (4,230)，200×18 | 12-19 新增：ESP32 连接状态「ESP32: 未连接 / 连接正常 / 连接断开」 |
| 右侧 | `screen_slider_1` | (215,40)，6×170 | 背光滑块，范围 50~1000，默认 500 |

> 12-17 改造：`screen_label_7` 原「光照:」，现「土壤1:」并显示土壤湿度1数值；原本显示 “Text” 的 4 个 GPS 占位标签（lat/lon/speed/date）改为显示 土壤2: n / 土壤3: n / 人体1: n / 人体2: n；底部 Led1~4 标签保持原样。GPS 任务不再写 lat/lon/speed/date 这四项。
> 12-19 改造：底部 4 个开关**只控制继电器1~4**（开=吸合 / 关=释放），不再控制 LED1~4；底部 4 个标签由 Led1~Led4 改为「继电器1~4」（字号 16px，标签加宽到 58×17 并对齐开关中心）。继电器5 仍只能经 WiFi 命令（`0x09`/`0x99`）控制。
> 12-19 追加：卫星总数标签下方 (4,230) 新增 `screen_label_esp`，由 `vTaskWifi` 按 `Uplink_GetLinkState()` 刷新：未收到过有效帧 →「ESP32: 未连接」；在线（3 个心跳周期内有有效帧）→「ESP32: 连接正常」；曾连接后超时 →「ESP32: 连接断开」。字库缺「已/等」字形，故用「连接正常」表述。

### 8.3 事件绑定（`events_init.c`）

| 控件 | 事件 | 动作 |
|---|---|---|
| `screen_sw_1` | `LV_EVENT_VALUE_CHANGED` | 开关 ON→`RELAY_Struct.On(0)`、OFF→`Off(0)`（继电器1） |
| `screen_sw_2` | `LV_EVENT_VALUE_CHANGED` | 开关 ON→`RELAY_Struct.On(1)`、OFF→`Off(1)`（继电器2） |
| `screen_sw_3` | `LV_EVENT_VALUE_CHANGED` | 开关 ON→`RELAY_Struct.On(2)`、OFF→`Off(2)`（继电器3） |
| `screen_sw_4` | `LV_EVENT_VALUE_CHANGED` | 开关 ON→`RELAY_Struct.On(3)`、OFF→`Off(3)`（继电器4） |
| `screen_slider_1` | `LV_EVENT_VALUE_CHANGED` | `LCD_SetBrightness(value)` |

真正的绑定函数是 `events_init_screen(ui)`，在 `setup_scr_screen()` 末尾调用；`events_init(ui)` 为空函数，属于 GUI Guider 生成框架的保留入口。

### 8.4 中文字体

LVGL 自带 Montserrat 不含中文，工程通过 `LV_FONT_DECLARE(my_chinese_font)` 使用 `User/my_chinese_font.c` 中的自定义点阵字库。所有中文标签都显式设置：

```c
lv_obj_set_style_text_font(ui->screen_label_xxx, &my_chinese_font, 0);
```

`my_chinese_font.c` 约 725 KB，是固件 RO 数据的主要来源之一。

12-17 因界面需要显示「土壤」「人体」，原字库缺 `土/壤/体` 三个字形，用 `lv_font_conv 1.5.3` + `C:\Windows\Fonts\simhei.ttf` 按原参数（16 px、bpp8、no-compress）重新生成（符号表 = 原表 + 土壤体），文件由 795,154 → 724,978 字节。

---

## 九、硬件资源与引脚分配

数据来源：`配置使用情况23.xlsx`（2026-12-17 新版端口方案）与各 BSP 头文件交叉核对。

### 9.1 GPIO 总表

| 序号 | 外设 | 端口 | 引脚 | 功能 | 工作模式 | 备注 |
|---|---|---|---|---|---|---|
| 1 | 人体红外1（SR501） | GPIOC | PC1 | 信号输入 | 输入，下拉 | 检测到人输出高电平 |
| 2 | 人体红外2（SR501） | GPIOC | PC2 | 信号输入 | 输入，下拉 | 同上 |
| 3 | 土壤湿度1 | GPIOA | PA1 | 模拟输入 | 模拟模式 AN | ADC1_IN1 |
| 4 | 土壤湿度2 | GPIOC | PC0 | 模拟输入 | 模拟模式 AN | ADC1_IN10 |
| 5 | 土壤湿度3 | GPIOC | PC3 | 模拟输入 | 模拟模式 AN | ADC1_IN13 |
| 6 | 继电器1 | GPIOD | PD0 | 控制输出 | 推挽输出 | 低电平触发，上电默认高（不吸合） |
| 7 | 继电器2 | GPIOD | PD1 | 控制输出 | 推挽输出 | 同上 |
| 8 | 继电器3 | GPIOD | PD3 | 控制输出 | 推挽输出 | 同上；PD2 已被 UART5_RX 占用 |
| 9 | 继电器4 | GPIOD | PD4 | 控制输出 | 推挽输出 | 同上 |
| 10 | 继电器5 | GPIOD | PD5 | 控制输出 | 推挽输出 | 同上 |
| 11 | DHT11 | GPIOB | PB12 | DATA | 开漏输出/上拉输入 | 单总线，4.7kΩ 上拉 |
| 12 | WiFi TX | GPIOC | PC12 | TX | AF_UART5 | 115200 |
| 13 | WiFi RX | GPIOD | PD2 | RX | AF_UART5 | DMA 接收 |
| 14 | GPS TX | GPIOB | PB10 | TX | AF_USART3 | 9600 |
| 15 | GPS RX | GPIOB | PB11 | RX | AF_USART3 | DMA 接收 |
| 16 | LCD SCK | GPIOA | PA5 | SPI1 时钟 | AF_SPI1 | — |
| 17 | LCD MOSI | GPIOB | PB5 | SPI1 数据 | AF_SPI1 | 单向发送 |
| 18 | LCD CS | GPIOE | PE14 | 片选 | 推挽输出 | 低有效 |
| 19 | LCD DC | GPIOD | PD14 | 数据/命令 | 推挽输出 | — |
| 20 | LCD RST | GPIOE | PE1 | 复位 | 推挽输出 | — |
| 21 | LCD 背光 | GPIOB | PB8 | PWM | AF_TIM4 | TIM4_CH3，1 kHz |
| 22~25 | LED1~4 | GPIOE | PE4/PE5/PE6/PE7 | 推挽输出 | 无上下拉 | 高电平点亮 |
| 26~29 | KEY1~4 | GPIOE | PE9/PE10/PE11/PE12 | 输入 | 无上下拉 | 代码按高电平按下判断 |
| 30 | LCD_KEY1 | GPIOA | PA0 | 输入 | 上拉 | 对应键值 5 |
| 31 | LCD_KEY2 | GPIOE | PE8 | 输入 | 上拉 | 对应键值 6（任务未使用） |
| 32 | LCD_KEY3 | GPIOC | PC13 | 输入 | 上拉 | 对应键值 7（任务未使用） |
| 33 | 触摸 FT6336 | GPIOD | PD10 | SCL | 推挽输出 | 软件 I2C |
| 34 | 触摸 FT6336 | GPIOE | PE13 | SDA | 开漏输出 | 软件 I2C |
| 35 | 触摸 FT6336 | GPIOE | PE2 | INT | 输入上拉 | EXTI2 下降沿 |
| 36 | 串口调试 TX | GPIOA | PA9 | TX | AF_USART1 | 115200 |
| 37 | 串口调试 RX | GPIOA | PA10 | RX | AF_USART1 | DMA 接收 |
| — | （空闲） | GPIOB | PB7、PB1、PB6 | — | — | 原 SHT3x/旧 DHT11/旧土壤引脚，已释放 |
| — | （停用） | GPIOC | PC0 | 光照 | — | 12-17 起 PC0 改作土壤湿度2，光照不再初始化 |

### 9.2 ADC 分配

| 传感器 | ADC | 通道 | 引脚 | 模式 | DMA |
|---|---|---|---|---|---|
| 土壤湿度1 | ADC1 | IN1 | PA1 | 扫描/连续转换 | DMA2_Stream0_Channel0，循环搬运 3 值数组 |
| 土壤湿度2 | ADC1 | IN10 | PC0 | 扫描/连续转换 | 同上 |
| 土壤湿度3 | ADC1 | IN13 | PC3 | 扫描/连续转换 | 同上 |

> 原光照（ADC1_IN10）已停用；原土壤（ADC2_IN9/PB1 + EOC 中断 + 信号量）已在 12-17 改造中删除。

### 9.3 DMA 分配

| 控制器 | Stream | Channel | 外设 | 方向 | 模式 | 用途 |
|---|---|---|---|---|---|---|
| DMA2 | Stream0 | Ch0 | ADC1 | 外设→内存 | 循环 | 土壤湿度 3 通道采样 |
| DMA2 | Stream2 | Ch4 | USART1 | 外设→内存 | 正常 | 调试串口接收 |
| DMA2 | Stream3 | Ch3 | SPI1 | 内存→外设 | 正常 | LCD 刷屏 |
| DMA2 | Stream7 | Ch4 | USART1 | 内存→外设 | 正常 | 调试串口发送 |
| DMA1 | Stream0 | Ch4 | UART5 | 外设→内存 | 正常 | WiFi 接收 |
| DMA1 | Stream1 | Ch4 | USART3 | 外设→内存 | 正常 | GPS 接收 |
| DMA1 | Stream7 | Ch4 | UART5 | 内存→外设 | 正常 | WiFi 发送 |

### 9.4 其他外设

| 外设 | 配置 | 用途 |
|---|---|---|
| SPI1 | 主机，仅发送（1-Line TX），8 位，CPOL=0，CPHA=1，预分频 2 | LCD 数据 |
| TIM4_CH3 | PB8，1 kHz PWM | LCD 背光亮度 |
| EXTI2 | PE2，下降沿 | FT6336 触摸中断引脚 |
| 单总线 | PB12，开漏输出/上拉输入，DWT 周期计数器计时 | DHT11 温湿度 |
| 软件 I2C | PD10/PE13，约 100 kHz | FT6336，地址 0x70 |
| 继电器 GPIO | PD0/PD1/PD3/PD4/PD5，推挽输出，低电平触发 | 5 路继电器 |

---

## 十、各外设驱动详解

### 10.1 LCD 与背光（`BSP_lcd.c/.h`）

- **引脚宏**：`LCD_CS` → PE14，`LCD_DC` → PD14，`LCD_RST` → PE1。
- **SPI1**：主机、单向发送（`SPI_Direction_1Line_Tx`）、8 位、`SPI_BaudRatePrescaler_2`。
- **DMA 刷屏**：`LCD_Fill_DMA(x1,y1,x2,y2,color_p)` 设置窗口后，用 DMA2_Stream3_Channel3 把像素数据搬到 SPI1->DR。
- **完成通知**：DMA 传输完成中断调用 `LCD_DMA_TC_Callback()`，把 `g_dma_ready` 置 1。
- **背光**：TIM4_CH3（PB8）输出 1 kHz PWM，`LCD_SetBrightness(uint16_t)` 通过 `TIM_SetCompare3()` 修改占空比；UI 滑块范围 50~1000。
- **息屏**：`LCD_Backlight_Off()` 把占空比写 0。

### 10.2 触摸 FT6336（`BSP_ft6336.c/.h`）

- **接口**：软件模拟 I2C，SCL=PD10，SDA=PE13，从机地址 `0x70`。
- **寄存器**：读 `0x02` 获取触摸点数/状态，读 `0x03` 起获取 X/Y 坐标。
- **中断**：PE2 / EXTI2 下降沿，`FT6336_EXTI_Callback()` 为 `__weak` 预留接口。
- **低功耗**：`FT6336_Close()` 向 PMODE 寄存器 `0xA5` 写 `0x03` 进入深度休眠，并把引脚切为模拟输入；`FT6336_WakeUp()` 恢复。
- **LVGL 输入**：`lv_port_indev_template.c` 注册 `LV_INDEV_TYPE_POINTER`，`read_cb` 中调用 `FT6336_ReadTouch()`，每 5 ms 读取一次。

### 10.3 DHT11 温湿度（`BSP_dht11.c/.h`）

- **接口**：单总线，DATA=PB12；开漏输出 + 上拉（外部 4.7kΩ 上拉，模块通常自带）。
- **通信流程**：主机拉低 ≥18 ms（代码 `vTaskDelay(20 ms)`）→ 释放总线 → DHT11 应答低 ~83 µs + 高 ~87 µs → 40 bit 数据（每位 50~58 µs 低电平 + 高电平，0 约 24 µs / 1 约 71 µs），高位在前。
- **数据格式**：`湿度整数, 湿度小数, 温度整数, 温度低字节`（bit7 为符号位，bit6~0 为小数）+ 1 字节校验（前 4 字节之和的低 8 位）。
- **微秒计时**：DWT 周期计数器（`DWT->CYCCNT`，`1 µs = SystemCoreClock/1000000` 个周期）；位读取阶段用 `taskENTER_CRITICAL()` 关中断保护（约 4 ms）。12-17 晚把 `taskENTER_CRITICAL()` 提前到 `DHT11_Pin_Input()`（释放总线）之前，避免释放瞬间被 SysTick/任务调度打断。
- **空闲电平检查**：起始前先切输入上拉读一次总线，正常应为高；若为空闲低电平则记 `g_dht11_err = 1`（仍继续发起始信号）。
- **诊断**（12-17 晚加）：`g_dht11_err` 失败原因码（0 成功；1 空闲为低；2 等应答低电平超时；3/4 应答高/低结束超时；5 数据位超时；6 校验失败），`g_dht11_raw[5]` 最近一次读到的 5 个原始字节；`DHT11_DEBUG = 1` 时 `vTaskSensor` 失败后约每 2 s 经 UART1 打一行 `[DHT11] err=N raw=xx xx xx xx xx`，调到 0 可关。
- **采样周期**：数据手册要求两次通信间隔 ≥2 s、上电后等待 2 s。驱动内部用 `xTaskGetTickCount()` 限制：2 s 内直接返回上次缓存值，`vTaskSensor` 仍可按 20 ms 轮询。
- **数据换算**：

```c
humi = raw[0] + raw[1] * 0.1f;                  // %RH
temp = raw[2] + (raw[3] & 0x7F) * 0.1f;         // ℃
if (raw[3] & 0x80) temp = -temp;                // bit7 为负温度符号位
```

### 10.4 光照传感器（`BSP_light.c`）——已停用

- **原硬件**：PC0 / ADC1_IN10，模拟输入。
- **原采样**：ADC1 连续转换 + DMA2_Stream0_Channel0 循环模式。
- **12-17 起**：`配置使用情况23.xlsx` 把 PC0/ADC1_IN10 分配给「土壤湿度2」，且表格未列光照传感器；`APP_Init()` 不再调用 `LIGHT_Struct.Init()`，`vTaskSensor` 不再读取光照，UI 的 `screen_label_7` 改为「土壤1:」。`BSP_light.c/.h` 与 `APP_light.h` 文件保留但仍参与编译（未被调用）。

### 10.5 土壤湿度（`BSP_SoilHumidity.c/.h`）

- **硬件**：3 路 — 土壤湿度1 = PA1 / ADC1_IN1，土壤湿度2 = PC0 / ADC1_IN10，土壤湿度3 = PC3 / ADC1_IN13，均模拟输入。
- **采样方式**：ADC1 扫描模式（3 个 Rank：IN1 → IN10 → IN13）+ 连续转换 + DMA2_Stream0_Channel0 循环搬运，DMA 内存地址递增，缓冲区为 `Soil_ADC_Value[3]`，始终保存三路最新值。
- **接口**：`SOIL_Struct.GetPercent(uint8_t channel)`（0~100%），`SOIL_Struct.GetRaw(uint8_t channel)`（ADC 原始值 0~4095，标定用）；`channel = 0/1/2` 对应土壤湿度1/2/3。
- **百分比（12-17 晚改为两点线性标定）**：`percent = (raw - dry) * 100 / (wet - dry)`，结果截断到 0~100。每路干点/湿点宏 `SOIL_CAL_DRY_1~3`、`SOIL_CAL_WET_1~3` 定义在 `BSP_SoilHumidity.h`，默认 `4095 / 1500` 只是占位值（常见探头越湿 ADC 越小，干点 > 湿点；方向相反就把两值对调）。
- **标定方法**：看 UART1(115200) 每秒打印的 `SoilRaw:a,b,c` 原始值——探头放空气中记下该通道数填 `SOIL_CAL_DRY_x`，探头浸水记下该通道数填 `SOIL_CAL_WET_x`；改完重新编译即可。

### 10.6 人体红外（`BSP_HumanIR.c/.h`）

- **硬件**：2 路 SR501 — SR501-1 = PC1，SR501-2 = PC2，GPIO 输入模式、内部下拉；检测到人时输出高电平。
- **接口**：`HumanIR_Struct.Init()`、`HumanIR_Struct.Get(uint8_t index)`，`index = 0/1`，返回 0/1（1 = 检测到人）。
- **使用**：传感器任务读取后把两路合成一个 bitmask 写入 `g_env_human`（bit0 = SR501-1，bit1 = SR501-2），通过 WiFi JSON 上报，并通过调试串口打印 `Human:%d SoilRaw:a,b,c`。

### 10.7 继电器（`BSP_relay.c/.h`）

- **硬件**：5 路 — 继电器1~5 = PD0 / PD1 / PD3 / PD4 / PD5（PD2 已被 UART5_RX 占用，跳过），推挽输出。
- **触发逻辑**：低电平触发（写 0 吸合，写 1 释放）；`Relay_Init()` 先把 5 个引脚置高电平（无效电平）再切换为推挽输出，避免复位/上电期间误吸合。
- **接口**：`RELAY_Struct.Init() / On(index) / Off(index) / Toggle(index) / Get(index)`，`index = 0~4` 对应继电器 1~5；`Get()` 返回 1 表示吸合。
- **当前调用**：`APP_Init()` 中调用 `RELAY_Struct.Init()` 后默认 5 路全部释放；12-17 晚起接入 **WiFi 下行字节命令**（`0x05~0x09` 吸合、`0x55~0x99` 释放，见 10.10），上行 JSON 新增 `Relay` 位图字段（bit0~bit4 = 继电器1~5）；12-19 起屏幕底部 4 个开关（`screen_sw_1~4`）只控制继电器1~4（开=吸合 / 关=释放，见 8.3），硬件按键 KEY1~4 仍只翻转 LED1~4。

### 10.8 LED 与按键（`BSP_led.c`、`BSP_key.c`）

**LED**：

- PE4~PE7 推挽输出，无上下拉，高电平点亮。
- 提供 `Init / On / Off / Toggle` 四个函数指针接口。

**按键**：

- KEY1~KEY4：PE9~PE12，输入，无上下拉，`Scan()` 按**高电平**判断按下。
- LCD_KEY1~3：PA0 / PE8 / PC13，设计为低电平按下，键值 5/6/7。
- 防抖：静态状态机 `key_state`，只在“从未按下→按下”的边沿返回一次键值。

**任务中的映射**：

| 键值 | 动作 |
|---|---|
| 1~4 | 翻转 LED1~LED4 |
| 5 | 整屏息屏/亮屏（同时休眠/唤醒触摸、关/开背光） |
| 6、7 | 驱动实现了，但 `vTaskKey` 未处理 |

### 10.9 调试串口 UART1（`BSP_UART.c`、`APP_uart.h`）

- PA9/PA10，115200。
- DMA 收发 + IDLE 空闲中断 + 信号量，提供 `Init / Receive / TransmitDMA / Printf` 接口。
- 当前主要用于 `Human:%d SoilRaw:a,b,c` 每秒调试输出（另：DHT11 诊断开时失败每 2 s 打 `[DHT11] err=N raw=...`）。

### 10.10 WiFi 串口与 STM32↔ESP32 帧协议（`BSP_wifi.c`、`BSP_wifi_uart/`、`app_uplink`、`app_downlink`）

- **硬件**：UART5，TX=PC12，RX=PD2，115200 8N1；DMA RX=DMA1_Stream0_Channel4，TX=DMA1_Stream7_Channel4，均配合 IDLE 中断与信号量。
- **12-19 起**：不再发裸 JSON / 不收单字节命令，改为按《新大陆云平台网关接入需求文档》7.1 的**二进制帧协议**与 ESP32 网关通信；旧版纯透传 JSON 与单字节命令（0x01~0x09 / 0x55~0x99）已废弃。
- **帧格式**（多字节整数大端；CRC16 覆盖 ver~payload，低字节在前）：

| 字段 | 长度 | 说明 |
|---|---|---|
| 帧头 | 2 B | `0xAA 0x55` |
| 版本 | 1 B | `0x01` |
| 类型 | 1 B | 见下表 |
| 序号 | 2 B | 0~65535 循环；ACK 沿用下行指令帧的 seq |
| 载荷长度 | 2 B | 0~1024 |
| 载荷 | N B | JSON（UTF-8），解析缓冲末尾补 `\0` 供最简字段扫描 |
| CRC16 | 2 B | CRC-16/MODBUS（初值 0xFFFF，多项式 0xA001），覆盖 版本~载荷 |

- **消息类型**：

| 类型 | 方向 | 名称 | STM32 侧处理 |
|---|---|---|---|
| `0x01` | STM32→ESP32 | 传感器数据 | 周期 5 s + 变化立即上报（最小间隔 200 ms） |
| `0x02` | STM32→ESP32 | 心跳/状态 | 每 10 s：`{"state":1,"relay":位图,"fw":"1.0.0","uptime":秒}` |
| `0x03` | STM32→ESP32 | 指令应答 | `{"cmd_id":"...","result":0}`（seq 沿用指令帧） |
| `0x04` | STM32→ESP32 | 执行结果 | 执行成功后发：`{"ts":..,"cmd_id":..,"ch":..,"action":"..","result":0,"state":..}` |
| `0x81` | ESP32→STM32 | 执行器指令 | `{"cmd_id":"..","ch":1~5 或 0=全部,"action":"on/off/toggle","duration_ms":0}` |
| `0x82` | ESP32→STM32 | 时间同步 | `{"ts":Unix秒}`，校准 `Uplink_GetTime()`（未同步时 ts=0） |
| `0x83` | ESP32→STM32 | 配置下发 | `{"report_ms":..,"heartbeat_ms":..}`，限幅后生效，回 ACK |
| `0x84` | ESP32→STM32 | 心跳应答 | 刷新链路状态（不额外回复） |

- **STM32 上行传感器帧示例**：

```json
{"ts":1766000000,"dev":"stm32f407-01","sensors":{"temp":26.4,"humi":58.2,"soil1":45,"soil2":38,"soil3":52,"human":1,"human1":1,"human2":0},"relay":[0,0,1,0,0]}
```

- **结果码**：0 成功；1 通道非法；2 执行失败；3 未知指令/非法帧。CRC 错误帧丢弃并回 NACK；未知类型回 NACK；`duration_ms>0` 时到点自动释放（`Downlink_Process()`，最长 24h）。
- **链路状态**：收到任意有效帧刷新；连续 3 个心跳周期（默认 30 s）无有效帧 → `Uplink_IsOnline()` 置 0，`Uplink_GetLinkState()` 返回 0/1/2（未连接/连接正常/连接断开），`vTaskWifi` 状态变化时刷屏幕 `screen_label_esp`。
- **模块划分**：
  - `bsp/BSP_wifi_uart/bsp_wifi_uart.c/.h`：`WifiUart_CRC16 / BuildFrame / SendFrame / Feed`（字节流解析状态机，异常字节自动重同步）；
  - `APP/app_uplink.c/.h`：传感器/心跳组帧、周期与变化上报、时间同步、ACK/执行结果发送、seq 计数；
  - `APP/app_downlink.c/.h`：0x81/0x82/0x83/0x84 解析、JSON 最简字段扫描、继电器动作、duration 定时；
  - `freertos_app.c` 的 `vTaskWifi`：收字节 → `WifiUart_Feed` → `Downlink_Process / Uplink_Process` 轮询；UART1 每秒仍打 `Human:%d SoilRaw:a,b,c`。
  - `WIFI.Receive` 的接收缓冲在任务里改为 256 字节（原 32 字节，装不下整帧）。

### 10.11 GPS（`bsp_gps.c/.h`、`app_gps.h`）

- **硬件**：DX-GP22 GNSS 模块，USART3（PB10/PB11），出厂默认 9600。
- **接收**：DMA1_Stream1_Channel4，Normal 模式，1024 字节缓冲区；USART3 IDLE 空闲中断判定一帧结束，释放信号量。
- **解析**：
  - `$GNRMC` / `$GPRMC`：UTC 时间、日期、经纬度、地面速率、航向、定位有效性。
  - `$GNGGA` / `$GPGGA`：定位质量、卫星数、海拔等。
  - `GSV` 语句按 talker ID 统计各国系统卫星数（GP/BD/GL/GA）。
  - `GSA` 语句按 system ID 统计（1=GPS，2=GLONASS，3=Galileo，4=北斗）。
- **时区**：任务中 `(hour + 8) % 24` 转为北京时间。
- **数据模型**：`GPS_Data_t` 包含 `hour/minute/second/day/month/year`、`latitude/longitude`（十进制度）、`speed_kmh`、`course`、`is_valid`、`sats_gps/sats_bds/sats_glo/sats_gal/satellites`。
- **接口**：`GPS_Dev.Init(baud)`、`GPS_Dev.WaitForNewData(&data, timeout_ms)`、`GPS_Dev.GetLatest(&data)`。

---

## 十一、数据流与同步关系

```text
                ┌───────────────┐
   DHT11 ──────►│               │
   土壤×3 ─────►│  vTaskSensor  │──► g_env_* 全局变量 ──► vTaskWifi ──► UART5 帧协议(0xAA55+CRC16) ──► ESP32
   人体红外×2 ─►│  (4, 512W)    │
                │               │──► LVGL labels（持 xGuiMutex）
                └───────────────┘
                ┌───────────────┐
   GPS 模块 ────►│  vTaskGPS     │──► LVGL 时间/位置/卫星 labels
                │  (4, 1024W)   │
                └───────────────┘
                ┌───────────────┐
   触摸/按键 ───►│  vTaskKey     │──► LED（硬件按键）/ 继电器（屏幕开关）/ 息屏 / 背光
                │  (4, 256W)    │
                └───────────────┘
                ┌───────────────┐
   LVGL 引擎 ◄──│  vTaskUI      │──► lv_timer_handler()
                │  (3, 1024W)   │
                └───────────────┘
```

- 所有写 LVGL 的地方都必须先拿 `xGuiMutex`。
- 息屏时数据任务只更新全局变量，不刷 UI；WiFi 上报照常进行。
- 屏幕亮起后，下一次数据刷新会把最新值补上。

---

## 十二、息屏与低功耗设计

按键 5 触发 `lcd_state` 翻转，形成一套“软件息屏”连招：

**息屏**：

1. `FT6336_Close()`：I2C 写 PMODE=0x03 让触摸芯片深度休眠，引脚切模拟输入防漏电。
2. `LCD_Backlight_Off()`：TIM4 比较值写 0，背光彻底熄灭。
3. UI 任务检测到 `lcd_state == 0`，停止调用 `lv_timer_handler()`。
4. 数据任务不再抢 `xGuiMutex`、不刷屏。

**亮屏**：

1. 持锁读取亮度滑块记忆值 `mem_brightness`。
2. `FT6336_WakeUp()`：恢复触摸芯片与引脚中断。
3. `LCD_SetBrightness(mem_brightness)`：恢复用户设定的占空比。

这套设计把“屏幕、触摸、LVGL 引擎、UI 刷新”四者一起停掉，但 FreeRTOS 任务、传感器采集、GPS 解析、WiFi 上报仍然运行，属于“显示子系统低功耗”而非整机 STOP 模式。

---

## 十三、配套文档与资源表

### 13.1 `docs/STM32_ADC_DMA_AI对话公式手册.md`

约 2 万字符，面向“如何向 AI 准确描述 ADC+DMA 需求”，内容结构：

1. **概念误区澄清**：ADC 通道 vs DMA Channel、Stream 与 Channel 的关系、ADC↔DMA 固定映射、一个 ADC 可选多个 Stream。
2. **10 种配置场景总览**：查询、中断、DMA 单次、DMA 循环、多通道中断切换、多通道扫描单次、扫描循环、多 ADC 独立、多 ADC 多通道、双 ADC 同步。
3. **各场景详解 + AI 对话公式**：每种给出适用情况、核心模式、读值方式、优缺点，以及可直接复制修改的提问模板。
4. **万能提问模板**：硬件信息 / ADC 配置 / DMA 配置 / 中断配置 / 功能要求五段式。
5. **避坑指南**：易混淆词对照、提问必带 6 条信息、反例 vs 正例。
6. **速查表**：ADC↔DMA 映射、决策树、项目当前使用情况。

文末原文标注本项目（改造前用法）：光照 = 场景 4（DMA 循环），土壤 = 场景 2（中断 + 信号量）；12-17 后土壤已改为 ADC1 3 通道扫描 + DMA 循环（并停用光照）。

### 13.2 `docs/STM32_ADC_DMA_AI对话公式手册.xlsx`

同内容的 Excel 版，按 6 个工作表组织：封面目录、概念澄清、场景总览、场景 1-5、场景 6-10、提问模板、速查表。

### 13.3 `ADC_Resource_Table.xlsx`

- 引脚→ADC 通道对照（PA0~PC5，IN0~IN15）。
- ADC1/2/3 的时钟、分辨率、DMA 通道与 Stream 映射。
- 当前项目 ADC 占用。

### 13.4 `配置使用情况.xlsx`

全项目资源总表（12-15 版）：GPIO、ADC、SPI、USART、I2C、DMA、TIM、EXTI 共 8 个工作表，本文第九章的表格来源于此。

### 13.5 `配置使用情况23.xlsx`（上级目录，2026-12-17）

新一轮端口重构方案：保留 WIFI/GPS/LCD/LED 按键，新增 2 路 SR501、3 路土壤湿度、5 路继电器、DHT11；Sheet1 端口分配 + Sheet2 ADC 使用情况。本文第九章 9.1/9.2 表按其更新。

---

## 十四、工程配置与编译结果

### 14.1 Keil 工程

| 项 | 值 |
|---|---|
| 工程文件 | `project/MDK(V5)/Project.uvprojx` |
| Target 名称 | `LVGL` |
| Device | `STM32F407VETx` |
| CPU | Cortex-M4，FPU2，IROM 0x08000000/512 KB，IRAM 0x20000000/128 KB，IRAM2 0x10000000/64 KB |
| 编译宏 | `USE_STDPERIPH_DRIVER, STM32F40_41xxx, NDEBUG` |
| 优化 | `Optim=4`（-O3） |
| C 标准 | C99 |
| 输出 | `Objects/Project.axf`、`Objects/Project.hex` |
| 器件包 | `.pack/Keil/STM32F4xx_DFP.2.17.1` |

### 14.2 构建日志摘要

```text
Toolchain:  MDK-ARM Plus  Version: 5.43.0.0
C Compiler: Armcc.exe V5.06 update 7 (build 960)
Program Size: Code=177532  RO-data=138020  RW-data=824  ZI-data=95040
".\Objects\Project.axf" - 0 Error(s), 0 Warning(s).
```

| 区域 | 占用 | 容量 |
|---|---|---|
| Flash（Code + RO） | ≈ 308 KB | 512 KB |
| RAM（RW + ZI） | ≈ 91 KB | 128 KB（含 64 KB CCM 未计入常规 RAM） |

### 14.3 构建产物

`project/MDK(V5)/Objects/` 中：

- `Project.axf`（约 5.4 MB，含调试信息）
- `Project.hex`（约 906 KB）
- `Project.map`（`Listings/`）
- `Project.build_log.htm`

同目录还有 2026-06-04 的 `W25Q128_*` 旧工程产物（W25Q128 SPI Flash 测试工程遗留），与当前工程无关。

---

## 十五、已知问题与代码审查观察

以下按“影响程度”排列，均为阅读代码时的客观观察，不改变“当前工程 0 错误 0 警告、可编译可烧录”的事实。

### 15.1 注释与实现不一致（低风险，易误导）

1. **FreeRTOS 版权头仍是 V9.0.0**：`FreeRTOSConfig.h` 开头为 V9.0.0 的说明文字，而内核实际是 V11.3.0。
2. **堆大小注释过期**：`configTOTAL_HEAP_SIZE` 注释写“总大小 75KB”，实际为 `20 * 1024`（20 KB）。

### 15.2 遗留文件（不参与编译）

| 文件 | 状态 |
|---|---|
| `APP/APP_oled.h` | 只有接口声明，无实现、无 BSP、工程未编译 |
| `APP/APP_ap3216c.h` | 同上 |
| `APP/APP_exti_key.h` | 同上 |
| `libraries/src/main.c` | GUI Guider PC 模拟器入口，不参与 MCU 构建 |
| `Middlewares/LVGL/GUI_APP/demos/*` | 官方 demo，仅 `lv_demo_stress.h` 被 `APP.h` include，未实际调用 |

建议：确认不再使用后可删除或移到 `legacy/` 目录，减少阅读干扰。

### 15.3 LCD 按键电平定义不一致（中风险）

- `配置使用情况.xlsx` 与 `bsp_key.c` 注释都写“LCD 按键低电平按下”。
- 但 `key_Init()` 在配置 LCD_KEY 时复用了前面 `GPIO_PuPd_NOPULL` 的结构体，**实际没有设置内部上拉**；`key_Scan()` 又按 `== 1` 判断按下。
- 结果：注释说低有效、代码按高有效、硬件配置无上拉，三者不完全一致。目前键值 5（PA0）能用于息屏，说明实物多半是高电平有效或外部有上拉；建议统一注释与配置。

### 15.4 `events_init()` 为空（非缺陷）

实际事件绑定在 `events_init_screen()`，由 `setup_scr_screen()` 调用；`events_init()` 是 GUI Guider 生成框架的保留接口，空实现正常。

### 15.5 土壤湿度方向（已改为两点标定，12-17 晚）

- 光照传感器已于 12-17 停用，原“光照标 `lx` 实为 ADC 原始值”的问题不再存在。
- 12-17 晚起百分比不再是 `raw / 4095 * 100`，而是两点线性标定：`(raw - dry) * 100 / (wet - dry)`，参数 `SOIL_CAL_DRY_x` / `SOIL_CAL_WET_x`（`BSP_SoilHumidity.h`，默认 4095/1500 为占位值）。多数土壤探头 ADC 与含水量反相关——干点填大数（约 4095）、湿点填小数（约 1500）即可得到“越湿越大”的湿度百分比；若方向相反把两值对调即可。

### 15.6 WiFi 协议无帧头/校验（12-19 已解决）

- 12-19 起 UART5 改为二进制帧协议：帧头 0xAA 0x55 + 版本 + 类型 + 序号 + 长度 + JSON 载荷 + CRC-16/MODBUS；接收状态机对长度越界/CRC 错误自动丢弃并回 NACK，见 10.10。

### 15.7 触摸 EXTI 回调未使用

- `FT6336_EXTI_Callback()` 为 `__weak`，工程中未重写。
- 当前触摸由 LVGL 输入设备每 5 ms 轮询读取，EXTI 中断更多是“预留能力”，没有参与实际触摸流程。

### 15.8 任务栈与阻塞时间

- `vTaskSensor` 中 DHT11 每 2 s 才真正通信一次（起始低电平 `vTaskDelay(20 ms)` + 约 4 ms 关中断位读取，其余轮询返回缓存值）；土壤湿度已改为 ADC1 扫描 + DMA 连续搬运，`GetPercent()` 直接读缓冲区，不再有 30 次 × 5 ms 的阻塞采样，任务循环周期为 20 ms。
- 12-17 已把 `vTaskSensor` 的刷新逻辑拆开：土壤3路/人体红外2路每 20 ms 更新（不依赖 DHT11）；DHT11 成功才更新温度/湿度。此前全部刷新都塞在 `if(DHT11_Struct.Data(...) == 1)` 里，DHT11 无数据时土壤/人体界面会一直停在初始值。
- 若未来增加更多传感器，建议把慢速传感器拆成独立任务，避免互相拖慢。

---

## 十六、如何打开、编译与烧录

### 16.1 打开工程

1. 安装 Keil MDK5（建议 5.43 或更高）与 STM32F4xx_DFP 器件包。
2. 双击 `project/MDK(V5)/Project.uvprojx`。
3. 确认 Target 为 `LVGL`，Device 为 `STM32F407VETx`。
4. 若缺少器件包，Keil 会提示安装 `Keil.STM32F4xx_DFP`（工程内已带 2.17.1 的 `.pack` 目录可参考）。

### 16.2 编译

- 菜单 `Project → Build Target`（F7）。
- 输出在 `project/MDK(V5)/Objects/`。
- 当前基线：0 Error / 0 Warning。

### 16.3 烧录

- 使用 ST-Link / J-Link，Keil 中 `Flash → Download`（F8）。
- 或直接使用 `Objects/Project.hex` 通过 STM32CubeProgrammer 烧录。
- 注意：工程使用 STM32F407VETx（512 KB Flash）配置；若换成 VGT6（1 MB）通常可直接运行，但需在 Keil 中改 Device 并更新 Flash 算法。

### 16.4 串口观察

- USART1：PA9/PA10，115200，可看到 `Human:x SoilRaw:a,b,c`（bitmask 0~3 + 三路土壤原始 ADC）调试输出。
- WiFi 模块串口：UART5，115200，每秒一帧 JSON。
- GPS：USART3，9600，NMEA 原始语句。

### 16.5 VS Code + EIDE（2026-12-19 起）

除 Keil 外也可以用 VS Code 开发：走 **EIDE 扩展（cl.eide）**，直接调用 Keil 的 ARMCC V5.06，不引入 CMake。

- 打开工作区：`project/MDK(V5)/Project.code-workspace`（VS Code 配置选 `STM32` profile）
- 工程配置：`project/MDK(V5)/.eide/eide.yml`（从 Keil 工程导入，target `LVGL`，toolchain `AC5`）
- **编译**：EIDE 状态栏 Build 按钮，或 `Ctrl+Shift+B` 选 build / rebuild 任务；全量重建约 8 秒，0 Error / 0 Warning
  - 产物在 `project/MDK(V5)/build/LVGL/`：`Project.axf`、`Project.hex`、`Project.s19`、`Project.map`
  - 关键点：EIDE 导入时漏了 Keil Misc Controls 里的 `--no_multibyte_chars`，必须留在 `eide.yml` 的 `C_FLAGS` / `CXX_FLAGS` 里（源码是 UTF-8，ARMCC 默认按 GBK 解析会把中文字符串的结尾引号吞掉），已在 yml 中补上
- **烧录**：EIDE 的 Flash（uploader = OpenOCD，interface `cmsis-dap`，target `stm32f4x`）
- **IntelliSense**：EIDE 自带 cpptools Configuration Provider；工作区设置里已把 `C_Cpp.intelliSenseEngine` 设为 `default`（STM32 profile 里原为 disabled）。`.eide/eide.yml` 的 incList 加了 `D:/Keil_v5/ARM/ARMCC/include`、defineList 加了 `__CC_ARM`（供 cpptools 解析系统头和 CMSIS 的 `#if defined(__CC_ARM)` 分支）；**不要**设 `C_Cpp.default.compileCommands`——cpptools 会把命令里的 armcc.exe 当 compilerPath 去探测，报「无法使用 compilerPath ... 解析配置」
- **调试**：F5 选 `Cortex Debug: OpenOCD (CMSIS-DAP)`（`project/MDK(V5)/.vscode/launch.json`，executable 指 `build/LVGL/Project.axf`，SVD 用 STM32CubeCLT 的 `STM32F407.svd`）
- 改了 `eide.yml` 要 Reload Window；EIDE 报 “Busy ! Please wait.” 时删 `build/LVGL/.lock`

---

## 十七、二次开发指南

### 17.1 新增一个传感器

1. 在 `bsp/` 下新建驱动目录，提供 `BSP_xxx.c/.h`。
2. 在 `APP/` 下新建 `APP_xxx.h`，用函数指针结构体暴露 `Init / Get` 接口。
3. 在 `APP/APP.h` 中包含新头文件。
4. 在 `APP_Init()` 中调用 `XXX.Init()`。
5. 在 `vTaskSensor` 中读取并更新全局变量/UI 标签。
6. 若使用 DMA/中断，确认中断优先级 ≥ `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY`（5），并在 ISR 中使用 `FromISR` API。

### 17.2 新增一个 RTOS 任务

```c
xTaskCreate(vTaskNew, "New_Task", 512, NULL, 4, NULL);
```

- 栈大小以 word 为单位，512 ≈ 2 KB。
- 优先级 0~4；UI 任务目前是最低的 3，建议新任务不要低于 UI。
- 若访问 LVGL，必须持 `xGuiMutex` 并检查 `ui_ready && lcd_state`。

### 17.3 修改 UI

- 推荐用 NXP GUI Guider 重新生成 `libraries/src/generated/`，保持 `lv_ui` 结构体与 `setup_scr_screen()` 一致。
- 手工修改时注意：新增控件要在 `gui_guider.h` 的 `lv_ui` 结构体中加成员，并在 `setup_scr_screen()` 中创建。
- 中文文本必须使用 `my_chinese_font` 字体，否则显示方框。

### 17.4 更换 WiFi 模块/协议

- 当前固件是透传模型，若改用 AT 指令模块，需要在 `APP_wifi` 层增加 AT 状态机（连接、发送、心跳、重连）。
- 建议保留 `Receive / TransmitDMA / Printf` 三个接口不变，替换底层实现即可，业务任务无需改动。

### 17.5 增加低功耗模式

- 当前“息屏”只关显示子系统；若要做 STOP/STANDBY，需要：
  - 处理 FreeRTOS tick（停止 SysTick 或使用低功耗 tickless 模式）；
  - 配置所有 GPIO 为模拟输入/合适电平；
  - 关闭未使用外设时钟；
  - 用 RTC/EXTI 唤醒并恢复时钟与任务调度。

---

## 十八、附录

### 18.1 关键全局变量

| 变量 | 定义位置 | 说明 |
|---|---|---|
| `lv_ui guider_ui` | `APP/APP.c` | GUI Guider 界面对象实例 |
| `volatile uint8_t lcd_state` | `APP/APP.c` | 1 亮屏 / 0 息屏 |
| `volatile uint8_t ui_ready` | `APP/freertos_app.c` | UI 初始化完成标志 |
| `SemaphoreHandle_t xGuiMutex` | `APP/freertos_app.c` | LVGL 互斥锁 |
| `g_env_temp/humi` | `APP/freertos_app.c` | 温度 / 湿度 |
| `g_env_soil[3]` | `APP/freertos_app.c` | 土壤湿度1/2/3 百分比 |
| `g_env_human` | `APP/freertos_app.c` | 人体红外 bitmask（bit0=SR501-1，bit1=SR501-2） |
| `volatile uint8_t g_dma_ready` | `User/main.c` | LCD DMA 完成标志 |
| `GPS_Dev` | `bsp/bsp_gps/bsp_gps.c` | GPS 设备对象 |
| `WIFI` / `UART` | 各自 BSP | 串口设备对象 |
| `LED` / `KEY` | 各自 BSP | LED/按键对象 |
| `DHT11_Struct` | `bsp/BSP_dht11/BSP_dht11.c` | 温湿度对象 |
| `LIGHT_Struct` | `bsp/BSP_light/BSP_light.c` | 光照对象（已停用） |
| `SOIL_Struct` | `bsp/BSP_SoilHumidity/BSP_SoilHumidity.c` | 土壤湿度对象（3 通道） |
| `HumanIR_Struct` | `bsp/BSP_HumanIR/BSP_HumanIR.c` | 人体红外对象（2 路） |
| `RELAY_Struct` | `bsp/BSP_relay/BSP_relay.c` | 继电器对象（5 路） |
| `g_dht11_err` / `g_dht11_raw[5]` | `bsp/BSP_dht11/BSP_dht11.c` | DHT11 最近一次失败原因码（0~6）与原始字节（诊断用） |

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
| `APP/` 应用层 | 约 20 KB 源码 |
| `bsp/` 驱动层 | 约 80 KB 源码 |
| `libraries/src/generated/` | UI 与字体，约 1 MB（含 725 KB 中文字库） |
| `FreeRTOS/` | 内核源码约 800 KB |
| `Middlewares/LVGL/` | LVGL 8.2.0 全量源码 |
| 工程总文件数 | 约 3839 个（含 Keil 器件包与构建缓存） |

---

## 结语

这份工程不是简单的“点灯模板”，而是一个已经跑通的 **STM32F407 + FreeRTOS 11.3.0 + LVGL 8.2.0 + 多传感器 + GPS + WiFi** 综合项目：

- 分层清晰：应用层 / 驱动层 / 中间件 / 硬件；
- 封装统一：函数指针结构体式 OOP 接口；
- 并发安全：互斥锁 + 信号量 + UI 就绪/息屏双重门槛；
- 可维护性较好：中文注释完整，配套 ADC/DMA 手册与资源总表；
- 当前可直接编译烧录：0 Error / 0 Warning，Flash 占用约 305 KB。

后续若继续迭代，建议优先做三件事：清理遗留接口头文件、统一按键电平注释与配置、为土壤湿度补充真实含水率标定，这样这份模板就能从“课程/练手项目”进一步变成可复用的产品级底座。

---

*本文档基于 2026-12-13 的项目源码与实际编译产物整理。*
