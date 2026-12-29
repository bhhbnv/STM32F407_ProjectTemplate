# FreeRTOS & LVGL_project 升级V11.3.0 —— 项目全过程记录

> 最后更新：2026-12-29（土壤探头换为电容式 v2.0 MK011169、标定默认值更新；审计复核：eide.yml IROM 改回 0x100000 并重建验证；12-27 芯片型号确认为 STM32F407VGT6，工程配置统一 VGTx / 1 MB）
> 项目路径：`D:\FreeRTOS_LVGL_v11.3.0`（2026-12-28 从桌面迁到 D 盘；12-17 由原名 `FreeRTOS &LVGL_project 升级V11.3.0` 改名）
> 文档定位：按会话记录变更时间线（结论为主）；当前实现细节见同目录《STM32F407_FreeRTOS_LVGL项目详解.md》
> 说明：文中时间均为北京时间（UTC+8）

---

## 目录

1. [项目速览](#一项目速览)
2. [时间线总览](#二时间线总览)
3. [会话一：Keil5 故障排查与修复（12-13）](#三会话一keil5-故障排查与修复12-13)
4. [会话二：项目通读与详解文档（12-13）](#四会话二项目通读与详解文档12-13)
5. [会话三：DHT11 改造方案评估（12-14）](#五会话三dht11-改造方案评估12-14)
6. [会话四：DHT11 改造实施（12-15）](#六会话四dht11-改造实施12-15)
7. [会话五：按《配置使用情况23.xlsx》重构引脚（12-17）](#七会话五按配置使用情况23xlsx重构引脚12-17)
8. [会话六：土壤标定 + DHT11 诊断 + 继电器控制（12-17 晚）](#八会话六土壤标定--dht11-诊断--继电器控制12-17-晚)
9. [会话七：屏幕开关只控继电器 + 标签改「继电器」（12-19）](#九会话七屏幕开关只控继电器--标签改继电器12-19)
10. [会话八：ESP32 网关联动——STM32 侧串口帧协议（12-19）](#十会话八esp32-网关联动stm32-侧串口帧协议12-19)
11. [会话九：VS Code + EIDE 开发环境（12-19）](#十一会话九vs-code--eide-开发环境12-19)
12. [会话十：代码审计整改 + 文档精简（12-20）](#十二会话十代码审计整改--文档精简12-20)
13. [关键结论与遗留问题](#十三关键结论与遗留问题)
14. [编译记录一览](#十四编译记录一览)
15. [附：记录来源会话](#十五附记录来源会话)

---

## 一、项目速览

| 项目 | 内容 |
| --- | --- |
| 项目名称 | FreeRTOS &LVGL_project 升级V11.3.0（工程模板目录 `STM32F407_ProjectTemplate`） |
| 主控 | STM32F407VGT6（Cortex-M4F，1 MB Flash / 128 KB SRAM） |
| 实时内核 | FreeRTOS V11.3.0（抢占式调度，heap_4，总堆 20 KB，tick 1000 Hz）——文件夹名中的“V11.3.0”指内核版本 |
| GUI | LVGL 8.2.0，16 位色，240×320 SPI 触摸屏，UI 由 NXP GUI Guider 生成 |
| 固件库 | STM32F4xx 标准外设库（StdPeriph），非 HAL |
| 开发环境 | Keil MDK 5.43 + ARMCC V5.06 update 7 (build 960)（AC5）；VS Code + EIDE 扩展（cl.eide 3.27.2）也可构建 |
| 工程文件 | `project/MDK(V5)/Project.uvprojx`；EIDE 配置 `project/MDK(V5)/.eide/eide.yml` |
| 传感器 | DHT11 温湿度（单总线 PB12）；土壤湿度×3（电容式土壤湿度传感器 v2.0 / TELESKY MK011169；PA1/PC0/PC3 → ADC1_IN1/IN10/IN13，DMA2_Stream0 循环）；人体红外 SR501×2（PC1/PC2）；光照传感器已停用 |
| 执行器 | 继电器×5（PD0/PD1/PD3/PD4/PD5，推挽输出，低电平触发，上电先置高） |
| 通信 | USART1 调试口（PA9/PA10，115200）、USART3 GPS（PB10/PB11，9600）、UART5 ESP32 网关（PC12/PD2，115200，二进制帧协议） |
| 其他 | FT6336 触摸（软 I2C PD10/PE13 + PE2 INT）、SPI1 LCD、4 路 LED（PE4~PE7）、4 路实体按键 + 3 路 LCD 按键、背光 PWM（PB8/TIM4_CH3） |
| 编译状态 | 0 Error(s) / 0 Warning(s)（12-20 起以 EIDE unify_builder 为准） |
| 最新编译结果（2026-12-21） | Code=177668 RO-data=138736 RW-data=832 ZI-data=95048（约 308.9 KB Flash / 93.6 KB RAM） |
| 项目详解文档 | `STM32F407_FreeRTOS_LVGL项目详解.md` |
| 配套 ESP32 网关 | `..\ESP32-S3N16R8\`（ESP-IDF v5.3.6 工程，文档见该目录 `ESP32_S3N16R8网关项目详解.md` / `ESP32_S3N16R8网关全过程记录.md`） |
| 备份 | `..\STM32F407_ProjectTemplate_备份_20261217`（12-17 改引脚前的完整快照，只保留这一份） |

当前顶层结构：

```text
FreeRTOS_LVGL_v11.3.0/
├── 新大陆云平台网关接入需求文档.md
├── ESP32-S3N16R8/                    # ESP32-S3 网关（ESP-IDF 工程）及其两份 md
└── STM32F407_ProjectTemplate/
    ├── FreeRTOS_LVGL_project_全过程记录.md   # 本文件
    ├── STM32F407_FreeRTOS_LVGL项目详解.md
    ├── APP/                          # 应用层（APP.c、freertos_app.c、app_uplink/downlink、各设备接口头）
    ├── bsp/                          # 板级驱动（BSP_wifi_uart、BSP_relay、BSP_SoilHumidity…；BSP_light 已不参与编译）
    ├── docs/
    ├── FreeRTOS/
    ├── libraries/
    ├── Middlewares/LVGL/
    ├── module/
    ├── project/MDK(V5)/              # Keil 工程、.eide、.vscode、编译产物
    ├── User/                         # main.c、my_chinese_font.c
    ├── 配置使用情况.xlsx
    └── ADC_Resource_Table.xlsx
```

---

## 二、时间线总览

| 时间 | 会话 | 做了什么 | 结果 |
| --- | --- | --- | --- |
| 12-13 下午 | 会话一 | 修 Keil5 `Error loading software packs`；安装 AC5；改工程编译器字段 | 弹窗消除；0 Error / 0 Warning |
| 12-13 晚 | 会话二 | 通读项目全部自有代码与资料，产出详解 md | 生成《STM32F407_FreeRTOS_LVGL项目详解.md》 |
| 12-14 晚 | 会话三 | 评估 DHT11 改造方案与工时；判断光照模块类型 | 只出方案，未改代码 |
| 12-15 下午 | 会话四 | 实施 DHT11 改造（新增 BSP_dht11、拆出 BSP_light） | 0 Error / 0 Warning |
| 12-17 | 会话五 | 按《配置使用情况23.xlsx》重构引脚：3 路土壤 ADC1+DMA、2 路 SR501、5 路继电器、DHT11→PB12、停用光照 | 0 Error / 0 Warning |
| 12-17 晚 | 会话六 | 土壤两点标定、DHT11 驱动加固+诊断、继电器接入下行控制 | 0 Error / 0 Warning |
| 12-19 | 会话七 | 屏幕 4 个开关改为只控继电器1~4，底部标签改「继电器1~4」 | 0 Error / 0 Warning |
| 12-19 | 会话八 | UART5 改为 STM32↔ESP32 二进制帧协议（新增 bsp_wifi_uart / app_uplink / app_downlink）+ 屏幕 ESP32 状态标签 | 0 Error / 0 Warning；未上机 |
| 12-19 晚 | 会话九 | 配置 VS Code + EIDE 开发环境（AC5 构建、IntelliSense、调试/烧录） | EIDE 全量重建 0 Error / 0 Warning |
| 12-19 晚 | 另一会话 | ESP32 侧网关迁移到 ESP-IDF v5.3.6，上机烧录 COM5 验证；Arduino 工程删除 | 见 ESP32 目录两份 md |
| 12-20 | 会话十 | 代码审计整改：清理冗余/死代码、合并重复逻辑、注释规范化、光照文件移出构建；两份 md 精简同步；同日 UI 缺字修复 + FPS 窗挪位 + ESP32 模式开关（0x05 帧） | Keil 与 EIDE 均 0 Error / 0 Warning |
| 12-21 | 会话十一 | 采纳审计 P2：0x05 发出后 1s 确认窗口内忽略与请求不符的旧 0x84 mode（防切模式瞬间闪回）；按用户指示升级为代码：0x05 1s 超时重发（最多 3 次）+ 模式标签即时反馈 + 失败回写 | EIDE 0 Error / 0 Warning |
| 12-27 | 芯片型号确认 | 确认实板为 STM32F407VGT6；uvprojx / uvoptx / eide.yml 与三份文档统一为 VGTx / 1 MB（只改器件/容量配置，不动源码） | EIDE 全量重建 0 Error / 0 Warning；尺寸不变 |
| 12-29 | 土壤探头换型 | 三路土壤湿度换成电容式土壤湿度传感器 v2.0（TELESKY MK011169，三路统一 3.3V 供电）；更新 `BSP_SoilHumidity.h` 探头说明与标定默认值（2081/1041，占位） | EIDE 全量重建 0 Error / 0 Warning；尺寸不变 |

---

## 三、会话一：Keil5 故障排查与修复（12-13）

**问题**：打开任意工程都弹 `Error loading software packs`；另发现工程指定的 AC5 编译器缺失。

**原因**：`AnalogDevices\ADSP-SC83x_FreeRTOS-OSAL 1.0.0` 这个与 STM32 无关的 pack 声明了未安装的依赖 `ADSP-SC83x_DFP 1.10.0`，uVision 5.43 加载 pack 数据库时解析失败；工程 Target 写的是 `V5.06 update 6 (build 750)`，机器只装了 AC6。

**处理**：

| # | 改动 | 说明 |
| --- | --- | --- |
| 1 | 卸载 `AnalogDevices::ADSP-SC83x_FreeRTOS-OSAL@1.0.0`（cpackget） | 弹窗消失 |
| 2 | 安装 AC5 u7 到 `D:\Keil_v5\ARM\ARMCC` | 5.06 update 7 (build 960)，写入 TOOLS.INI |
| 3 | `D:\TOOLS.INI` 的 `TOOL_VARIANT` 由 `mdk_lite` 改 `mdk_std` | 备份 `D:\TOOLS.INI.bak-20261213` |
| 4 | 删除旧空 pack 仓库 `D:\Keil_v5\ARM\PACK` | 135 MB 空目录 |
| 5 | 工程 `pArmCC`/`pCCUsed` 改为 `V5.06 update 7 (build 960)` | 方案 A，只改编译器字段 |

**结果**：0 Error(s) / 0 Warning(s)，Code=174984 RO-data=166044 RW-data=768 ZI-data=92336。

**当时遗留**：uvprojx 芯片为 STM32F407VETx（512K），`eide.yml` 为 STM32F407VGTx（1M），两者不一致，待看丝印确认（未改）。→ **12-27 已确认实板为 STM32F407VGT6（1 MB Flash），uvprojx / uvoptx / eide.yml / 文档已统一为 VGTx / 1 MB，见 12.10。**

---

## 四、会话二：项目通读与详解文档（12-13）

- 通读项目自有代码、配置、文档与 Excel，产出《STM32F407_FreeRTOS_LVGL项目详解.md》（18 章）。
- 核心结论：STM32F407 + FreeRTOS V11.3.0 + LVGL 8.2.0 的多任务综合模板；“V11.3.0”指 FreeRTOS 内核版本；5 个任务（UI/Key/Sensor/GPS/Wifi）；`xGuiMutex` + `ui_ready`/`lcd_state` 保护 UI；函数指针结构体式接口。
- 课程范围内未编入的遗留头：`APP_oled.h`、`APP_ap3216c.h`、`APP_exti_key.h`（只有声明，无实现）。

---

## 五、会话三：DHT11 改造方案评估（12-14）

未改代码，只给方案：

- SHT3x（I2C1）→ DHT11（单总线、微秒级时序、≥1 s 采样间隔）需改：驱动层、`bsp_delay.h`（补 `TIM6_Delay_Init` 声明）、应用接口、初始化、`vTaskSensor` 节流、工程文件、文档与资源表。
- 关键点：DATA 需 4.7k~10k 上拉；40 bit 读取放 `taskENTER_CRITICAL()`；18 ms 起始低电平用 `vTaskDelay`；两次读取间隔 ≥1 s。
- 工时估算：新建 BSP_dht11 方案约 30~45 分钟。
- 光照传感器型号：代码里只当模拟电压用，推断为光敏电阻（LDR）模块（GL5516/GL5528 一类），无型号信息。

---

## 六、会话四：DHT11 改造实施（12-15）

| 操作 | 路径 | 说明 |
| --- | --- | --- |
| 新增 | `bsp/BSP_dht11/BSP_dht11.c/.h` | 单总线驱动；此时 DATA=PB6（12-17 改 PB12）；接口 `DHT11_Init()`、`DHT11_GetTempHumi()` |
| 新增 | `bsp/BSP_light/BSP_light.c/.h` | 从原 `BSP_sht3x` 拆出的光照驱动（PC0/ADC1_IN10 + DMA） |
| 新增 | `APP/APP_dht11.h`、`APP/APP_light.h` | 对应设备接口（`DHT11_Struct`、`LIGHT_Struct`） |
| 删除 | `bsp/BSP_sht3x/`、`APP/APP_sht3x.h` | 旧 SHT3x 驱动与接口 |
| 修改 | `APP/APP.h`、`APP/APP.c`、`APP/freertos_app.c`、`APP/APP_HumanIR.h` | include 与初始化、任务读数改为 DHT11 |
| 修改 | `Project.uvprojx`、`.eide/eide.yml` | 源文件与包含路径同步 |
| 修改 | 项目详解 md、`配置使用情况.xlsx` | 资源表同步 |

- 驱动要点：DWT 周期计数器计时；起始低 20 ms → 应答 83 µs 低 / 87 µs 高 → 40 bit → 校验；上电等 2 s、之后每 2 s 读一次（期间返回缓存值）。
- 编译：0 Error(s) / 0 Warning(s)，Code=174392 RO-data=166044 RW-data=772 ZI-data=92340。

---

## 七、会话五：按《配置使用情况23.xlsx》重构引脚（12-17）

> 输入：桌面 `配置使用情况23.xlsx`（Sheet1 端口分配 + Sheet2 ADC）。动手前有备份快照，现仅保留 `STM32F407_ProjectTemplate_备份_20261217`。

**新引脚方案**：

| 外设 | 引脚 | 说明 |
| --- | --- | --- |
| 人体红外 SR501 ×2 | PC1 / PC2 | 输入下拉，高电平=检测到人 |
| 土壤湿度 ×3 | PA1 / PC0 / PC3 | ADC1_IN1 / IN10 / IN13，ADC1 扫描 + DMA2_Stream0 循环 |
| 继电器 ×5 | PD0 / PD1 / PD3 / PD4 / PD5 | 推挽输出，低电平触发，上电先置高（PD2=UART5_RX） |
| DHT11 | PB12 | 单总线（原 PB6 释放） |
| WiFi UART5 | PC12(TX) / PD2(RX) | AF8，保留 |
| GPS USART3 | PB10 / PB11 | 保留 |
| LCD SPI1 | PA5(SCK) / PB5(MOSI) / PE14(CS) / PD14(DC) / PE1(RST)、PB8 背光 | 保留 |
| LED / 按键 / 调试串口 | PE4~PE7、PE9~PE12、PA0/PE8/PC13、PA9/PA10 | 保留 |

**差异与处置**：光照停用（PC0 让给土壤2）；土壤改为 3 通道 ADC1 + DMA；人体红外改双路；DHT11 改 PB12；新增继电器驱动（`BSP_relay` + `APP_relay.h`）。

**改动文件**：`BSP_dht11.h`、`BSP_HumanIR.h/.c`、`APP_HumanIR.h`、`BSP_SoilHumidity.h/.c`、`APP_SoilHumidity.h`、`BSP_relay.h/.c`（新）、`APP_relay.h`（新）、`APP.h`、`APP.c`、`freertos_app.c`、`Project.uvprojx`、`.eide/eide.yml`。

**结果**：0 Error(s) / 0 Warning(s)，Code=174200 RO-data=166128 RW-data=760 ZI-data=92344。

**同日下午界面改造（10.5 节内容）**：

- `screen_label_7` 文本「光照:」→「土壤1:」，`screen_label_light` 显示土壤1 数值（0~100）。
- 中部 4 个 GPS 占位标签（原显示 “Text”）改为：`screen_label_lat`=土壤2、`screen_label_lon`=土壤3、`screen_label_speed`=人体1、`screen_label_date`=人体2。
- 字库缺 土/壤/体：用 `lv_font_conv 1.5.3` + `simhei.ttf`（16px → bpp8、no-compress）重生成 `User/my_chinese_font.c`。
- `vTaskSensor` 重构：土壤/人体每 20 ms 刷新，不再依赖 DHT11；DHT11 成功才更新温湿度。

---

## 八、会话六：土壤标定 + DHT11 诊断 + 继电器控制（12-17 晚）

**土壤湿度两点标定**：

- `BSP_SoilHumidity.h` 新增 `SOIL_CAL_DRY_1~3` / `SOIL_CAL_WET_1~3`（默认 4095/1500 为占位），`GetPercent()` 改为两点线性 `(raw-dry)*100/(wet-dry)`，截断 0~100；新增 `GetRaw(channel)`。
- `APP_SoilHumidity.h` 的 `SOIL_TypeDef` 增加 `GetRaw`。
- UART1 每秒打印改为 `Human:%d SoilRaw:a,b,c`（标定看原始值）。

**DHT11 诊断**：

- `BSP_dht11.h/.c`：`taskENTER_CRITICAL()` 提前到释放总线之前；起始前查空闲电平；新增 `g_dht11_err`（1 空闲低 / 2 无应答 / 3,4 应答异常 / 5 数据位超时 / 6 校验失败）与 `g_dht11_raw[5]`；`DHT11_DEBUG` 默认 1。
- `vTaskSensor`：失败约每 2 s 经 UART1 打 `[DHT11] err=N raw=xx xx xx xx xx`。用户确认板上是 3 脚带板载上拉模块，但当前仍读不到。

**继电器接入下行控制（历史）**：12-17 晚曾用单字节命令（`0x05~0x09` 吸合 / `0x55~0x99` 释放）与 JSON 末尾 `"Relay"` 位图字段；**12-19 会话八起已废弃，改为二进制帧协议 0x81 指令**。

**结果**：0 Error(s) / 0 Warning(s)，Code=174896 RO-data=155040 RW-data=772 ZI-data=92348。

---

## 九、会话七：屏幕开关只控继电器 + 标签改「继电器」（12-19）

| 文件 | 改动 |
| --- | --- |
| `libraries/src/generated/events_init.c` | `screen_sw_1~4` 事件删掉 `LED.Toggle`，改为 `if(status) RELAY_Struct.On(0~3); else RELAY_Struct.Off(0~3)`（开关位置=继电器状态） |
| `libraries/src/generated/setup_scr_screen.c` | `screen_label_1~4` 文本 Led1~4 → 继电器1~4，字体改 `my_chinese_font`，尺寸 58×17，位置 x=4/61/118/175、y=283 |

- 继电器5 无开关，只能经下行指令控制；硬件 KEY1~4 仍只翻转 LED1~4。
- 编译：0 Error(s) / 0 Warning(s)，Code=174924 RO-data=137876 RW-data=764 ZI-data=92348。

---

## 十、会话八：ESP32 网关联动——STM32 侧串口帧协议（12-19）

依据《新大陆云平台网关接入需求文档.md》6.1 与第 7 章。本会话只写 STM32 侧。

**新增/修改**：

| 文件 | 改动 |
| --- | --- |
| `bsp/BSP_wifi_uart/bsp_wifi_uart.h/.c` | 帧协议：`AA 55 \| ver(01) \| type \| seq(2 大端) \| len(2 大端) \| JSON 载荷(≤1024) \| CRC16/MODBUS(2 小端，覆盖 ver~payload)`；`WifiUart_CRC16/BuildFrame/SendFrame/Feed` |
| `APP/app_uplink.h/.c` | 上行调度：0x01 传感器（5 s + 变化即报、最小间隔 200 ms）、0x02 心跳（10 s）、0x03 ACK、0x04 执行结果；时间同步基准；链路状态 `Uplink_GetLinkState()` |
| `APP/app_downlink.h/.c` | 下行处理：0x81 指令（`cmd_id/ch 1~5 或 0=全部/action/duration_ms`，到点自动 Off，最长 24 h）、0x82 对时、0x83 配置、0x84 心跳应答；最简 JSON 字段扫描；非法/CRC 错回 NACK |
| `APP/freertos_app.c` | `vTaskWifi` 重写：`WIFI.Receive(256 字节缓冲, 10 ms)` → `WifiUart_Feed` → `Downlink_Process/Uplink_Process`；每轮刷新屏幕 `screen_label_esp`；UART1 每秒仍打 `Human/SoilRaw` |
| `libraries/src/generated/gui_guider.h`、`setup_scr_screen.c` | 新增 `screen_label_esp`（(4,230)，200×18，初始「ESP32: 未连接」） |
| `APP/APP.h`、`Project.uvprojx`、`.eide/eide.yml` | 引入头文件、加入源文件与包含路径 |

**消息类型**：0x01 传感器 / 0x02 心跳 / 0x03 ACK / 0x04 执行结果 / 0x05 模式设置（12-20 新增，上行），0x81 指令 / 0x82 时间同步 / 0x83 配置 / 0x84 心跳应答（下行，12-20 起 payload 带 `mode` 字段）。结果码 0 成功 / 1 通道非法 / 2 执行失败 / 3 未知指令或非法帧。完整 payload 示例见详解 10.10。

**屏幕状态**：`ESP32: 未连接` / `ESP32: 连接正常` / `ESP32: 连接断开`（字库缺「已/等」字形）；状态变化且亮屏时才刷屏。

**编译**：0 Error(s) / 0 Warning(s)，Code=177532 RO-data=138020 RW-data=824 ZI-data=95040。

**ESP32 侧**：本会话未写；12-19 晚另一会话已在 `..\ESP32-S3N16R8\` 完成 ESP-IDF v5.3.6 网关（含 `gw_link/gw_cloud/gw_ai/gw_mode/gw_protocol` 等，文档见其目录两份 md），尚未与 STM32 上机联调。

---

## 十一、会话九：VS Code + EIDE 开发环境（12-19）

> 目标：用 VS Code 开发 STM32。工程是 Keil AC5 工程，走 **EIDE 扩展（cl.eide 3.27.2）** 直接调用 Keil ARMCC，不引入 CMake。

| 项 | 内容 |
| --- | --- |
| VS Code 配置 | `STM32` profile；工作区 `project/MDK(V5)/Project.code-workspace` |
| 编译器 / OpenOCD | `EIDE.ARM.ARMCC5.InstallDirectory=D:\Keil_v5\ARM\ARMCC`；OpenOCD 用 EIDE 自带 `~/.eide/tools/openocd_*/bin/openocd.exe` |
| 工程配置 | `.eide/eide.yml`（target `LVGL`，toolchain `AC5`，outDir `build`） |
| 构建产物 | `project/MDK(V5)/build/LVGL/`：`Project.axf/.hex/.s19/.map`、`compile_commands.json` |
| 烧录 / 调试 | EIDE Flash（OpenOCD，cmsis-dap + stm32f4x）；F5 选 `Cortex Debug: OpenOCD (CMSIS-DAP)`（`launch.json` 已配，未接探针未实测） |

**关键坑与修复**：

1. **`--no_multibyte_chars` 缺失**：EIDE 导入漏了 Keil 的 Misc Controls 参数，ARMCC 按 GBK 解析 UTF-8 源码导致 `freertos_app.c` 中文字符串报 `missing closing quote`。已在 `eide.yml` 的 `C_FLAGS`/`CXX_FLAGS` 追加；EIDE 若重写 yml 需复查。
2. **IntelliSense 报 compilerPath**：不要设 `C_Cpp.default.compileCommands`；由 EIDE 的 cpptools Provider 下发 include/defines，`eide.yml` 的 incList 加 `D:/Keil_v5/ARM/ARMCC/include`、defineList 加 `__CC_ARM`。
3. **CMake Tools 误报配置失败**：它扫到 `FreeRTOS/include/CMakeLists.txt` 生成根 `build/`。已删根 `.vscode/`、根 `build/`；`.code-workspace` 里把 `cmake.configureOnOpen/...` 全设 false。
4. EIDE 报 “Busy ! Please wait.”：删 `project/MDK(V5)/build/LVGL/.lock`（无构建进程时）；改了 `eide.yml` 要 Reload Window。

**验证**：命令行 `unify_builder.exe -p build\LVGL\builder.params --rebuild` 全量重建 0 Error / 0 Warning；Keil `UV4.exe -b` 亦通过。

---

## 十二、会话十：代码审计整改 + 文档精简（12-20）

> 来自审计会话的整改清单：代码精简、可读性高、注释可读易懂；**不改变协议 / 引脚 / UI 行为**。改完两侧构建验证并同步两份 md。

### 12.1 正确性 / 冗余清理

| 文件 | 改动 |
| --- | --- |
| `libraries/src/generated/setup_scr_screen.c` | 删掉 `screen_label_humi`、`screen_label_light` 两段开头误写对象为 `screen_label_temp` 的字体设置行；删掉占位注释 `... [中间未修改的开关样式，保持原样] ...`；`screen_sw_3/4`、`screen_label_3/4` 的创建块调整为 1→2→3→4 顺序（参数不变） |
| `APP/freertos_app.c` | `vTaskGPS` 删除从未使用的 `str_date/str_lat/str_lon/str_speed` 及经纬度/速度/日期计算，保留时间、卫星数与“模块无响应”；新增 `ui_set_label()`（统一 `ui_ready`/`lcd_state` 判断 + `xGuiMutex` 加锁）替换 5 处重复块；新增 `update_esp_link_label()`；新增 `split_tenth()` 统一温湿度整数/小数拆分；补文件头任务/共享状态总览 |
| `APP/app_uplink.h/.c` | 删除无调用的 `Uplink_IsOnline()`；`relay_bitmap()` 改为导出的 `Uplink_GetRelayBitmap()`；`build_sensor_json()` 改为基于 `uplink_snapshot_t` 快照，与变化检测同源；心跳 relay 用 `cur.relay` |
| `APP/app_downlink.c` | 删除本地 `relay_bitmap()`，改用 `Uplink_GetRelayBitmap()`；`duration_ms` 统一用 `DOWNLINK_DURATION_CLAMP` 限幅；补文件头与最简 JSON 扫描说明 |
| `bsp/BSP_relay/BSP_relay.h/.c` | 删掉 5 个没有实现的 `Relay_Init/On/Off/Toggle/Get` 声明；引脚位掩码提成 `RELAY_PIN_MASK` 宏 |
| `bsp/BSP_SoilHumidity/BSP_SoilHumidity.h` | 删除未使用的 `RCC_SOILHUMIDITY_GPIO_3`、`PORT_SOILHUMIDITY_3`（土壤3 与土壤2 同端口，注释说明） |
| `APP/APP.h`、`bsp/BSP_light`（工程引用） | 从 `APP.h` 去掉 `BSP_light.h`/`APP_light.h`；从 `Project.uvprojx` 与 `.eide/eide.yml` 移除 `BSP_light.c` 及包含路径（文件保留，不参与编译） |
| `APP/APP.h` / `APP/APP.c` | `#include "APP_UART.h"` 改为实际文件名 `APP_uart.h`；APP.h 补分层说明；APP.c 整理为 6 步清晰分节 |

### 12.2 注释规范化

- 去掉 emoji 与口语化措辞：`freertos_app.c`、`app_gps.h`、`BSP_ft6336.c`、`bsp_UART.c`、`gui_guider.h`、`setup_scr_screen.c`。
- `bsp_key.c`：注释改为与现状一致——KEY1~4 与 LCD_KEY1~3 均为无上下拉输入、`key_Scan()` 按高电平=按下判断，并标注“待实测确认”（未改动电平判断）。
- 补必要说明：`freertos_app.c` 任务/共享状态总览、`app_downlink.c`（payload 末尾补 `\0`、`(void)len`、最简 JSON 局限、`ch`/时长限幅）、`app_uplink.c`（首帧必发、200 ms 变化上报最小间隔）、`bsp_wifi_uart.c`（Feed 状态机流程）、`APP.c`（初始化 6 步）。

### 12.3 构建验证

| 工具 | 结果 |
| --- | --- |
| Keil `UV4.exe -b Project.uvprojx` | 0 Error(s), 0 Warning(s)；Code=176744 RO-data=138024 RW-data=824 ZI-data=95040（12.5 界面改动后为 177436 / 138732 / 824 / 95048） |
| EIDE `unify_builder.exe -p build\LVGL\builder.params --rebuild` | 0 Error / 0 Warning；`build/LVGL/Project.hex` 已更新 |

### 12.4 文档

- 本文件与《STM32F407_FreeRTOS_LVGL项目详解.md》同步更新：过期内容修正、两份职责分开（本文件=变更时间线，详解=当前实现说明）、压缩大段原文与重复表格。

### 12.5 UI 缺字修复 + FPS 窗挪位 + ESP32 模式开关（12-20 下午）

实机照片发现：字库缺「响」「卫」→「状态: 模块无应」「总计星数: 0 颗」；LVGL 性能监控（33 FPS / 50% CPU）在右下角盖住「继电器4」标签。另按用户要求新增屏幕开关切换 ESP32 的 mode（ai / cloud）。

| 文件 | 改动 |
| --- | --- |
| `User/my_chinese_font.c` | `lv_font_conv 1.5.3` 重生成：符号表 + 卫响云，555 字形，729,331 字节 |
| `Middlewares/LVGL/GUI/lvgl/lv_conf.h` | `LV_USE_PERF_MONITOR_POS` = `LV_ALIGN_TOP_RIGHT`（不再遮挡底部标签） |
| `libraries/src/generated/gui_guider.h`、`setup_scr_screen.c` | `lv_ui` 加 `screen_label_mode`、`screen_sw_mode`；`screen_label_esp` 宽 200→128；新增模式标签 (132,230) 与模式开关 (188,229)（样式同 sw_1；检查=AI，未检查=云端） |
| `libraries/src/generated/events_init.c` | `screen_sw_mode` VALUE_CHANGED → `Uplink_RequestModeSet(checked ? 1 : 0)` |
| `bsp/BSP_wifi_uart/bsp_wifi_uart.h` | 新类型 `WIFI_MSG_MODE_SET 0x05`（STM32→ESP32，`{"mode":0|1}`） |
| `APP/app_uplink.h/.c` | `Uplink_RequestModeSet(mode)`：UI 事件写请求，`Uplink_Process` 发 0x05 帧后清零 |
| `APP/app_downlink.h/.c` | 0x84 解析 `mode` 字段存 `s_esp_mode`（-1 未知/0/1），`Downlink_GetEspMode()` 导出 |
| `APP/freertos_app.c` | 新增 `ui_set_switch()`、`update_esp_mode_ui()`（按 mode 同步开关与「AI / 云端」标签），`vTaskWifi` 每轮调用 |

- ESP32 侧（paleyonder-40 会话）：`gw_protocol.h` 加 `GW_MSG_MODE_SET 0x05`，`gw_link.cpp` `handle_mode_set()` → `gw_mode_set()` 并写 NVS，0x84 应答改 `{"online":N,"mode":N}`。
- 顶部数值 00.0 / 000 / 100 = DHT11 读不到 + 土壤未接探头/未标定（硬件问题，看 UART1 的 `[DHT11] err` 与 `SoilRaw`），非界面 bug。
- 构建：Keil 0 Error / 0 Warning，Code=177436 RO=138732 RW=824 ZI=95048；EIDE 全量重建 0/0（RO=138736 RW=820 ZI=95044）。

### 12.6 实机「三行土壤3」：ui_set_label 文本去抖（12-20 晚）

实机照片显示顶部第三行（`screen_label_7`，应显示「土壤1:」）变成了「土壤3: 100」（右侧数值 100 正常，表现为三行都是 土壤3）。源码/字库/反汇编都核对无误（`screen_label_7` 建界面时写「土壤1:」，全工程没有别处写它）。**根因（已实机确认）**：LVGL 8.2 的 `lv_label_set_text()` 每次调用都 free + alloc 重设文本并整块重绘，`vTaskSensor` 每 20 ms 调 5 次、内容基本不变，造成 LVGL 堆（32KB TLSF）长期抖动、标签文本被异常改写。若以后再复现，按：① `ui_set_label()` 临时打印 label 指针 + 旧 text 指针 + 新 text；② 开 `LV_USE_MEM_MONITOR`/`lv_mem_monitor()` 看堆 max_used/frag_pct（必要时 32KB→40/48KB）；③ 查字库 glyph 映射；④ 核对 label_7 与 label_lon 位置无重叠 的顺序排查。

| 文件 | 改动 |
| --- | --- |
| `APP/freertos_app.c` | `ui_set_label()` 加文本去抖：`lv_label_get_text(label)` 与目标串 `strcmp` 相同就跳过 `lv_label_set_text()`，内容变了才写 |
| 两份 md | 同步说明（7.3 代码段、14.2 尺寸、本节） |

- 附带收益：CPU 占用下降（不再每 20 ms 整块重绘 5 个标签）。
- EIDE 重建 0 Error / 0 Warning：Code=177452 RO=138736 RW=820 ZI=95044。**12-20 晚用户烧录后顶部第三行恢复「土壤1:」，实机确认修复**（审计复验通过，无必改项）。

### 12.7 审计 P2 采纳：0x05 模式确认窗口（12-21）

审计会话 paleyonder-73 复核 d67d11d..HEAD 结论「无必改项」，附 3 条 P2 可选改进：取第 1 条做代码修复，第 2、3 条写进文档/注释。

**P2-1 问题**：`vTaskWifi` 里 `Uplink_Process` 先发 0x02 心跳、再发 0x05。若翻 `screen_sw_mode` 那一轮正好赶上心跳到期，ESP32 会先按旧 mode 回 0x84、再处理 0x05；STM32 收到这条旧 0x84 后 `update_esp_mode_ui()` 会把开关连同「AI / 云端」标签拨回旧状态，直到下一次心跳（≤10 s）才纠正。窗口很小（每 10 s 约 ≤10 ms）但现象可见。

| 文件 | 改动 |
| --- | --- |
| `APP/app_uplink.h/.c` | 发 0x05 后记录等待态（请求值 + tick，窗口 `UPLINK_MODE_SET_WAIT_MS`=1000 ms）；新增 `Uplink_CheckEspModeReport(mode)`：窗口内 `mode` 与请求不符→返回 0（忽略，在途旧心跳回包）；相符→确认并结束等待；超时→放弃等待此后一律接受。`Uplink_Init` 清等待态。文件头注补 0x05 |
| `APP/app_downlink.c` | 0x84 的 `mode` 解析先过 `Uplink_CheckEspModeReport()` 再写 `s_esp_mode`；文件头 0x84 说明补 mode 字段 |
| 两份 md | 10.10 类型表 / 模块划分 / 7 章 / 15.12 / 本节 / 编译记录同步 |

**P2-2 / P2-3（当时先记为文档约定；同日按用户指示改为真正的代码实现，见 12.8）

- EIDE 全量重建 0 Error / 0 Warning：Code=177532 RO=138736 RW=828 ZI=95044（+80 字节代码、+8 字节 RW 为等待态静态变量）。

### 12.8 P2-2 / P2-3 代码化：0x05 重试 + 模式标签即时反馈（12-21）

用户指示 P2 是大问题、必须真正改掉（不能只写文档）。把 12.7 的「1 s 确认窗口」升级为「待确认请求 + 重试」，并加开关即时反馈。

| 文件 | 改动 |
| --- | --- |
| `APP/app_uplink.c/.h` | 等待态升级为待确认请求：`s_mode_pending` + 请求值 + 已重试次数 + deadline；发 0x05 后进入 pending；收到相符的 0x84 mode → 确认清 pending；每次等 1 s（`UPLINK_MODE_SET_WAIT_MS`）超时未确认 → 重发 0x05（新 seq），最多重发 3 次（`UPLINK_MODE_SET_MAX_RETRY`）；耗尽 → 清 pending，之后任何 0x84 都接受（靠心跳收敛）。窗口内不符的 0x84 仍忽略。抽出 `send_mode_set()` 供首发/重发共用；新增 `Uplink_IsModePending()`（排队未发 / 待确认 / 重试中都算在途） |
| `APP/freertos_app.c/.h` | 新增 `App_ModeUi_Invalidate()`（置 `s_mode_ui_dirty`）；`update_esp_mode_ui()`：`Uplink_IsModePending()` 期间跳过（保持用户翻转后的显示）；dirty 时即使 mode 与上次显示相同也强制回写一次，请求失败/未连接时把开关和标签拨回实际模式 |
| `libraries/src/generated/events_init.c` | `screen_sw_mode` VALUE_CHANGED：取 `lv_event_get_user_data(e)` 拿 `ui`，立即把 `screen_label_mode` 设为 "AI"/"云端"；调 `App_ModeUi_Invalidate()` + `Uplink_RequestModeSet()` |
| 两份 md | 10.10 类型表/模块划分/7 章/8.2/15.12/本节/编译记录同步 |

- 配套约定（已同步 ESP32 侧 paleyonder-d4）：ESP32 处理 0x05 成功后立即主动发一条 0x84 `{"online":N,"mode":N}`，正常情况下 STM32 几十 ms 内收到确认并停止重试，不必等 10 s 心跳。
- EIDE 全量重建 0 Error / 0 Warning：Code=177668 RO=138736 RW=832 ZI=95048（未上机）。

### 12.9 云端下行指令后屏幕开关不跟随：继电器状态同步 UI（12-21）

现象：云端经 ESP32 下发 0x81 指令（如让继电器1 on）后，继电器实际已吸合（上行也能看到变化），但屏幕底部 `screen_sw_1~4` 不动。

原因：`app_downlink` 的 `handle_cmd()`（0x81）和 `Downlink_Process()`（duration_ms 到点自动 Off）只调 `RELAY_Struct.On/Off/Toggle` 改引脚；LVGL 开关只有触摸事件才会变（`lv_obj_add_state/clear_state` 不触发 VALUE_CHANGED），全项目没有任何地方把继电器状态写回 `screen_sw_1~4`。屏幕开关控继电器是单向的。

| 文件 | 改动 |
| --- | --- |
| `APP/freertos_app.c` | 新增 `update_relay_ui()`：每轮读 `RELAY_Struct.Get(0..3)` 打成位图，与上次已显示位图比对，有变化且 `ui_ready && lcd_state` 时持 `xGuiMutex`，把 `screen_sw_1~4` 的 `LV_STATE_CHECKED` 与继电器实际状态对齐（持锁内重新读继电器与开关状态，避免与触摸点击交错；不触发事件回调，不会二次操作继电器）；息屏时不写控件也不更新缓存，亮屏后下一轮自动补上。`vTaskWifi` 主循环里 `update_esp_mode_ui()` 之后调用 |
| 两份 md | 本节 + 编译记录 + 最新编译尺寸同步 |

- 覆盖范围：云端 0x81 on/off/toggle、ch=0 全开/全关、duration_ms 到点自动 Off、屏幕触摸本身——全部以继电器实际状态为准；继电器5 没有屏幕控件不参与同步。
- EIDE 增量构建 0 Error / 0 Warning：Code=177872 RO=138732 RW=832 ZI=95048（未上机）。

### 12.10 芯片型号确认为 STM32F407VGT6，工程配置统一为 VGTx / 1 MB（12-27）

用户确认实板芯片为 **STM32F407VGT6**（1 MB Flash / 128 KB SRAM + 64 KB CCM，100 引脚），解决 12-13 遗留的「uvprojx = VETx（512K）vs eide.yml = VGTx（1M）」不一致。只改器件/Flash 容量配置与文档，**不动任何源码、引脚、协议、UI 参数**，固件体积不变。

| 文件 | 改动 |
| --- | --- |
| `project/MDK(V5)/Project.uvprojx` | `Device` VE→VG（`STM32F407VGTx`）；`Cpu` 的 IROM 0x00080000→0x00100000；`FlashDriverDll` 改为 `-FF0STM32F4xx_1024 -FL0100000 -FP0($$Device:STM32F407VGTx$CMSIS\Flash\STM32F4xx_1024.FLM)`；`RegisterFile` / `SFDFile` 的 `$$Device:` 改 VGTx；`OnChipMemories` 的 IROM 与 OCR_RVCT4 Size 0x80000→0x100000 |
| `project/MDK(V5)/Project.uvoptx` | 调试/下载驱动登记项（CMSIS_AGDI、UL2CM3）的 Flash 算法 512→1024（`STM32F4xx_1024.FLM`、`-FL0100000`、`$$Device:STM32F407VGTx$`） |
| `project/MDK(V5)/.eide/eide.yml` | `deviceName` 本就是 STM32F407VGTx；IROM 段 `size: 0x80000`→`0x100000`（**12-27 这处改动被 EIDE 插件回写覆盖回 0x80000、未进 commit；12-29 审计重新改为 0x100000 并重建验证**） |
| `build/LVGL/Project.sct`、`builder.params`（构建产物，不入库） | 链接脚本 IROM 区 0x00100000；`rom` 524288→1048576（12-27 构建时实际仍是 0x80000 / 524288；12-29 改回 1 MB 后重建，见下） |
| 三份文档 | README、项目详解、本记录：芯片型号 VETx→VGT6（Keil Device 写 `STM32F407VGTx`）、Flash 容量 512 KB→1 MB、占用表更新 |

- EIDE 全量重建 0 Error / 0 Warning：Code=177872 RO-data=138732 RW-data=832 ZI-data=95048（与改前完全一致）。
- Flash：ROM 316,824 B = 309.4 KB / 1024 KB（**30.2%**，HEX 范围 0x08000000–0x0804D597，未变）；RAM：95,880 B = 93.6 KB / 128 KB（73.2%）。
- **12-29 审计复核**：12-27 的 `eide.yml` IROM 改动被 EIDE 插件回写覆盖（`size` 仍为 0x80000，同时插件还改写了 includeList 的 ARMCC 路径），`Project.sct` / `builder.params` 仍按 512 KB 生成 → EIDE 侧实际没切到 1 MB。12-29 已把 `eide.yml` IROM 重新改为 `0x100000`（`builder.params` `rom` 1048576、`Project.sct` 0x00100000）并 `unify_builder --rebuild`：0 Error / 0 Warning，Code=177872 RO=138732 RW=832 ZI=95048（不变），`LR_IROM1` 310.0 KB / 1024.0 KB、`ER_IROM1` 309.2 KB / 1024.0 KB、`RW_IRAM1` 93.6 KB / 128.0 KB。**改 eide.yml 后务必在 VS Code Reload Window，防止 EIDE 用旧缓存再次回写。**

### 12.11 土壤湿度探头换型：电容式 v2.0（TELESKY MK011169）（12-29）

用户换用新土壤湿度探头：**TELESKY MK011169 电容式土壤湿度传感器 v2.0**（Capacitive Soil Moisture Sensor v2.0 / HW-390；说明书 `【telesky旗舰店】MK011169 土壤湿度传感器\产品说明书.doc`）。三路（PA1 / PC0 / PC3）全部换成该探头，**本板除继电器外所有传感器统一 VCC=3.3V 供电**（与 ADC 参考 VDDA 同源，比例式测量），接线与 ADC1+DMA 采样方式不变。

- 探头参数：三线 GND / VCC / AOUT；模块支持 3.3~5.5V，本板统一 VCC=3.3V；AOUT 0~3.0V（STM32 12 位 ADC、3.3V 参考下 3.0V 约对应 raw 3723，不超引脚输入范围）；越湿输出越低（与原驱动方向一致）；插入深度不超过板上红色警戒线。
- 标定（对应说明书「干湿度校准」）：看 UART1 每秒打印的 `SoilRaw:a,b,c`，探头放空气读数填 `SOIL_CAL_DRY_x`，浸入水中的读数填 `SOIL_CAL_WET_x`，改完重编译。
- `BSP_SoilHumidity.h`：探头说明改为该型号；`SOIL_CAL_DRY_1~3` / `SOIL_CAL_WET_1~3` 默认值 4095/1500 → **2081/1041**。换算依据：手册示例 Air=520 / Water=260 是 Arduino 10 位、5V 供电下的读数；本板 VCC=3.3V 供电时输出幅度随电源等比缩小，按同比例换算到 12 位：520/1023×4095≈2081、260/1023×4095≈1041。（10:46 的 commit aa2680f 先按 5V 示例换算成 3154/1577；用户说明三路统一 3.3V 供电后改为 2081/1041。）**仍是占位，需实测后替换。**
- 串口实测（COM4，115200，3.3V 供电）：`SoilRaw` 约 1480~1495 / 1320~1360 / 1200~1245（约 1.0~1.2V），三路都低于旧占位湿点 1577 → `GetPercent()` 截断成 100，这是屏上一直显示 100 的原因（不是 ADC 没初始化，`SOIL_Struct.Init()` 在 `APP_Init()` 里已调用、DMA 正常）。
- `BSP_SoilHumidity.c`：只更新文件头注释的探头说明，代码逻辑/引脚/协议/UI 均未改。
- EIDE `unify_builder --rebuild` 0 Error / 0 Warning：Code=177872 RO-data=138732 RW-data=832 ZI-data=95048（不变）。

---

## 十三、关键结论与遗留问题

**已确认的事实**：

- 文件夹名 “V11.3.0” = FreeRTOS 内核版本；LVGL 为 8.2.0。
- 5 个 FreeRTOS 任务：`vTaskUI`(3)、`vTaskKey`(4)、`vTaskSensor`(4)、`vTaskGPS`(4)、`vTaskWifi`(4)；共享快照 `g_env_temp/humi/soil[3]/human`。
- UI 访问统一由 `ui_set_label()` 持 `xGuiMutex` 并判断 `ui_ready`/`lcd_state`。
- 工具链：Keil MDK 5.43 + ARMCC V5.06 update 7；VS Code + EIDE 可用同一套 ARMCC 构建。
- 最新编译（2026-12-21）：0 Error / 0 Warning，Code=177872 RO=138732 RW=832 ZI=95048。
- 12-20 起屏幕新增 ESP32 模式开关（`screen_sw_mode`，开=AI / 关=云端），经 0x05 帧通知 ESP32，0x84 的 `mode` 字段回同步。

**待上机 / 遗留问题**：

1. **STM32↔ESP32 串口联调未做**：接线 STM32 PC12(TX)→ESP32 GPIO18(RX)、ESP32 GPIO17(TX)→STM32 PD2(RX)、共地，115200 8N1；ESP32 控制台 `status` 看 `stm32 link`；STM32 屏幕看 `ESP32: 连接正常`。
2. **DHT11 仍读不到**：看 UART1 每 2 s 的 `[DHT11] err=N raw=...`（err=2 查 DATA/PB12/供电；err=6 看 raw）。
3. **土壤标定**：12-29 三路全换电容式土壤湿度传感器 v2.0（MK011169，统一 3.3V 供电）；`SOIL_CAL_DRY/WET` 默认 2081/1041 仍是按手册示例换算的占位，需按 UART1 的 `SoilRaw` 实测填（空气=DRY、浸水=WET；实测 raw 约 1489/1348/1230，比占位湿点低，屏上会显示 100）；未接土壤3 时 PC3 悬空读数漂移（可加通道掩码禁用，未做）。
4. **GPS 无响应**：USART3 PB10/PB11，屏幕显示“状态: 模块无响应”，待查接线/模块。
5. **芯片型号**：已确认（12-27）实板为 STM32F407VGT6（1 MB Flash / 128 KB SRAM）；uvprojx、uvoptx、`eide.yml` 已统一为 STM32F407VGTx / 1 MB。当前 Flash 占用 309.4 KB / 1024 KB（30.2%），RAM 93.6 KB / 128 KB（73.2%）。
6. **LCD 按键电平**：代码按高电平=按下、无上拉；待实测后统一。
7. **光照传感器**：`BSP_light.c/.h`、`APP_light.h` 文件仍在但不编译、不初始化。
8. ESP32 侧 `config.h` 的 WiFi / 云平台 / AI 密钥仍为占位。

---

## 十四、编译记录一览

| 日期 | 事件 | 结果 | 尺寸（Code / RO / RW / ZI） |
| --- | --- | --- | --- |
| 12-13 | 修好 AC5 后首次编译 | 0 Error / 0 Warning | 174984 / 166044 / 768 / 92336 |
| 12-15 | DHT11 改造 | 0 Error / 0 Warning | 174392 / 166044 / 772 / 92340 |
| 12-17 | 引脚重构 | 0 Error / 0 Warning | 174200 / 166128 / 760 / 92344 |
| 12-17 下午 | 界面文本改造 | 0 Error / 0 Warning | 174452 / 155004 / 760 / 92344 |
| 12-17 晚 | 土壤标定 + DHT11 诊断 + 继电器控制 | 0 Error / 0 Warning | 174896 / 155040 / 772 / 92348 |
| 12-19 | 屏幕开关只控继电器 | 0 Error / 0 Warning | 174924 / 137876 / 764 / 92348 |
| 12-19 | 帧协议 + ESP32 状态标签 | 0 Error / 0 Warning | 177532 / 138020 / 824 / 95040 |
| 12-20 | 审计整改（Keil UV4） | 0 Error / 0 Warning | 176744 / 138024 / 824 / 95040 |
| 12-20 | 审计整改（EIDE 全量重建） | 0 Error / 0 Warning | 176744 / 138020 / 820 / 95036 |
| 12-20 | UI 缺字修复 + 模式开关（Keil） | 0 Error / 0 Warning | 177436 / 138732 / 824 / 95048 |
| 12-20 | UI 缺字修复 + 模式开关（EIDE） | 0 Error / 0 Warning | 177436 / 138736 / 820 / 95044 |
| 12-20 | ui_set_label 文本去抖（EIDE） | 0 Error / 0 Warning | 177452 / 138736 / 820 / 95044 |
| 12-21 | 审计 P2 模式确认窗口（EIDE） | 0 Error / 0 Warning | 177532 / 138736 / 828 / 95044 |
| 12-21 | P2 代码化：0x05 重试 + 标签即时反馈（EIDE） | 0 Error / 0 Warning | 177668 / 138736 / 832 / 95048 |
| 12-21 | 下行继电器指令同步屏幕开关（EIDE） | 0 Error / 0 Warning | 177872 / 138732 / 832 / 95048 |
| 12-27 | 芯片统一为 STM32F407VGT6（VGTx / 1 MB，EIDE 全量重建） | 0 Error / 0 Warning | 177872 / 138732 / 832 / 95048 |
| 12-29 | 土壤探头换型（电容式 v2.0 MK011169，仅改标定默认值与注释，EIDE 全量重建） | 0 Error / 0 Warning | 177872 / 138732 / 832 / 95048 |

---

## 十五、附：记录来源会话

| 会话 | 日期（本地时间） | 会话文件 |
| --- | --- | --- |
| Keil5 修复 | 2026-12-13 15:03–16:49 | `~\.claude\projects\C--Users-PaleYonder\0336b879-28a9-4ba5-9a59-1bef6eae8217.jsonl` |
| 项目通读 + 详解 md | 2026-12-13 20:23–20:30 | `~\.claude\projects\C--Users-PaleYonder\a40d5c1c-434e-421d-af5d-1e186b1f6432.jsonl` |
| DHT11 方案评估 | 2026-12-14 20:27–20:37 | `~\.claude\projects\C--Users-PaleYonder\845f6813-6151-4682-9803-10eeb0af2650.jsonl` |
| DHT11 改造实施 | 2026-12-15 16:26–16:33 | `~\.claude\projects\C--Users-PaleYonder-Desktop\df9cd684-0dce-4251-8e01-f0cb9c2eae1a.jsonl` |
| 按《配置使用情况23.xlsx》重构引脚 | 2026-12-17 | 会话 `392c09e6-a211-4291-bf14-3dc56a1b36ee` |
| 土壤标定 + DHT11 诊断 + 继电器控制 | 2026-12-17 晚 | 会话 `13c3d3fe-ff9e-4d87-b7eb-d8d20f24ba4b` |
| 屏幕开关改控继电器 | 2026-12-19 | 会话 `8e60adec-429d-4b4f-87ac-d83a8a6caf5c` |
| ESP32 网关联动（STM32 侧帧协议） | 2026-12-19 | 会话 `8e60adec-429d-4b4f-87ac-d83a8a6caf5c` |
| VS Code + EIDE 开发环境 | 2026-12-19 | 会话 `27cb0f9e-5379-4f3c-8f25-d24ca3683923` |
| 代码审计整改 + 文档精简 | 2026-12-20 | 本会话 |
| 芯片型号统一为 STM32F407VGT6 / 1 MB | 2026-12-27 | 本会话 |
| 土壤探头换型（电容式 v2.0 MK011169） | 2026-12-29 | 本会话 |
