# FreeRTOS & LVGL_project 升级V11.3.0 —— 项目全过程记录

> 整理日期：2026-12-17
> 项目路径：`C:\Users\PaleYonder\Desktop\FreeRTOS_LVGL_v11.3.0`（12-17 由原名 `FreeRTOS &LVGL_project 升级V11.3.0` 改名）
> 记录来源：2026-12-13 ～ 2026-12-15 的四次 Claude Code 对话记录 + 项目目录现状核对
> 说明：文中时间均为北京时间（UTC+8）

---

## 目录

1. [项目速览](#一项目速览)
2. [时间线总览](#二时间线总览)
3. [会话一：Keil5 故障排查与修复（12-13 下午）](#三会话一keil5-故障排查与修复2026-12-13-下午)
4. [会话二：项目通读与详解文档（12-13 晚）](#四会话二项目通读与详解文档2026-12-13-晚)
5. [会话三：DHT11 改造方案评估（12-14 晚）](#五会话三dht11-改造方案评估2026-12-14-晚)
6. [会话四：DHT11 改造实施（12-15 下午）](#六会话四dht11-改造实施2026-12-15-下午)
7. [项目文件与改动清单](#七项目文件与改动清单)
8. [关键结论与待确认事项](#八关键结论与待确认事项)
9. [会话五：按《配置使用情况23.xlsx》重构引脚（12-17）](#十会话五按配置使用情况23xlsx重构引脚2026-12-17)
10. [会话六：土壤标定 + DHT11 诊断 + 继电器 WiFi 控制（12-17 晚）](#十一会话六土壤标定--dht11-诊断--继电器-wifi-控制2026-12-17-晚)
11. [会话七：屏幕 4 个开关只控继电器 + 标签改「继电器」（12-19）](#十二会话七屏幕-4-个开关只控继电器--标签改继电器2026-12-19)
12. [会话八：ESP32 网关联动——STM32 侧串口帧协议（12-19）](#十三会话八esp32-网关联动stm32-侧串口帧协议2026-12-19)
13. [会话九：VS Code + EIDE 开发环境（12-19）](#十四会话九vs-code--eide-开发环境2026-12-19)
14. [附：记录来源会话](#十五附记录来源会话)

---

## 一、项目速览

| 项目                   | 内容                                                                                                               |
| -------------------- | ---------------------------------------------------------------------------------------------------------------- |
| 项目名称                 | FreeRTOS &LVGL_project 升级V11.3.0                                                                                 |
| 主控                   | STM32F407VETx（Cortex-M4F，512 KB Flash / 128 KB SRAM）                                                             |
| 实时内核                 | FreeRTOS V11.3.0（重启式为抢占调度，heap_4，总堆 20 KB，tick 1000 Hz）——文件夹名里的“升级 V11.3.0”指的就是它                                 |
| GUI                  | LVGL 8.2.0，16 位色，240×320 SPI 触摸屏，UI 由 NXP GUI Guider 生成                                                          |
| 固件库                  | STM32F4xx 标准外设库（StdPeriph），非 HAL                                                                                 |
| 开发环境                 | Keil MDK-ARM Plus 5.43，ARMCC V5.06 update 7 (build 960)（AC5）                                                     |
| 工程文件                 | `project/MDK(V5)/Project.uvprojx`（另有 EIDE 配置 `.eide/eide.yml`）                                                   |
| 温湿度传感器               | 原 SHT3x（I2C1）→ 2026-12-15 改为 **DHT11**（单总线，DATA=PB6）；2026-12-17 改 **PB12**                                                             |
| 其他外设                 | 土壤湿度×3（ADC1_IN1/IN10/IN13 = PA1/PC0/PC3，DMA）、人体红外×2（SR501，PC1/PC2）、继电器×5（PD0/PD1/PD3/PD4/PD5）、GPS（USART3）、WiFi（UART5）、FT6336 触摸（软 I2C）、SPI LCD、4 路 LED、按键、背光 PWM（光照传感器 PC0 已停用，见第十章） |
| 编译状态                 | 0 Error(s) / 0 Warning(s)                                                                                        |
| 最近一次记录在案的编译结果（12-15） | Code=174392 RO-data=166044 RW-data=772 ZI-data=92340（≈340 KB Flash / ≈93 KB RAM）                                 |
| 项目详解文档               | `STM32F407_FreeRTOS_LVGL项目详解.md`（约 43 KB，12-13 初稿、12-15 更新为 DHT11 版）                                             |

当前顶层结构：

```text
FreeRTOS &LVGL_project 升级V11.3.0/
├── STM32F407_FreeRTOS_LVGL项目详解.md
└── STM32F407_ProjectTemplate/
    ├── APP/                # 应用层接口（含 APP_dht11.h / APP_light.h）
    ├── bsp/                # 板级驱动（含 BSP_dht11/、BSP_light/；原 BSP_sht3x/ 已删除）
    ├── docs/
    ├── FreeRTOS/
    ├── libraries/
    ├── Middlewares/LVGL/
    ├── module/
    ├── project/MDK(V5)/     # Keil 工程与编译产物
    ├── User/
    ├── 配置使用情况.xlsx
    └── ADC_Resource_Table.xlsx
```

同目录桌面侧还有原始备份压缩包 `FreeRTOS &LVGL_project 升级V11.3.0.rar`（335,755,928 字节，2026-12-12 12:33）。

---

## 二、时间线总览

| 时间 | 会话 | 做了什么 | 结果 |
| --- | --- | --- | --- |
| 12-12 12:33 | — | 桌面上有项目压缩包 `.rar`（335.8 MB） | 备份存在 |
| 12-13 15:03–16:49 | 会话一 | Keil5 打开任意工程弹 `Error loading software packs`；接着发现 AC5 编译器缺失；体检、安装 AC5、改工程编译器字段 | 弹窗消除；AC5 装好；0 Error(s), 0 Warning(s) |
| 12-13 20:23–20:30 | 会话二 | 通读项目所有自有代码、配置、文档、Excel，出全面分析并写详细 md | 生成《STM32F407_FreeRTOS_LVGL项目详解.md》（18 章） |
| 12-14 20:27–20:37 | 会话三 | 评估把温湿度从 SHT3x 改为 DHT11 需要改哪些；问工时要多少；问光照传感器型号 | 给出完整改造方案与工时估算，未改代码 |
| 12-15 16:26–16:33 | 会话四 | 实际实施 DHT11 改造：新建 `BSP_dht11/` 与 `BSP_light/`，拆 APP 接口，改组工程文件，更新文档与 Excel | 0 Error(s), 0 Warning(s)；Code=174392 RO=166044 RW=772 ZI=92340 |
| 12-17 | 本记录 | 汇总全部记录 | 本 md 文档 |
| 12-17 13:5x– | 会话五 | 按桌面《配置使用情况23.xlsx》重构引脚：3 路土壤（ADC1+DMA）、2 路 SR501、5 路继电器、DHT11→PB12，停用光照；先做两份备份 | 0 Error(s), 0 Warning(s)；Code=174200 RO=166128 RW=760 ZI=92344 |

---

## 三、会话一：Keil5 故障排查与修复（2026-12-13 下午）

### 3.1 用户提问（原文）

> 我的keil5有问题"C:\Users\PaleYonder\Desktop\屏幕截图 2026-12-13 145536.png" "C:\Users\PaleYonder\Desktop\屏幕截图 2026-12-13 145624.png"

### 3.2 排查过程要点（过程记录）

- 截图内容：两个弹出框同为 `Error loading software packs` / `Run-Time Environment might work incorrectly`。
- 检查 pack 目录：`D:\Keil_v5\ARM\Packs\pack.idx` 为 0 字节（索引被截断）。
- 工程引用 `Keil.STM32F4xx_DFP.3.1.1`——面向 CubeMX 的精简版 DFP，不含启动文件、system 文件和 CMSIS device header；老工程需要的是 2.17.1。但装回 2.17.1 后弹窗仍在，说明是某个已安装 pack 自身损坏。
- 用 uVision 批处理 + 枚举窗口控件文本复现了弹窗；确认**任何工程**打开都会弹，属全局 pack 数据库问题。
- 二分排查：只留 ARM+Keil 时弹窗消失 → 锁定问题在 `AlifSemiconductor / AnalogDevices / Arm-Packs`；最终定位到 **`AnalogDevices\ADSP-SC83x_FreeRTOS-OSAL 1.0.0`** 这个 pack：它的 pdsc 声明依赖 `AnalogDevices.ADSP-SC83x_DFP 1.10.0`，但本机没装这个依赖，uVision 5.43 加载 pack 数据库解析失败即弹框。
- 途中还发现第二个独立问题：工程 Target 指定 ARM Compiler 5.06 update 6（AC5），但机器只装了 AC6 6.24，全盘没有 `armcc.exe`。
- 排查过程中改动过的工程文件、临时 junction、挪走的 pack 已全部还原/清理。
- 用 Keil 自带 `cpackget` 卸载了 `AnalogDevices::ADSP-SC83x_FreeRTOS-OSAL@1.0.0`，验证弹窗消失。
- 另做了一轮 Keil5 体检：29 个 pack、.Download 28 个压缩包、20 份 sha1 清单逐文件校验全部一致；pdsc 全部合法；AC6 与许可证（MDK Plus 5.43）正常；调试器 DLL 齐全。
- 体检发现的其他问题：
  1. AC5 缺失（阻断编译）——已后续安装；
  2. `D:\TOOLS.INI`（C51 配置）里的 `TOOL_VARIANT=mdk_lite` 隐患 —— 已改为 `mdk_std`（备份 `D:\TOOLS.INI.bak-20261213`）；
  3. 旧空 pack 仓库 `D:\Keil_v5\ARM\PACK`（大写，135 MB，0 个已装 pack）残留 —— 已删除；
  4. `TOOLS.INI` 里 GCC PATH1 指向不存在的路径（死条目，不影响）；
  5. STM32F4 DFP 3.1.1 是 CubeMX 精简版（工程自带 `libraries/CMSIS` 所以能编译）；
  6. 工程 uvprojx 芯片写的是 **STM32F407VETx（512K）**，而 EIDE 的 `eide.yml` 写的是 **STM32F407VGTx（1M）**，两者不一致，建议核对丝印确认（未改）。
- 用户下载了 AC5 安装包 `ARMCompiler_506_Windows_x86_b960.zip`（5.06 update 7, build 960）放到桌面；已装到 `D:\Keil_v5\ARM\ARMCC`，写入 TOOLS.INI `ARMCCPATH1=".\ARMCC" ("V5.06 update 7 (build 960)")`，uVision 已识别。
- 由于 uVision 对编译器版本精确匹配（工程写的是 update 6 build 750），用户确认方案 A 后，把工程里 `pArmCC`/`pCCUsed` 两个字段改成 `V5.06 update 7 (build 960)`（只改这两处，其余未动）。

### 3.3 修复结论（助手原文）

> 修好了，**只动了 Keil 自己的 pack 仓库**，你的工程文件已原样还原。
>
> ## 问题原因
>
> 不是 STM32 pack 的问题，而是这个和 STM32 毫无关系的 pack：
>
> ```
> AnalogDevices\ADSP-SC83x_FreeRTOS-OSAL\1.0.0
> ```
>
> 它的 pdsc 里声明依赖 `AnalogDevices.ADSP-SC83x_DFP 1.10.0`，但这个依赖本机根本没装。uVision 5.43 在**打开任意工程**、加载 pack 数据库时解析依赖失败，就弹出 `Error loading software packs`（不打开工程时不会触发，所以看起来像是某个工程坏了）。
>
> 我用二分法逐个排除确认的：把 30 个已安装 pack 分组移出/放回，只有放回 `AnalogDevices` 这一组时弹窗必现。
>
> ## 已做的处理
>
> - 用 Keil 自带的 `cpackget` 卸载了 `AnalogDevices::ADSP-SC83x_FreeRTOS-OSAL@1.0.0`
> - 验证：重新打开你的 `Project.uvprojx`，弹窗不再出现
> - 排查过程中我改过的工程文件、临时 junction、挪走的 pack 全部已还原/清理；`Project.uvprojx` 里仍是原来的 `Keil.STM32F4xx_DFP.3.1.1`（uVision 自己可能刷新了窗口布局文件 `.uvoptx/.uvguix`，那不是内容改动）
>
> ## 另一个独立问题（编译会撞上）
>
> 你的工程 Target 指定的是 **ARM Compiler 5.06 update 6（AC5）**，而这台机器的 MDK 5.43 只装了 **AC6 6.24**，全盘没有 `armcc.exe`。所以点编译会是：
>
> ```
> *** Target 'LVGL' uses ARM-Compiler 'V5.06 update 6 (build 750)' which is not available.
> *** Build aborted.
> ```
>
> 两条路：
> 1. 装 Arm Compiler 5（Keil 官网的 legacy 独立组件，装完 uVision 自动识别）——保持工程不动；
> 2. 在 `Options for Target → Target → ARM Compiler` 里换成 V6.24——要改工程设置，StdPeriph 老代码可能还要少量适配。
>
> 要处理这个的话告诉我选哪条，我不会擅自动你的工程。

用户选择：`1`（安装 AC5）。

### 3.4 体检结论（助手原文节选）

## 已修复

`AnalogDevices.ADSP-SC83x_FreeRTOS-OSAL 1.0.0` 已卸载。这是打开任意工程都会弹 `Error loading software packs` 的原因，现在已验证不再弹出。

## 体检结果

| 项目 | 状态 | 说明 |
| --- | --- | --- |
| Pack 库 | ✅ | 29 个 pack；`.Download` 里 28 个压缩包全部完整；20 份 sha1 清单逐文件校验全部一致（含 Arm-2D 1716 个文件、CMSIS 2086 个） |
| 已装 pdsc | ✅ | 全部 XML 合法，版本目录与 `<releases>` 一致 |
| AC6 编译器 | ✅ | Arm Compiler for Embedded 6.24，可用 |
| 许可证 | ✅ | armclang 报告 `Product: MDK Plus 5.43`，非 Lite |
| 调试器组件 | ✅ | ST-Link / J-Link / CMSIS-DAP / ULINK 的 DLL 都在（本机当前没插调试器，无法实测） |
| CMSIS-Toolbox | ✅ | cbuild 2.10.0、cpackget 2.1.8 |

## 发现的其他问题

1. **AC5 编译器缺失**（编译阻断，就是你要装的这个）  
   全盘没有 `armcc.exe`，MDK 5.43 只带 AC6。

2. **`D:\TOOLS.INI` 有隐患** ⚠️  
   这是 C51 的配置文件，里面写着 `TOOL_VARIANT=mdk_lite`。如果哪天 uVision 从 `D:\` 启动读到了它，会变成 Lite 模式（32KB 代码限制）。真正的 MDK 配置在 `D:\Keil_v5\TOOLS.INI`（`mdk_std`，正常）。

3. **旧 pack 根目录残留** ⚠️  
   `D:\Keil_v5\ARM\PACK`（大写）是 2025-08-20 安装时的空仓库，135 MB、0 个已装 pack。当前实际用的是 `ARM\Packs`，这个只是占空间、容易混淆。

4. **GCC 路径无效**：TOOLS.INI 里 `PATH1="C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\14.3 rel1\"` 实际不存在。不影响 ARMCC 编译，只是死条目。

5. **STM32F4 DFP 3.1.1 是 CubeMX 精简版**：不含 device header / 启动文件。你工程自带 `libraries/CMSIS` 所以能编译；以后若想用 RTE 或 CubeMX 流程，需要 2.x DFP 或 CubeMX 生成代码。

6. **工程自身（我没改）**：uvprojx 选的芯片是 **STM32F407VETx（512K Flash）**，但 EIDE 配置 `eide.yml` 里写的是 **STM32F407VGTx（1M Flash）**。两者不一致，建议确认真实板子型号，否则链接/烧录范围会不对。

## AC5 怎么装

Arm 从 2025 年起把 AC5 下载放到了登录墙后面，脚本抓不到，需要你登录一下：
1. 打开 https://developer.arm.com/downloads/view/ACOMP5 （会跳到 support.arm.com）
2. 登录 Arm 账号，下载 **Arm Compiler 5.06 update 7** 的 Windows 安装包
3. 把下载好的文件路径发我，我负责装到 `D:\Keil_v5\ARM\ARMCC` 并写进 TOOLS.INI

小提醒：你工程里记录的是 **5.06 update 6 (build 750)**，官方现在只给 u7。装好我会先测；如果 uVision 只认 u7，需要在 `Options for Target → Target` 里把编译器改成 u7（这一步会改工程设置，我会先问你）。

第 2、3 条要不要我顺手清掉？（`D:\TOOLS.INI` 改名 / 删掉 135MB 的旧 `PACK` 目录）

用户回复：`2，3条要，我已经下载好了放到桌面上了`

### 3.5 AC5 安装与最终编译（助手原文）

## 已完成

1. **AC5 装好了**  
   - 位置：`D:\Keil_v5\ARM\ARMCC`（bin / bin64 / include / lib / sw 齐全）
   - 版本：`ARM Compiler 5.06 update 7 (build 960)`，识别为 MDK Plus 5.43
   - 已写入 TOOLS.INI：`ARMCCPATH1=".\ARMCC" ("V5.06 update 7 (build 960)")`
   - 实测 uVision 能调用：编译日志已打出 `*** Using Compiler 'V5.06 update 7 (build 960)', folder: 'D:\Keil_v5\ARM\ARMCC\Bin'` 并开始汇编

2. **第 2 条**：`D:\TOOLS.INI` 的 `TOOL_VARIANT` 已从 `mdk_lite` 改为 `mdk_std`（备份在 `D:\TOOLS.INI.bak-20261213`）

3. **第 3 条**：旧的空 pack 仓库 `D:\Keil_v5\ARM\PACK`（135 MB）已删除

4. 重新打开你的工程验证：**不再弹 pack 错误**；工程文件保持原样（`PackID` 仍是 3.1.1，`pArmCC` 仍是 update 6）

## 还差最后一步（需要你拍板）

uVision 对编译器版本是**精确匹配**：工程里写死的是 `V5.06 update 6 (build 750)`，你下载到的是 update 7。我试过只改 TOOLS.INI 里的标签去“冒充”u6，uVision 会实际去查编译器真实版本，不认。

所以要么：
- **方案 A（推荐）**：我把工程里 2 个字段改成 `V5.06 update 7 (build 960)`。这等价于在 Keil 里 `Options for Target → Target → ARM Compiler` 手动选一次 u7，只改编译器字段，不碰任何代码/配置。
- **方案 B**：工程完全不动，但需要 **AC5 update 6 (build 750)**——只有旧版 MDK 5.31～5.34 才带，现在 Arm 官网不提供公开下载了。

要我按方案 A 改吗？你说一声我就改，改完直接跑一次完整编译验证。

用户回复：`a`（同意方案 A）

### 3.6 最终结果（助手原文）

> 搞定，完整编译通过。
>
> ## 编译结果
>
> ```
> *** Using Compiler 'V5.06 update 7 (build 960)', folder: 'D:\Keil_v5\ARM\ARMCC\Bin'
> linking...
> Program Size: Code=174984 RO-data=166044 RW-data=768 ZI-data=92336
> ".\Objects\Project.axf" - 0 Error(s), 0 Warning(s).
> Build Time Elapsed: 00:00:15
> ```
>
> 产物已生成：
> - `Objects\Project.axf`（5.2 MB）
> - `Objects\Project.hex`（937 KB）
>
> ## 本次对 Keil5 的全部改动
>
> | # | 改动 | 说明 |
> | --- | --- | --- |
> | 1 | 卸载 `AnalogDevices.ADSP-SC83x_FreeRTOS-OSAL 1.0.0` | 缺依赖导致 `Error loading software packs`，已消除 |
> | 2 | 安装 AC5 u7 到 `D:\Keil_v5\ARM\ARMCC` | 5.06 update 7 (build 960)，已写入 TOOLS.INI |
> | 3 | `D:\TOOLS.INI` 的 `TOOL_VARIANT` 改为 `mdk_std` | 备份保留在 `D:\TOOLS.INI.bak-20261213` |
> | 4 | 删除旧空 pack 仓库 `D:\Keil_v5\ARM\PACK` | 135 MB |
> | 5 | 工程编译器字段 `pArmCC`/`pCCUsed` → u7 build 960 | 你同意的方案 A，只改了这两处；`PackID`、代码、配置都没动 |
>
> 临时文件已清理，桌面上的 `ARMCompiler_506_Windows_x86_b960.zip` 是你下载的，我没动。
>
> ## 还剩一个建议确认的点（我没改）
>
> 工程 uvprojx 里的芯片是 **STM32F407VETx（512K Flash）**，而 `eide.yml` 里是 **STM32F407VGTx（1M Flash）**。如果板子实际是 VG 而工程按 VE 链接，1M 空间用不满；反之如果按 VG 烧录到 VE 芯片会出问题。建议看一眼芯片丝印确认。要改的话告诉我。

---

## 四、会话二：项目通读与详解文档（2026-12-13 晚）

### 4.1 用户提问（原文）

> （"C:\Users\PaleYonder\Desktop\FreeRTOS &LVGL_project
>   升级V11.3.0"）你把这个文件夹中的所有东西都读一遍然后分析然后最终告诉我是什么内容写的啥

### 4.2 助手分析（原文）

我把这个文件夹里**项目自己的代码、配置、文档和 Excel** 都读完了（LVGL/Keil 器件包那几千个第三方文件只做了结构核对，不逐行读）。下面按“是什么 → 怎么跑 → 写了啥 → 有什么坑”给你讲清楚。

---

## 一、一句话结论

这是一个 **STM32F407VET6 的嵌入式综合项目模板**（Keil MDK5 工程），运行在 **FreeRTOS V11.3.0 + LVGL 8.2.0** 上，用标准外设库（StdPeriph）驱动一块 **240×320 SPI 触摸屏**，实现一个“**环境监测 + GPS 定位 + WiFi 上报 + 触摸屏控制**”的多任务小系统。文件夹名里的 **V11.3.0 指的正是 FreeRTOS 内核升级到 V11.3.0**（`tasks.c` 里明确写着 `tskKERNEL_VERSION_NUMBER "V11.3.0"`），不是 LVGL 版本。

---

## 二、目录结构：哪些是自己写的，哪些是“库存”

| 目录 | 内容 | 性质 |
| --- | --- | --- |
| `User/main.c` | 只有 15 行：调 `APP_Init()` 然后死循环 | 自写，入口 |
| `APP/` | 应用层：`APP.c`、`freertos_app.c` 及各外设的“面向对象”接口头文件 | **自写核心** |
| `bsp/` | 板级驱动：LCD、触摸 FT6336、LED、按键、SHT3x、光照、土壤湿度、人体红外、UART、WiFi、GPS | **自写驱动** |
| `libraries/` | CMSIS + STM32F4 标准外设库 + **GUI Guider 生成的 UI 代码**（`libraries/src/generated`、`custom`） | 混合 |
| `Middlewares/LVGL/` | LVGL 8.2.0 源码 + 移植层 `lv_port_disp/indev` + 官方 demo（stress/benchmark/music） | 第三方 |
| `FreeRTOS/` | FreeRTOS V11.3.0 内核 + `FreeRTOSConfig.h` + `heap_4.c` + Cortex-M4F 端口 | 第三方 |
| `module/` | `stm32f4xx_conf.h` 外设库裁剪配置、`stm32f4xx_it.c` 中断向量 | 配置 |
| `project/MDK(V5)/` | Keil 工程 `Project.uvprojx`、`.eide`（EIDE 配置）、编译产物 `Objects/`、`Listings/`、`build/` | 工程 |
| `docs/` | 《STM32 ADC+DMA AI 对话公式手册》Markdown + Excel | 自写文档 |
| 根目录 3 个 xlsx | ADC 资源表、全项目引脚/外设使用情况表 | 自写资料 |

`libraries/src/main.c` 是 GUI Guider 的 PC 模拟器入口，不参与单片机编译；`APP_oled.h`、`APP_ap3216c.h`、`APP_exti_key.h` 是**只有声明、没有实现、工程里也没编译**的遗留接口。

---

## 三、程序是怎么跑的

### 启动流程（`APP/APP.c`）

1. `NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4)` —— 4 位抢占优先级（FreeRTOS 要求）。
2. **硬件初始化**：LCD → LED → 按键 → SHT3x 温湿度 → 光照 → 土壤湿度 → 人体红外 → UART1(115200) → GPS(USART3, 9600) → WiFi(UART5, 115200)。
3. **LVGL 初始化**：`lv_init()` → 注册显示/触摸端口 → `events_init()`。
4. `FreeRTOS_App_Init()`：建互斥锁、创建 5 个任务、启动调度器（`main` 的 `while(1)` 永远不会执行到）。

### 5 个 FreeRTOS 任务（`APP/freertos_app.c`）

| 任务 | 优先级 | 栈 | 干什么 |
| --- | --- | --- | --- |
| `vTaskUI` | 3 | 1024 | 先 `setup_ui()` 建界面，之后每 10 ms 调 `lv_timer_handler()`；**息屏时直接断流**，不跑 LVGL |
| `vTaskKey` | 4 | 256 | 每 20 ms 扫按键：KEY1~4 翻转 4 个 LED；**KEY5 控制亮屏/息屏**（同时让 FT6336 触摸芯片休眠/唤醒、背光 PWM 归零/恢复，并记忆亮度滑块值） |
| `vTaskSensor` | 4 | 512 | 每 20 ms 读 SHT3x 温湿度、光照、土壤湿度、人体红外，格式化后刷新屏幕标签 |
| `vTaskGPS` | 4 | 1024 | `WaitForNewData(1500ms)` 阻塞等 NMEA 数据，解析后显示日期/时间(UTC+8)/经纬度/速度/四大卫星系统颗数 |
| `vTaskWifi` | 4 | 512 | 收 WiFi 串口字节做 LED 开关命令（`0x01/0x11`…）；每 1 s 发一帧 JSON 环境数据，并通过调试串口打印人体状态 |

**关键设计**：LVGL 不是线程安全的，代码用一把 `xGuiMutex` 互斥锁保护所有跨任务刷屏操作，并用 `ui_ready` + `lcd_state` 双重判断，保证“界面没建好”或“息屏”时不抢锁、不刷屏。这套“息屏断流”连招是这个项目比较用心的低功耗写法。

---

## 四、屏幕 UI 写了什么（`setup_scr_screen.c`，240×320）

- 背景：从 `#7bc1f5` 到 `#8761a4` 的横向渐变色。
- 左上角三行：`温度:` `湿度:` `光照:` + 实时数值。
- 中部：纬度、经度、地面速率、日期、时间，以及 `美国 GPS / 中国 北斗 / 俄罗斯 GLO / 欧盟 伽利略 / 总计卫星数` 五颗星计数标签。
- 底部 `y=253` 一排：4 个 LVGL 开关（Led1~Led4），点开关直接翻转对应 LED。
- 右侧 `x=215`：一条竖直亮度滑块，范围 **50~1000**，拖动实时改 TIM4_CH3 PWM 占空比调背光。
- 中文字全部用 `User/my_chinese_font.c`（约 797 KB 的自定义点阵字库）渲染，因为 LVGL 自带 Montserrat 不含中文。

---

## 五、硬件用的是哪些引脚（来自 `配置使用情况.xlsx`）

| 功能 | 外设/引脚 |
| --- | --- |
| LCD（SPI1） | SCK=PA5，MOSI=PB5，CS=PE14，DC=PD14，RST=PE1 |
| LCD 背光 | PB8 / TIM4_CH3，1 kHz PWM |
| 触摸 FT6336 | 软件 I2C：SCL=PD10，SDA=PE13，INT=PE2（EXTI2） |
| LED1~4 | PE4 / PE5 / PE6 / PE7 |
| 按键 KEY1~4 | PE9 / PE10 / PE11 / PE12（高电平按下） |
| 光照 | PC0 → **ADC1_IN10 + DMA2_Stream0_Ch0 循环模式** |
| 土壤湿度 | PB1 → **ADC2_IN9，单次转换 + ADC 中断 + FreeRTOS 信号量**（无 DMA） |
| 人体红外 | PC1 |
| SHT3x 温湿度 | 硬件 I2C1：PB6/PB7 |
| 调试串口 | USART1：PA9/PA10，DMA 收发 |
| WiFi | UART5：PC12(TX)/PD2(RX)，DMA 收发 |
| GPS（DX-GP22） | USART3：PB10/PB11，DMA1_Stream1_Ch4 + IDLE 空闲中断 |

代码里的驱动实现与这张表基本一一对应，GPS 部分还兼容了 `$GNGGA/$GNGSA` 这类多系统 NMEA 语句，能区分 GPS/北斗/GLONASS/伽利略。

---

## 六、技术栈与版本

| 项目 | 版本/配置 |
| --- | --- |
| MCU | STM32F407VETx（Cortex-M4F，512 KB Flash / 128 KB RAM） |
| 开发环境 | Keil MDK-ARM Plus **5.43**，ARMCC **V5.06 update 7**（AC5），C99，-O3 |
| 固件库 | STM32F4xx 标准外设库（StdPeriph） |
| RTOS | **FreeRTOS V11.3.0**，`heap_4`，总堆 **20 KB**，tick 1000 Hz，最大优先级 5 |
| GUI | **LVGL 8.2.0**，16 位色，LVGL 内存池 32 KB，tick 取自 `xTaskGetTickCount()`，单缓冲 `240×40` 行缓冲 + DMA 刷屏 |
| UI 生成 | NXP **GUI Guider** 生成（`gui_guider.c/h`、`setup_scr_screen.c`、`events_init.c`） |
| 架构风格 | 用“函数指针结构体”做 OOP 封装：`LED`、`KEY`、`SHT3X_Struct`、`LIGHT_Struct`、`SOIL_Struct`、`HumanIR_Struct`、`UART`、`WIFI`、`GPS_Dev` |

---

## 七、`docs` 和三个 Excel 里写的什么

1. **《STM32_ADC_DMA_AI对话公式手册》**（md 约 2 万字符 + 同名 xlsx，2026-06-27 创建）：
   - 先澄清 ADC 通道 ≠ DMA Channel 的常见误区；
   - 总结 **10 种 ADC+DMA 配置场景**（查询、中断、DMA 单次、DMA 循环、多通道扫描、多 ADC 独立、双 ADC 同步等），每种都有适用场景、优缺点和“可直接复制给 AI 的提问公式”；
   - 附万能提问模板、易混淆词对照、避坑 6 条、ADC↔DMA 映射速查表、决策树；
   - 最后一节明确标注了本项目当前用法：光照 = 场景 4（ADC1 循环 DMA），土壤 = 场景 2（ADC2 中断+信号量）。
2. **`ADC_Resource_Table.xlsx`**：STM32F4 引脚→ADC 通道对照表、ADC1/2/3 的 DMA 映射、当前项目占用情况。
3. **`配置使用情况.xlsx`**：整个项目的 GPIO / ADC / SPI / USART / I2C / DMA / TIM / EXTI 资源总表，就是上面第五部分那张表的数据源。

---

## 八、编译产物

`project/MDK(V5)/Objects/` 里有 **2026-12-13 18:55 刚编译成功**的产物：

- `Project.axf`（5.4 MB）、`Project.hex`（约 960 KB）
- 构建日志：**0 Error，0 Warning**
- 占用：Code 174,984 B + RO 166,044 B ≈ **341 KB Flash / 512 KB**；RW 768 B + ZI 92,336 B ≈ **93 KB RAM / 128 KB**

同目录下还有 6 月份的 `W25Q128_*` 旧工程产物，属于历史遗留，不影响当前工程。

---

## 九、几个值得注意的点

1. **版本注释有“历史残留”**：`FreeRTOSConfig.h` 开头还是 V9.0.0 的 GPL 版权头，注释写“总大小 75KB”，实际 `configTOTAL_HEAP_SIZE` 是 20 KB；`BSP_sht3x.h` 注释写光照传感器是“ADC2”，实际代码和表里都是 ADC1。这些只是注释过期，功能没错。
2. **有未使用的遗留代码**：`APP_oled.h`、`APP_ap3216c.h`、`APP_exti_key.h` 只有接口头、没有实现也没进编译；`libraries/src/main.c` 是 GUI Guider 模拟器入口；`Middlewares/LVGL/GUI_APP` 下的 benchmark/music 等 demo 也没编进去，只有 `lv_demo_stress.h` 被 `APP.h` include 了。
3. **实时性设计**：UI 任务优先级最低（3），按键/传感器/GPS/WiFi 都是 4；GPS 任务会阻塞最多 1.5 s，但调度器会让出 CPU，不会卡死界面。土壤湿度一次采样 30 次、每次 5 ms，所以传感器任务实际约 170 ms 刷一次，不是 20 ms。
4. **“升级 V11.3.0”体现在内核**：从旧版 FreeRTOS 迁到 V11.3.0 后，API 基本兼容，但 V11 的 `xTaskCreate` 等接口、`config` 宏和 heap 方案需要按新内核确认——这份工程已经能 0 错误编译通过，说明迁移是完成的。

**总结一句**：这不是一个单纯的“点灯模板”，而是一个已经跑通的多任务综合项目——STM32F407 + FreeRTOS 11.3.0 + LVGL 8.2 触摸 GUI + 5 类传感器 + GPS 多系统定位 + WiFi 数据上报，配套还有一份写给 AI 用的 ADC/DMA 配置手册和完整的引脚资源表，代码组织是“APP 应用层 / BSP 驱动层 / 中间件”分层 + OOP 函数指针接口，中文注释很全。

### 4.3 用户追问（原文）

> 写一个详细的md文档

### 4.4 产出（助手原文）

文档已生成：

**`C:\Users\PaleYonder\Desktop\STM32F407_FreeRTOS_LVGL项目详解.md`**

共 18 个章节，约 600 行，内容包括：

| 章节 | 关键内容 |
| --- | --- |
| 1–4 | 项目定位、快速信息卡、完整目录树、技术栈版本（FreeRTOS V11.3.0 / LVGL 8.2.0 / StdPeriph / MDK 5.43） |
| 5–7 | 三层架构、启动流程（`main → APP_Init → 5 任务 → 调度器`）、5 个任务的优先级/栈/周期、互斥锁与信号量 |
| 8 | LVGL 配置、240×320 界面控件位置表、事件绑定、中文点阵字库 |
| 9 | 31 条 GPIO 引脚表、ADC/DMA/SPI/TIM/EXTI 资源分配（与 `配置使用情况.xlsx` 交叉核对） |
| 10 | 每个外设的驱动实现细节：LCD+DMA 刷屏、FT6336 软 I2C、SHT3x 公式、光照 DMA 循环、土壤 30 次滤波、WiFi JSON/命令字节协议、GPS NMEA 解析 |
| 11–12 | 数据流图、息屏/低功耗“连招” |
| 13–14 | docs 手册与三个 Excel 的内容、Keil 配置、编译结果（0 错误，Flash ≈341 KB / RAM ≈93 KB） |
| 15 | 代码审查发现：注释过期（V9.0.0 版权头、75KB 堆注释、光照 ADC2 笔误）、未使用头文件、LCD 按键电平三方不一致、光照/土壤未标定等 |
| 16–18 | 打开/编译/烧录步骤、二次开发指南（加传感器、加任务、改 UI、换 WiFi、上低功耗）、全局变量/中断优先级/任务优先级附录 |

有两处我在文档里特意标成了“需要实物确认”的观察，而不是结论：LCD 按键的高/低电平判断与配置不一致，以及土壤百分比可能是“干燥度”而非“湿度”。这两点建议你上板实测一下再决定是否改代码。

> 注：该文档现位于项目目录内 `FreeRTOS &LVGL_project 升级V11.3.0\STM32F407_FreeRTOS_LVGL项目详解.md`，12-15 已随 DHT11 改造同步更新。

---

## 五、会话三：DHT11 改造方案评估（2026-12-14 晚）

### 5.1 用户提问（原文）

> "C:\Users\PaleYonder\Desktop\FreeRTOS &LVGL_project 升级V11.3.0"这个项目中如果我要把温湿度传感器改成DHT11的型号需要改哪些

### 5.2 助手回答（原文）

看完工程了。现有温湿度是 **SHT3x（硬件 I2C1，PB6/PB7 + DMA1_Stream5 + 二值信号量）**，DHT11 是**单总线、微秒级时序、最高 1 Hz**，两者差异很大。需要动的地方如下。

## 一、要改的文件总览

| 层 | 文件 | 改什么 |
| --- | --- | --- |
| 驱动层 | `bsp/BSP_sht3x/BSP_sht3x.c` | 删掉 SHT3x 那一段（第 9~202 行），换成 DHT11；**光照传感器部分（205~300 行）原样保留** |
| 驱动层 | `bsp/BSP_sht3x/BSP_sht3x.h` | 改函数声明 |
| 微秒延时 | `bsp/BSP_delay/bsp_delay.c/.h` | 头文件补 `TIM6_Delay_Init()` 声明；**该 .c 目前根本没加进工程**，必须加 |
| 应用接口 | `APP/APP_sht3x.h` | 类型/结构体改名（也可不改，见下） |
| 初始化 | `APP/APP.c:18` | `SHT3X_Struct.Init()` → `DHT11_Struct.Init()` |
| 包含 | `APP/APP.h:27-28` | 头文件名跟着改 |
| 任务 | `APP/freertos_app.c:104-155` | 改成 1 秒读一次、DHT 失败时其它传感器照常刷新 |
| 工程 | `project/MDK(V5)/Project.uvprojx` | 添加 `bsp_delay.c`（和新的 DHT11 .c）；修正包含路径 |
| 工程 | `.eide/eide.yml`（若用 EIDE） | 同上，并修正 `bsp/SYS_Delay` 这个不存在的路径 |
| 文档 | `配置使用情况.xlsx`、`STM32F407_FreeRTOS_LVGL项目详解.md` | GPIO/I2C/DMA 表里删掉 SHT3x，改成 DHT11 |

**不用改的**：LVGL 界面（`screen_label_temp/humi`）、`g_env_temp/g_env_humi`、WiFi 上报的 JSON 格式（`{"Temp":..,"Humi":..}`）、UI 的格式化逻辑——DHT11 整度输出，`%d.%d` 会显示成 `25.0 C`，能直接用。

---

## 二、驱动层：DHT11 参考实现

改 `BSP_sht3x.c` 的 `[1]` 段（保留 `[2]` 光照 ADC 段不动）。核心骨架：

```c
#include "BSP_dht11.h"      /* 或沿用 BSP_sht3x.h */
#include "bsp_delay.h"
#include "FreeRTOS.h"
#include "task.h"

#define DHT11_PORT   GPIOE          /* 选一个空闲脚，见第五节 */
#define DHT11_PIN    GPIO_Pin_0
#define DHT11_CLK    RCC_AHB1Periph_GPIOE

static void DHT11_PinOut(void){ GPIO_InitTypeDef g;
    g.GPIO_Pin=DHT11_PIN; g.GPIO_Mode=GPIO_Mode_OUT;
    g.GPIO_OType=GPIO_OType_OD;          /* 开漏：写0拉低，写1靠上拉释放 */
    g.GPIO_PuPd=GPIO_PuPd_UP; g.GPIO_Speed=GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT,&g); }

static void DHT11_PinIn(void){ GPIO_InitTypeDef g;
    g.GPIO_Pin=DHT11_PIN; g.GPIO_Mode=GPIO_Mode_IN;
    g.GPIO_PuPd=GPIO_PuPd_UP; g.GPIO_Speed=GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT,&g); }

static uint8_t DHT11_WaitLevel(BitAction lv, uint16_t us){
    while(GPIO_ReadInputDataBit(DHT11_PORT,DHT11_PIN) != lv){
        if(us-- == 0) return 0;
        TIM6_Delay_us(1);
    }
    return 1;
}

void DHT11_Init(void){
    RCC_AHB1PeriphClockCmd(DHT11_CLK, ENABLE);
    TIM6_Delay_Init();                    /* 之前工程里没人调用它 */
    DHT11_PinOut();
    GPIO_SetBits(DHT11_PORT, DHT11_PIN);  /* 空闲高电平 */
}

uint8_t DHT11_GetTempHumi(float *temp, float *humi)
{
    uint8_t dat[5] = {0}, i, j;

    /* 起始：拉低 ≥18ms，这段时间让出 CPU */
    DHT11_PinOut();
    GPIO_ResetBits(DHT11_PORT, DHT11_PIN);
    vTaskDelay(pdMS_TO_TICKS(20));

    /* 释放总线 + 读 40bit，全程关中断保证时序（约 4~5ms） */
    taskENTER_CRITICAL();
    GPIO_SetBits(DHT11_PORT, DHT11_PIN);
    TIM6_Delay_us(30);
    DHT11_PinIn();

    if(!DHT11_WaitLevel(Bit_RESET,100)) goto fail;   /* 响应低 80us */
    if(!DHT11_WaitLevel(Bit_SET,  100)) goto fail;   /* 响应高 80us */
    if(!DHT11_WaitLevel(Bit_RESET,100)) goto fail;

    for(i=0;i<5;i++){
        for(j=0;j<8;j++){
            if(!DHT11_WaitLevel(Bit_SET,100)) goto fail;  /* 每位先低 50us */
            TIM6_Delay_us(40);                            /* 40us 后仍高 = 1 */
            dat[i] <<= 1;
            if(GPIO_ReadInputDataBit(DHT11_PORT,DHT11_PIN)) dat[i] |= 1;
            if(!DHT11_WaitLevel(Bit_RESET,100)) goto fail; /* 等本位高电平结束 */
        }
    }
    taskEXIT_CRITICAL();

    if((uint8_t)(dat[0]+dat[1]+dat[2]+dat[3]) != dat[4]) return 0; /* 校验 */

    *humi = dat[0] + dat[1]*0.1f;
    *temp = dat[2] + dat[3]*0.1f;
    return 1;
fail:
    taskEXIT_CRITICAL();
    return 0;
}

const DHT11_TypeDef DHT11_Struct = { .Init = DHT11_Init, .Data = DHT11_GetTempHumi };
```

同步删除：`xSht3xRxSemaphore`、`I2C1` 时钟/GPIO 初始化、`SHT3x_Write_Cmd`、`SHT3x_Read_Data_DMA_Start`、`DMA1_Stream5_IRQHandler`（这个中断函数原来就写在 `BSP_sht3x.c:155`，不删也不会报错，但属于死代码）。

---

## 三、应用层

1. **`APP/APP_sht3x.h`**：把 `SHT3X_TypeDef` 改成 `DHT11_TypeDef`、`SHT3X_Struct` 改成 `DHT11_Struct`。如果想零改动应用层，也可以继续沿用 `SHT3X_Struct` 这个名字——只是名字有误导。
2. **`APP/APP.c:18`**：`SHT3X_Struct.Init();` → `DHT11_Struct.Init();`
3. **`APP/freertos_app.c` 的 `vTaskSensor`**：这里必须改，因为原循环约 170ms 跑一圈，而 **DHT11 两次读取间隔必须 ≥1 秒**，否则会返回校验错误。改法：

```c
static TickType_t last_dht = 0;

static void vTaskSensor(void *pvParameters)
{
    float temp, humi; ...
    last_dht = xTaskGetTickCount();      /* 上电后先等 1 秒再读 */
    while(1)
    {
        light = LIGHT_Struct.GetRaw();
        soil  = SOIL_Struct.GetPercent();
        human = HumanIR_Struct.Get();

        if((xTaskGetTickCount() - last_dht) >= pdMS_TO_TICKS(1000)) {
            last_dht = xTaskGetTickCount();
            if(DHT11_Struct.Data(&temp, &humi) == 1) {
                g_env_temp = temp;
                g_env_humi = humi;
            }
        }

        /* 光照/土壤/人体每次都刷，温湿度用全局值格式化，读失败就沿用旧值 */
        g_env_light = light;
        g_env_soil  = soil;
        g_env_human = human;
        ... 后面的 snprintf / lv_label_set_text 逻辑不变 ...
    }
}
```

> 原代码把光照/土壤/人体/UI 刷新全都塞在 `if(SHT3X_Struct.Data(...) == 1)` 里面，DHT11 偶尔校验失败时会连带其它数据一起停更，所以顺手把这个结构拆开。

---

## 四、工程配置（容易漏）

- **`Project.uvprojx` 的 BSP 组**（第 420~473 行）加一条：
  ```xml
  <File><FileName>bsp_delay.c</FileName><FileType>1</FileType>
        <FilePath>..\..\bsp\BSP_delay\bsp_delay.c</FilePath></File>
  ```
  新的 DHT11 .c 也要加（如果换了文件夹名）。
- **包含路径**：工程里写的是 `..\..\bsp\SYS_Delay`，但实际目录叫 `BSP_delay`，不改的话 `#include "bsp_delay.h"` 找不到。
- `bsp_delay.h` 补上 `void TIM6_Delay_Init(void);`（现在只有 `TIM6_Delay_us` 声明）。
- 用 EIDE 的话同步改 `.eide/eide.yml`（`incList` 里的 `../../bsp/SYS_Delay` 和 BSP 文件列表）。
- `stm32f4xx_conf.h` 不用动，I2C 驱动留着不碍事。

---

## 五、硬件接线

DHT11 四脚：VDD、DATA、NC、GND。

- VDD 接 3.3V（5V 也行），GND 共地；
- **DATA 必须接 4.7k~10k 上拉到 VDD**（带模块板的通常自带，裸传感器一定要加，STM32 内部弱上拉不够）；
- 数据脚建议用空闲 IO：**PE0** 最顺手（PA~PE 里 PA1~PA4、PA6~PA8、PB0/PB2~PB4/PB9、PC2~PC11、PD0~PD9、PE0/PE15 都空着）。也可以直接用原来 SHT3x 腾出来的 **PB6**，但板子上如果焊着 SHT3x 要注意那两颗上拉电阻的影响。

---

## 六、参数差异与坑

| 项 | SHT3x | DHT11 |
| --- | --- | --- |
| 接口 | I2C1 + DMA + 信号量 | 单总线 GPIO + 微秒延时 |
| 分辨率 | 0.01 ℃ / 0.01 %RH | 1 ℃ / 1 %RH（小数位基本恒为 0） |
| 精度 | ±0.3 ℃ / ±2 %RH | ±2 ℃ / ±5 %RH |
| 量程 | -40~125 ℃ / 0~100 %RH | 0~50 ℃ / 20~90 %RH |
| 采样率 | 很快 | **最快 1 Hz，上电后要等 1 s** |

几个必须注意的点：

1. **时序不能被打断**：40 bit 读取约 4~5 ms，必须包在 `taskENTER_CRITICAL()` 里。本工程所有中断优先级都是 5/6，`configMAX_SYSCALL_INTERRUPT_PRIORITY = 5`，临界区能把它们全屏蔽掉，够用。以后若加优先级 <5 的中断，会干扰 DHT11。
2. **18 ms 起始低电平不要放临界区**，用 `vTaskDelay` 让出 CPU，否则会白占 18 ms 且丢 tick。
3. **1 秒节流**：不做的话 DHT11 会大量返回 0（读失败）。
4. **任务栈**：`vTaskSensor` 现有 512 word（2 KB），加 DHT11 足够。
5. `taskENTER_CRITICAL` 只能在任务里用，别在中断里调。
6. 原 SHT3x 的 DMA1_Stream5、I2C1 资源释放后，`配置使用情况.xlsx` 里的 GPIO（PB6/PB7）、I2C、DMA 三张表要同步删行，否则文档和代码对不上。

需要我直接按上面这套把工程改好吗？可以保留 `BSP_sht3x` 目录名（改动最小），也可以新建 `BSP_dht11` 目录（命名更干净，但要动 Keil 工程文件）。

### 5.3 用户追问一（原文）

> （新建 BSP_dht11 目录（命名更干净，但要动 Keil 工程文件））按这个改的话需要多长时间

### 5.4 助手回答（原文）

Keil 装在 `D:\Keil_v5`，我可以用 `UV4.exe -b` 命令行编译验证，所以改完不用你来回试错。

**按“新建 BSP_dht11 目录”这一套，总耗时大约 30~45 分钟：**

| 步骤 | 耗时 | 谁做 |
| --- | --- | --- |
| 新建 `bsp/BSP_dht11/BSP_dht11.c/.h`（含单总线时序、临界区、校验） | 10 分钟 | 我 |
| 改应用层：`APP_dht11.h`、`APP.h`、`APP.c` 初始化、`vTaskSensor` 1 Hz 节流 | 8 分钟 | 我 |
| 补 `bsp_delay.h` 的 `TIM6_Delay_Init` 声明 | 1 分钟 | 我 |
| 改 `Project.uvprojx`：BSP 组加两个文件、包含路径 `SYS_Delay`→`BSP_delay`+`BSP_dht11`；顺手同步 `.eide/eide.yml` | 6 分钟 | 我 |
| 命令行编译 + 修编译错误/警告（增量编译约 1~3 分钟一趟，预计 1~2 趟） | 5~10 分钟 | 我 |
| 同步 `配置使用情况.xlsx`、项目详解 md 的资源表 | 3~5 分钟 | 我 |
| 硬件接线（VDD/GND/DATA+4.7k 上拉，选 PE0）、烧录、实测读数 | 10~15 分钟 | 你 |

**两个会影响时间的点，先确认一下：**

1. `BSP_sht3x.c` 里其实还塞着**光照传感器**驱动。新建 BSP_dht11 后有两种处理：
   - **保留原文件只删温湿度部分**（推荐，省 10 分钟）——文件名叫 sht3x 但只剩光照，略别扭；
   - **把光照拆成 `BSP_light.c` 一起改名**（更干净，多约 10 分钟，还多动一次工程文件）。

2. DHT11 的数据脚我默认用 **PE0**（空闲、和现有资源表无冲突）。如果你板子上已经焊死某个脚，告诉我，改个宏就行。

确认这两点后我就可以开工，改完把编译结果和需要你接的线一并给你。

### 5.5 用户追问二（原文）

> 你可以知道是什么型号的光照传感器吗？

### 5.6 助手回答（原文）

看代码和文档判断不了具体型号——工程里从头到尾只把它当作“一路模拟电压”来用：

- `BSP_sht3x.c:212` 的 `LightSensor_ADC_DMA_Init()` 只做 PC0 / ADC1_IN10 的配置，没有任何器件地址、型号或换算公式；
- `LightSensor_GetRawADC()` 直接返回 0~4095 的 12 位原始值，连标定都没有；
- UI 上写的单位 `lx` 是硬凑的，文档里也明确标注“并非真实勒克斯，未做 lux 标定”；
- `配置使用情况.xlsx`、`ADC_Resource_Table.xlsx`、项目详解 md 里都只写“光照传感器”，没写型号；
- 工程里唯一的数字光感线索是遗留未编译的 `APP_ap3216c.h`（AP3216C，I2C 数字环境光+接近传感器），但**没有对应的 BSP 实现，也没有参与编译**，所以现在用的不是它。

**能推断出的结论**：它是一个 **3 线（VCC/GND/AO）模拟输出的光敏模块**，接在 PC0 上。按这个接法和用法，最可能是**光敏电阻（LDR）模块**，常见型号是 GL5516 / GL5528 / GL5537 / GL5549 这一系列（模块板上一般还带一个 LM393 只做数字 DO 输出，AO 直接分压出来）。但具体是哪一颗，源代码里没有信息，不能凭代码确定。

想确认型号，看三个地方最快：

1. **模块板上的丝印**：光敏电阻本体上一般印着 `GL5528`、`5516` 之类的字，或者模块背面 PCB 丝印有型号；
2. **元件外观**：光敏电阻是带蛇形纹路的小圆片（约 5mm），TEMT6000 之类是黑色小方块贴片；
3. **电路**：只有电阻+光敏电阻分压 → 光敏电阻模块；带运放/比较器芯片（LM393）也是光敏电阻模块；若是 4 线 I2C（VCC/GND/SDA/SCL）则是 BH1750 之类的数字光感，和现在的驱动不兼容。

如果你拍一张模块正反面照片，或者告诉我丝印上的字，我可以直接确认型号，并顺带把 ADC 原始值换算成近似 lux 的标定公式写进驱动（现在 UI 上那个 `lx` 其实是不准的）。

---

## 六、会话四：DHT11 改造实施（2026-12-15 下午）

### 6.1 用户提问（原文）

> 我现在需要你在C:\Users\PaleYonder\Desktop\FreeRTOS &LVGL_project 升级V11.3.0这个目录下干活

> 昨天的你还记得吗我需要改成DHT11的型号C:\Users\PaleYonder\Desktop\DHT11数据手册.pdf

### 6.2 完成情况（助手原文）

昨天的对话我这边没有留存记录（记忆目录是空的），不过我看过当前工程状态，已经按你的要求把温湿度传感器从 **SHT3x 改成了 DHT11**，并重新编译通过。

## 已完成

**新增 DHT11 驱动**：`bsp/BSP_dht11/BSP_dht11.c/.h`
- 单总线 DATA 接在 **PB6**（原 SHT3x 的 SCL 引脚）；PB7 已释放为空闲
- 按你给的《DHT11 数据手册》（2022-12）时序实现：起始低电平 20 ms → 应答 83 µs 低 / 87 µs 高 → 40 bit 数据（高电平 >45 µs 判 1）→ 校验和
- 用 DWT 周期计数器做微秒计时；位读取阶段用 `taskENTER_CRITICAL()` 保护（约 4 ms）
- 遵守手册要求：上电后等 2 s 再首次通信，之后每 2 s 读一次；期间返回缓存值，所以 `vTaskSensor` 的 20 ms 轮询结构不用改
- 温度低字节 bit7 按手册作为负温度符号位处理

**拆分原 `BSP_sht3x` 里的光照驱动**：`bsp/BSP_light/BSP_light.c/.h`
- `APP_sht3x.h` 拆成 `APP/APP_dht11.h`、`APP/APP_light.h`
- 删除了旧的 `bsp/BSP_sht3x/` 和 `APP/APP_sht3x.h`

**修改的调用点**
- `APP/APP.h`：include 换成 `bsp_dht11.h`、`APP_dht11.h`、`BSP_light.h`、`APP_light.h`
- `APP/APP.c`：`DHT11_Struct.Init()`
- `APP/freertos_app.c`：`DHT11_Struct.Data(&temp, &humi)`
- `project/MDK(V5)/Project.uvprojx` 和 `.eide/eide.yml`：源文件与头文件路径同步替换
- 顺手更新了 `STM32F407_FreeRTOS_LVGL项目详解.md` 和 `配置使用情况.xlsx`（新增“单总线使用情况”表）

**编译验证**（Keil `UV4 -b`）：`0 Error(s), 0 Warning(s)`，`Code=174392 RO=166044 RW=772 ZI=92340`，新的 `Project.hex/.axf` 已生成。

## 接线确认

假设 DHT11 的 DATA 接在 **PB6**：VCC 接 3.3~5.5 V，GND 接地，DATA 经 4.7 kΩ 上拉到 VCC（模块一般自带上拉）。如果你实际接的是别的引脚，改 `bsp/BSP_dht11/BSP_dht11.h` 里的 `DHT11_GPIO_PORT/PIN/CLK` 宏即可。

另外注意：DHT11 最小采样间隔是 2 s，所以界面上温度和湿度大约每 2 秒刷新一次，开机后约 2 秒才会出现第一组数据，这是手册要求，不是卡死。

### 6.3 本次实际动过的文件

| 操作 | 路径 | 说明 |
| --- | --- | --- |
| 新增 | `bsp/BSP_dht11/BSP_dht11.h` / `BSP_dht11.c` | 单总线 DHT11 驱动；宏 `DHT11_GPIO_PORT=GPIOB`、`DHT11_GPIO_PIN=GPIO_Pin_6`、`DHT11_GPIO_CLK=RCC_AHB1Periph_GPIOB`；接口 `DHT11_Init()`、`DHT11_GetTempHumi(float*,float*)` |
| 新增 | `bsp/BSP_light/BSP_light.h` / `BSP_light.c` | 从原 `BSP_sht3x` 拆出的光照（PC0 / ADC1_IN10 + DMA）驱动 |
| 新增 | `APP/APP_dht11.h`、`APP/APP_light.h` | 对应应用层接口/结构体（`DHT11_Struct`、`LIGHT_Struct`） |
| 删除 | `bsp/BSP_sht3x/`、`APP/APP_sht3x.h` | 旧的 SHT3x 驱动与接口 |
| 修改 | `APP/APP.h` | include 换成 `bsp_dht11.h`、`APP_dht11.h`、`BSP_light.h`、`APP_light.h` |
| 修改 | `APP/APP.c` | `SHT3X_Struct.Init()` → `DHT11_Struct.Init()` |
| 修改 | `APP/freertos_app.c` | `if(SHT3X_Struct.Data(&temp, &humi) == 1)` → `if(DHT11_Struct.Data(&temp, &humi) == 1)` |
| 修改（注释） | `APP/APP_HumanIR.h` | 文件头注释“SHT3x 温湿度传感器接口定义”→“人体红外传感器接口定义” |
| 修改 | `project/MDK(V5)/Project.uvprojx` | BSP 组去掉 `BSP_sht3x.c`、加入 `BSP_dht11`/`BSP_light` 的源文件；包含路径 `BSP_sht3x` → `BSP_dht11` + `BSP_light` |
| 修改 | `project/MDK(V5)/.eide/eide.yml` | 源文件列表与 include 列表同步替换 |
| 修改 | `STM32F407_FreeRTOS_LVGL项目详解.md` | 全文由 SHT3x 改为 DHT11；同步引脚、DMA、I2C、任务、信号量、编译尺寸、更新日期等条目 |
| 修改 | `配置使用情况.xlsx` | 更新 GPIO/I2C/DMA 等表；新增“单总线使用情况”表 |

---

## 七、项目文件与改动清单

### 7.1 现在的关键文件

| 路径 | 说明 |
| --- | --- |
| `STM32F407_FreeRTOS_LVGL项目详解.md` | 项目详解文档（18 章，约 43 KB，2026-12-15 更新） |
| `STM32F407_ProjectTemplate/配置使用情况.xlsx` | GPIO / ADC / SPI / USART / I2C / DMA / TIM / EXTI / 单总线 资源总表 |
| `STM32F407_ProjectTemplate/ADC_Resource_Table.xlsx` | STM32F4 引脚↔ADC 通道、DMA 映射表 |
| `STM32F407_ProjectTemplate/docs/STM32_ADC_DMA_AI对话公式手册.md`（+ xlsx） | ADC+DMA 配置手册 |
| `STM32F407_ProjectTemplate/APP/APP.c`、`freertos_app.c` | 初始化与 5 个 FreeRTOS 任务 |
| `STM32F407_ProjectTemplate/bsp/BSP_dht11/` | DHT11 单总线驱动（新增） |
| `STM32F407_ProjectTemplate/bsp/BSP_light/` | 光照驱动（从 BSP_sht3x 拆出，新增） |
| `STM32F407_ProjectTemplate/bsp/BSP_delay/` | 微秒延时（`bsp_delay.c` 已加入工程） |
| `STM32F407_ProjectTemplate/project/MDK(V5)/Project.uvprojx` | Keil 工程 |
| `STM32F407_ProjectTemplate/project/MDK(V5)/Objects/Project.axf` / `.hex` | 编译产物 |
| 桌面 `DHT11数据手册.pdf` | 用户提供的 DHT11 手册（2022-12） |
| 桌面 `FreeRTOS &LVGL_project 升级V11.3.0.rar` | 12-12 的原始备份压缩包（335.8 MB） |

### 7.2 时间线上的所有改动

**12-13（Keil 环境，全部是 Keil 自身配置，与工程源码无关）**

| # | 改动 | 说明 |
| --- | --- | --- |
| 1 | 卸载 `AnalogDevices.ADSP-SC83x_FreeRTOS-OSAL 1.0.0` | 缺依赖导致 `Error loading software packs` |
| 2 | 安装 AC5 u7 到 `D:\Keil_v5\ARM\ARMCC` | 5.06 update 7 (build 960)，写入 TOOLS.INI |
| 3 | `D:\TOOLS.INI` `TOOL_VARIANT` `mdk_lite` → `mdk_std` | 备份 `D:\TOOLS.INI.bak-20261213` |
| 4 | 删除旧空 pack 仓库 `D:\Keil_v5\ARM\PACK` | 135 MB |
| 5 | `Project.uvprojx` 的 `pArmCC` / `pCCUsed` 改为 `V5.06 update 7 (build 960)` | 只改编译器字段 |

**12-13（产出）**：`STM32F407_FreeRTOS_LVGL项目详解.md` 首次生成。

**12-15（DHT11 改造，工程源码）**

| # | 改动 |
| --- | --- |
| 1 | 新增 `bsp/BSP_dht11/`（`BSP_dht11.c/.h`） |
| 2 | 新增 `bsp/BSP_light/`（`BSP_light.c/.h`） |
| 3 | 新增 `APP/APP_dht11.h`、`APP/APP_light.h` |
| 4 | 删除 `bsp/BSP_sht3x/`、`APP/APP_sht3x.h` |
| 5 | 修改 `APP/APP.h`、`APP/APP.c`、`APP/freertos_app.c`、`APP/APP_HumanIR.h` |
| 6 | 修改 `Project.uvprojx`、`.eide/eide.yml` |
| 7 | 同步 `STM32F407_FreeRTOS_LVGL项目详解.md`、`配置使用情况.xlsx` |

---

## 八、关键结论与待确认事项

### 8.1 已确认的事实

- 文件夹名里的“V11.3.0” = **FreeRTOS 内核版本 V11.3.0**；LVGL 实际是 **8.2.0**。
- 项目是 STM32F407VET6 + StdPeriph + FreeRTOS 5 任务 + LVGL 8.2 触摸 GUI 的综合模板，外设包含环境监测（DHT11 温湿度、光照、土壤湿度、人体红外）、GPS、WiFi 上报、触摸屏与背光控制。
- FreeRTOS 5 任务：`vTaskUI`(3)、`vTaskKey`(4)、`vTaskSensor`(4)、`vTaskGPS`(4)、`vTaskWifi`(4)；LVGL 由 `xGuiMutex` 保护，息屏时 UI 任务“断流”。
- 编译工具链为 Keil MDK 5.43 + ARMCC V5.06 update 7 (build 960)；工程使用 STM32F4xx 标准外设库。

### 8.2 改造后的 DHT11 关键信息

- 数据脚：**PB6**（原 SHT3x 的 SCL 脚）；PB7 释放为空闲；DATA 需 4.7 kΩ 上拉到 VCC。
- 电源 3.3~5.5 V，GND 共地。
- 上电后等 2 s 首次通信，之后每 2 s 读一次（缓存值，期间 `vTaskSensor` 20 ms 轮询不变）；温度低字节 bit7 为负温度符号位。
- 微秒计时用 DWT 周期计数器；位读取阶段 `taskENTER_CRITICAL()` 保护约 4 ms。
- 按手册时序：起始低电平 20 ms → 应答 83 µs 低 / 87 µs 高 → 40 bit（高电平 >45 µs 判 1）→ 校验和。

### 8.3 待确认 / 遗留问题

1. **芯片型号不一致**：`Project.uvprojx` 为 STM32F407VETx（512K），`.eide/eide.yml` 为 STM32F407VGTx（1M）——需看芯片丝印确认。
2. **DHT11 实际接线引脚**：目前代码按 PB6；若实际接别的脚，改 `BSP_dht11.h` 里的 `DHT11_GPIO_PORT/PIN/CLK` 宏。
3. **光照传感器型号未知**：代码只当模拟电压（PC0 / ADC1_IN10），无标定；UI 上的 `lx` 单位不准。推断是光敏电阻（LDR）模块（GL5516/GL5528 一类），需看模块丝印/照片确认。
4. **需要实物确认的代码观察**（来自 12-13 详解文档）：LCD 按键高/低电平判断与配置不一致；土壤百分比可能是“干燥度”而非“湿度”。
5. **文档注释残留**：`FreeRTOSConfig.h` 顶部仍是 V9.0.0 版权头、注释“总大小 75KB”与实际 20 KB 不符；`BSP_sht3x.h` 中光照 ADC2 笔误等（12-15 改造后 `BSP_sht3x` 已删除，相关表述已同步到新文档）。
6. **遗留/未编译代码**：`APP_oled.h`、`APP_ap3216c.h`、`APP_exti_key.h` 仅有声明未实现；`libraries/src/main.c` 是 GUI Guider 模拟器入口；LVGL 的 benchmark/music demo 未编入。

### 8.4 编译记录一览

| 日期 | 编译器 | 结果 | 尺寸 |
| --- | --- | --- | --- |
| 12-13 修好 AC5 后 | V5.06 update 7 (build 960) | 0 Error(s), 0 Warning(s)，耗时 15 s | Code=174984 RO=166044 RW=768 ZI=92336；axf 5.2 MB，hex 937 KB |
| 12-15 DHT11 改造后 | V5.06 update 7 (build 960) | 0 Error(s), 0 Warning(s) | Code=174392 RO=166044 RW=772 ZI=92340 |
| 12-17 按《配置使用情况23.xlsx》重构引脚后 | V5.06 update 7 (build 960) | 0 Error(s), 0 Warning(s) | Code=174200 RO=166128 RW=760 ZI=92344 |

---

## 十、会话五：按《配置使用情况23.xlsx》重构引脚（2026-12-17）

> 输入：用户桌面 `配置使用情况23.xlsx`（Sheet1 端口分配总表 + Sheet2 ADC 使用情况）。
> 动手前已备份两份完整工程：`STM32F407_ProjectTemplate_备份1_20261217`、`STM32F407_ProjectTemplate_备份2_20261217`（与源目录同文件数 4273、同总字节 900,368,033）。

### 10.1 新引脚方案（表格原文要点）

| 外设 | 引脚 | 说明 |
| --- | --- | --- |
| 人体红外1（SR501） | PC1 | 输入模式，下拉，检测到人输出高电平 |
| 人体红外2（SR501） | PC2 | 输入模式，下拉 |
| 土壤湿度1 | PA1 | ADC1_IN1 |
| 土壤湿度2 | PC0 | ADC1_IN10 |
| 土壤湿度3 | PC3 | ADC1_IN13（三路共用 ADC1 依次扫描，建议 DMA） |
| 继电器1~5 | PD0 / PD1 / PD3 / PD4 / PD5 | 推挽输出，低电平触发，上电默认输出高（不吸合）；PD2 被 UART5_RX 占用 |
| DHT11 | PB12 | 单总线，开漏输出/读时切输入 |
| WIFI（UART5） | PC12 / PD2 | 保留，AF8 |
| GPS（USART3） | PB10 / PB11 | 保留，AF7 |
| LCD（SPI1） | PA5(SCK) / PB5(MOSI) / PE14(CS) / PD14(DC) / PE1(RST) | 保留（表中 SCK 行端口列写成 GPIOA、引脚写成 PB5 属笔误，关键确认点写的是 PA5+PB5） |
| LED 按键 | PA0 / PE8 / PC13 | 保留，上拉输入 |
| 串口调试（USART1） | PA9 / PA10 | 保留，AF7 |

### 10.2 与旧代码的差异与处置

- **光照传感器**：表格未列入，且原 PC0/ADC1_IN10 已分给土壤湿度2 → 用户确认不再使用光照：去掉 `LIGHT_Struct.Init()` 和 `vTaskSensor` 里对光照的读取/刷屏；`BSP_light` 文件保留但不再初始化。
- **土壤湿度**：旧为 PB1/ADC2_IN9 单通道 + EOC 中断 + 信号量；新为 3 通道 ADC1 扫描 + 连续转换 + DMA2_Stream0 循环搬运（DMA 缓冲区 `Soil_ADC_Value[3]`），`GetPercent(channel)` 增加通道号参数（0/1/2）。
- **人体红外**：旧为单路 PC1 且 `NOPULL`、读回还做了反相；新为 PC1 + PC2 两路，输入下拉，检测到高电平返回 1；`Get(index)` 增加通道号参数。
- **DHT11**：DATA 引脚 PB6 → PB12（`BSP_dht11.h` 宏改 `GPIO_Pin_12`，注释同步）。
- **继电器**：代码原先没有 → 新增驱动（用户确认）。
- 其余 WIFI/GPS/LCD/LED 按键/UART1 与旧代码一致，未改动。

### 10.3 本次实际改动的文件

| 文件 | 改动 |
| --- | --- |
| `bsp/BSP_dht11/BSP_dht11.h` | `DHT11_GPIO_PIN` 改 `GPIO_Pin_12`，注释 PB6→PB12 |
| `bsp/BSP_HumanIR/BSP_HumanIR.h` / `.c` | 双路 `GPIO_HUMANIR1/2`（PC1/PC2）；`GPIO_PuPd_DOWN`；`Get_HumanIR(uint8_t index)` 高电平为 1 |
| `APP/APP_HumanIR.h` | `Get` 函数指针加 `uint8_t index` 参数 |
| `bsp/BSP_SoilHumidity/BSP_SoilHumidity.h` / `.c` | 重写为 3 通道 ADC1（IN1/IN10/IN13）扫描 + DMA2_Stream0；`GetPercent(uint8_t channel)` |
| `APP/APP_SoilHumidity.h` | `GetPercent` 函数指针加 `uint8_t channel` 参数 |
| `bsp/BSP_relay/BSP_relay.h` / `.c` | 新增：5 路继电器 PD0/PD1/PD3/PD4/PD5，推挽输出、低电平触发、初始化先置高再切输出 |
| `APP/APP_relay.h` | 新增：继电器对象接口 `RELAY_Struct`（Init/On/Off/Toggle/Get） |
| `APP/APP.h` / `APP.c` | 引入继电器头文件；去掉 `LIGHT_Struct.Init()`；加 `RELAY_Struct.Init()` |
| `APP/freertos_app.c` | `g_env_light` 删除；`g_env_soil[3]`、`g_env_human` 改为 bit0=SR501-1 bit1=SR501-2；vTaskSensor 读三路土壤/两路人体；WiFi JSON 改为 `{"Temp":..,"Humi":..,"Soil1":..,"Soil2":..,"Soil3":..,"Human":..}` |
| `project/MDK(V5)/Project.uvprojx` | BSP 组新增 `BSP_relay.c`；IncludePath 新增 `..\..\bsp\BSP_relay` |
| `project/MDK(V5)/.eide/eide.yml` | BSP 文件列表和 incList 新增 `BSP_relay`（含此前补的 SoilHumidity / HumanIR 路径） |

### 10.4 编译与遗留说明

- Keil 命令行（UV4 -b）编译：**0 Error(s), 0 Warning(s)**，耗时 16 s；Code=174200 RO-data=166128 RW-data=760 ZI-data=92344。
- EIDE 构建目录 `build/LVGL/.lock` 残留曾导致 VSCode 里 EIDE 一直提示 “Busy ! Please wait.”，已删锁并补上 `BSP_SoilHumidity`/`BSP_HumanIR` 的 include 与源文件；后新增的 `BSP_relay` 配置曾被 VSCode 中打开的 EIDE 插件回写覆盖，已重新写入。
- 遗留：土壤湿度百分比仍是 `raw/4095*100` 未标定（与旧代码一致）；`BSP_light` 驱动文件保留在工程里但不再初始化（`screen_label_light` 已改为显示土壤湿度1，见 10.5）。

### 10.5 界面文本改造（12-17 下午，含一次纠正）

- 界面「光照」→「土壤1」：`screen_label_7` 文本 `光照:`→`土壤1:`，`screen_label_light` 显示土壤湿度1 的数值（0~100）。
- **第一次改错了对象**：把「4 个 Text」当成了底部 Led1~4 标签（`screen_label_1/2/3/4`）。实机照片显示屏上真正显示 “Text” 的是 4 个 GPS 占位标签 `screen_label_lat/lon/speed/date`（它们原本的 `lv_label_set_text` 被注释掉，LVGL 默认显示 “Text”）。已纠正：
  - 底部 `screen_label_1/2/3/4` 恢复原样（Led1~Led4、y=283、48×17、`lv_font_montserrat_16`）。
  - `screen_label_lat` → `土壤2: n`，`screen_label_lon` → `土壤3: n`，`screen_label_speed` → `人体1: n`，`screen_label_date` → `人体2: n`（y=58/76/94/112，字体 `my_chinese_font` 原本就是）。
  - `vTaskGPS` 不再写 lat/lon/speed/date 四个标签（`screen_label_time` 与卫星颗数标签保留）。
- 字库：原 `my_chinese_font` 缺 `土/壤/体` 三个字形，用 `lv_font_conv 1.5.3` + `C:\Windows\Fonts\simhei.ttf` 按原 Opts 参数（16px、bpp8、no-compress）重新生成 `User/my_chinese_font.c`，符号表=原表+`土壤体`（少掉原本就未用到的 ▶◀✓ 三字形）；文件由 795,154 → 724,978 字节。
- **土壤值显示 0 的原因与修复**：`vTaskSensor` 原来把土壤/人体/UI 刷新全部放在 `if(DHT11_Struct.Data(&temp, &humi) == 1)` 内；实机照片里 DHT11 返回失败（温度 00.0 / 湿度 000），所以 `screen_label_light` 等一直停在初始 0。已重构 `vTaskSensor`：土壤3路与人体2路每 20 ms 更新并刷 `screen_label_light`、`screen_label_lat/lon/speed/date`，不再依赖 DHT11；DHT11 成功才更新 `screen_label_temp/humi`。
- 编译：0 Error(s), 0 Warning(s)；Code=174452 RO-data=155004 RW-data=760 ZI-data=92344；`Project.hex` 约 906 KB。

---

## 十一、会话六：土壤标定 + DHT11 诊断 + 继电器 WiFi 控制（2026-12-17 晚）

> 承接 10.4 遗留：土壤百分比 `raw/4095*100` 未标定；板上 DHT11 读不到（屏幕温度 00.0 / 湿度 000）；继电器只做了 Init。用户选择本次做：土壤两点标定、DHT11 排查、继电器接 WiFi 字节命令（屏幕/按键不动）。

### 11.1 土壤湿度两点标定

| 文件 | 改动 |
| --- | --- |
| `bsp/BSP_SoilHumidity/BSP_SoilHumidity.h` | 新增标定宏 `SOIL_CAL_DRY_1/2/3`、`SOIL_CAL_WET_1/2/3`（干点 = 0%、湿点 = 100% 的 ADC 原始值，默认 4095 / 1500 为占位）；注释写明标定方法 |
| `bsp/BSP_SoilHumidity/BSP_SoilHumidity.c` | `GetPercent()` 由 `raw/4095*100` 改为两点线性：`percent = (raw - dry) * 100 / (wet - dry)`，截断 0~100；新增 `GetRaw(channel)` 返回 ADC 原始值（0~4095） |
| `APP/APP_SoilHumidity.h` | `SOIL_TypeDef` 增加 `GetRaw` 函数指针 |
| `APP/freertos_app.c` | `vTaskWifi` 每秒的 UART1 调试输出由 `Human:%d` 改为 `Human:%d SoilRaw:a,b,c\r\n`（标定看原始值） |

- 常见电阻式/电容式探头越湿 ADC 越小（干点 4095 > 湿点 1500）；若方向相反把该通道 dry/wet 对调，公式自动反向（分母带符号）。
- 标定方法：看 UART1(115200) 每秒打印的 `SoilRaw:a,b,c`——探头放空气中记下该通道数 → 填 `SOIL_CAL_DRY_x`；浸水记下 → 填 `SOIL_CAL_WET_x`；重新编译。

### 11.2 DHT11 读不到：驱动加固 + 诊断

驱动时序本身与 DHT11 手册一致（20 ms 起始低 → 应答低/高 80 µs → 40 bit），本次做加固与定位：

| 文件 | 改动 |
| --- | --- |
| `bsp/BSP_dht11/BSP_dht11.c` | ① `taskENTER_CRITICAL()` 提前到 `DHT11_Pin_Input()`（释放总线）之前，避免释放后被 SysTick/任务调度打断；② 起始前先切输入上拉查空闲电平；③ 新增诊断 `g_dht11_err`（原因码 0~6）与 `g_dht11_raw[5]`（原始字节）；④ 读成功时清掉空闲低电平提示 |
| `bsp/BSP_dht11/BSP_dht11.h` | 新增 `DHT11_DEBUG` 开关（默认 1）、`g_dht11_err` / `g_dht11_raw` 声明与原因码说明 |
| `APP/freertos_app.c` | `vTaskSensor`：DHT11 失败时约每 2 s 经 UART1 打一行 `[DHT11] err=N raw=xx xx xx xx xx`（`DHT11_DEBUG=0` 可关） |

原因码：

| 码 | 含义 | 排查方向 |
| --- | --- | --- |
| 1 | 起始前总线空闲为低 | 上拉/接线/模块供电 |
| 2 | 等应答低电平超时 | 传感器无响应：DATA 是否真接 PB12、VCC/GND、模块上拉 |
| 3/4 | 应答高/低结束超时 | 应答波形异常，多为接触不良或干扰 |
| 5 | 数据位等待超时 | 时序被干扰 |
| 6 | 校验失败 | 应答正常但数据错（看 raw 字节） |

- 用户确认板上是 3 脚 DHT11 模块（带板载上拉）。
- 调试方法：USB-TTL 接 PA9(TX)/GND，115200 8N1，上电看 `[DHT11] err=...`。

### 11.3 继电器接入 WiFi 控制

`vTaskWifi` 下行单字节命令扩充（沿用 LED 的「n=亮 / nn=灭」规则）：

| 字节 | 动作 | 字节 | 动作 |
| --- | --- | --- | --- |
| `0x05` | 继电器1 吸合 | `0x55` | 继电器1 释放 |
| `0x06` | 继电器2 吸合 | `0x66` | 继电器2 释放 |
| `0x07` | 继电器3 吸合 | `0x77` | 继电器3 释放 |
| `0x08` | 继电器4 吸合 | `0x88` | 继电器4 释放 |
| `0x09` | 继电器5 吸合 | `0x99` | 继电器5 释放 |

- 上行 JSON 末尾新增 `"Relay":%d`（位图 bit0~bit4 = 继电器1~5，1 = 吸合），每秒按 `RELAY_Struct.Get(i)` 实时拼出。
- 按键/屏幕逻辑未改（用户选只走 WiFi 命令）。

### 11.4 编译结果

Keil 命令行（UV4 -b）：**0 Error(s), 0 Warning(s)**；Code=174896 RO-data=155040 RW-data=772 ZI-data=92348。

---

## 十二、会话七：屏幕 4 个开关只控继电器 + 标签改「继电器」（2026-12-19）

> 需求：屏幕底部 4 个开关（`screen_sw_1~4`）原只翻转 LED1~4，改为 WiFi 之外的**备用控制通道**直接控制继电器开关；随后补充要求：屏幕底部 4 个文字标签也由 Led1~4 改成继电器，开关**只控继电器、不再控 LED**。

### 12.1 改动

| 文件 | 改动 |
| --- | --- |
| `libraries/src/generated/events_init.c` | 4 个开关事件处理函数删掉 `LED.Toggle(LED1~4)`，只保留 `if(status) RELAY_Struct.On(0~3); else RELAY_Struct.Off(0~3)`：开关 checked→吸合、unchecked→释放（不是 Toggle，开关位置 = 继电器状态） |
| `libraries/src/generated/setup_scr_screen.c` | `screen_label_1~4` 文本 `Led1~Led4` → `继电器1~4`；字体 `lv_font_montserrat_16` → `my_chinese_font`（字库原已含继/电/器/数字）；标签尺寸 48×17 → 58×17，位置改为 x=4/61/118/175、y=283（对齐 4 个开关中心，文字宽约 3×16+8=56 px） |

- 开关1~4 对应继电器1~4（index 0~3）。继电器5 无对应开关，仍只受 WiFi 命令 `0x09`/`0x99` 控制。
- 硬件按键 KEY1~4 仍只翻转 LED1~4；WiFi 命令不变。`RELAY_Struct` 已在 `APP.h` 中引入，无需新增 include / 工程文件。
- 继电器状态来自实际 GPIO 输出，WiFi 上报的 `Relay` 位图会实时反映开关操作结果。

### 12.2 编译结果

Keil 命令行（UV4 -b，target LVGL）：**0 Error(s), 0 Warning(s)**；Code=174924 RO-data=137876 RW-data=764 ZI-data=92348；`Objects/Project.hex` 已重新生成。
（RO 从 155040 降到 137876：4 个底部标签不再引用 `lv_font_montserrat_16`，链接器裁掉了这份字体数据。）

---

## 十三、会话八：ESP32 网关联动——STM32 侧串口帧协议（2026-12-19）

> 依据：`新大陆云平台网关接入需求文档.md` 6.1 与第 7 章。用户明确：**只写 STM32 侧，ESP32 侧不用管**（ESP32 的 Arduino 骨架文件保持原样）。平台侧协议参考桌面《设备接入协议-TCP.doc》（新大陆物联网云平台 TCP 设备接入协议 v1.4：ndp.nlecloud.com:8600，JSON，t=1~10，心跳 `$#AT#`/`$OK##`）。

### 13.1 新增/修改文件

| 文件 | 改动 |
| --- | --- |
| `bsp/BSP_wifi_uart/bsp_wifi_uart.h/.c` | **新增**：STM32↔ESP32 二进制帧协议。帧格式 `0xAA 0x55 \| ver(0x01) \| type \| seq(2,大端) \| len(2,大端) \| payload(JSON, ≤1024) \| crc16(2,小端)`；CRC-16/MODBUS 覆盖 ver~payload；`WifiUart_CRC16/BuildFrame/SendFrame/Feed`，`Feed` 为跨多次接收的字节流状态机，长度越界/CRC 错误自动重同步，CRC 错回调 `WIFI_MSG_INVALID(0xFF)` |
| `APP/app_uplink.h/.c` | **新增**：上行调度。0x01 传感器数据（默认 5 s，变化立即上报，最小间隔 200 ms）；0x02 心跳（默认 10 s，`state/relay/fw/uptime`）；0x03 ACK（`cmd_id/result`，seq 沿用指令帧）；0x04 执行结果（`ts/cmd_id/ch/action/result/state`）；seq 计数；时间同步基准（0x82）`Uplink_GetTime()`（未同步 ts=0）；链路状态（任意有效帧刷新，3 个心跳周期无帧 → 离线）；`report_ms`/`heartbeat_ms` 可配（限幅） |
| `APP/app_downlink.h/.c` | **新增**：下行解析 + 最简 JSON 字段扫描 `json_get_int/json_get_str`。0x81 指令：`cmd_id/ch(1~5,0=全部)/action(on/off/toggle)/duration_ms`，非法通道 `result=1`、未知动作 `result=3`，执行后回 ACK 0x03 + 执行结果 0x04；`duration_ms>0` 到点自动 `Off`（最长 24h）；0x82 时间同步；0x83 配置下发（回 ACK）；0x84 心跳应答；未知类型/CRC 错回 NACK |
| `APP/freertos_app.c` | `vTaskWifi` 重写：`WIFI.Receive(256 字节缓冲, 10ms)` → `WifiUart_Feed` → `Downlink_Process/Uplink_Process` 轮询；UART1 每秒仍打 `Human:%d SoilRaw:a,b,c`。原裸 JSON 上行与单字节命令（0x01~0x09/0x55~0x99）废弃 |
| `APP/APP.h` | 引入 `bsp_wifi_uart.h`、`app_uplink.h`、`app_downlink.h` |
| `project/MDK(V5)/Project.uvprojx` | BSP 组加 `bsp_wifi_uart.c`；APP 组加 `app_uplink.c`、`app_downlink.c`；IncludePath 加 `..\..\bsp\BSP_wifi_uart` |
| `project/MDK(V5)/.eide/eide.yml` | 同步：BSP/APP 文件列表、incList 加 `../../bsp/BSP_wifi_uart` |

### 13.2 协议要点（与需求文档 7.2/7.3 对应）

| 类型 | 方向 | 载荷 |
| --- | --- | --- |
| 0x01 | STM32→ESP32 | `{"ts":..,"dev":"stm32f407-01","sensors":{"temp":..,"humi":..,"soil1":..,"soil2":..,"soil3":..,"human":..,"human1":..,"human2":..},"relay":[r1..r5]}` |
| 0x02 | STM32→ESP32 | `{"state":1,"relay":位图,"fw":"1.0.0","uptime":秒}` |
| 0x03 | STM32→ESP32 | `{"cmd_id":"..","result":0}` |
| 0x04 | STM32→ESP32 | `{"ts":..,"cmd_id":"..","ch":..,"action":"..","result":0,"state":..}` |
| 0x81 | ESP32→STM32 | `{"cmd_id":"..","ts":..,"ch":1~5或0,"action":"on/off/toggle","duration_ms":0}` |
| 0x82 | ESP32→STM32 | `{"ts":Unix秒}` |
| 0x83 | ESP32→STM32 | `{"report_ms":..,"heartbeat_ms":..}` |
| 0x84 | ESP32→STM32 | `{"online":0/1}`（仅刷新链路） |

- 传感器字段按实际硬件（土壤1~3、人体1/2），需求文档示例里的 `lux/adc0` 未采用（光照已停用、无 ADC 电压通道）。
- 结果码：0 成功 / 1 通道非法 / 2 执行失败 / 3 未知指令或非法帧。
- 需求里的“界面提示链路断开”本次未做（只维护 `Uplink_IsOnline()` 状态）。

### 13.3 屏幕显示 ESP32 连接状态（追加）

| 文件 | 改动 |
| --- | --- |
| `libraries/src/generated/gui_guider.h` | `lv_ui` 新增 `lv_obj_t *screen_label_esp` |
| `libraries/src/generated/setup_scr_screen.c` | 新增标签 `screen_label_esp`：`my_chinese_font`、位置 (4,230)、大小 200×18、初始文字「ESP32: 未连接」 |
| `APP/app_uplink.h/.c` | 新增 `s_ever_online` + `Uplink_GetLinkState()`：0=未连接（从未收到有效帧）/ 1=连接正常（在线）/ 2=连接断开（曾连接后超时） |
| `APP/freertos_app.c` | `vTaskWifi` 每轮查询 `Uplink_GetLinkState()`，状态变化且屏幕亮时拿 `xGuiMutex` 调 `lv_label_set_text` 更新标签（息屏时保持待更新，亮屏后立即补上） |

- 状态文字：`ESP32: 未连接` / `ESP32: 连接正常` / `ESP32: 连接断开`（字库无「已/等」字形，用「连接正常」表述，未重新生成字库）。
- 编译：**0 Error(s), 0 Warning(s)**；Code=177532 RO-data=138020 RW-data=824 ZI-data=95040。

### 13.4 构建结果

Keil 命令行（UV4 -b，target LVGL）：**0 Error(s), 0 Warning(s)**；`Objects/Project.hex` 已重新生成。相对上版 RAM +约 2.7 KB、Flash +约 2.7 KB。

### 13.5 未做 / 待上机

- 未上机验证；ESP32 侧程序按用户要求未写（只做了 STM32 侧）。
- 平台数据点/凭据（device/key/apitag）需联调时再定；需求文档 §14 的待确认项大部分已可由代码回答（Q-01 UART5 115200，Q-02 实际传感器，Q-03 5 路低电平触发）。

---

## 十四、会话九：VS Code + EIDE 开发环境（2026-12-19）

> 需求：和 ESP32 一样用 VS Code 开发 STM32。工程是 Keil AC5（StdPeriph）工程，不是 CMake/CubeIDE 工程，走 **EIDE 扩展（cl.eide 3.27.2）** 构建（直接调用 Keil 的 ARMCC V5.06），不引入 CMake。

### 14.1 VS Code 侧配置

| 项 | 内容 |
| --- | --- |
| 配置（profile） | VS Code 用户配置 `STM32`（`profiles\-7365d9d6`），专用，不影响主配置 |
| 工作区 | `project/MDK(V5)/Project.code-workspace`（两个文件夹：`MDK(V5)` 与工程根目录） |
| 编译器路径 | profile 设置 `EIDE.ARM.ARMCC5.InstallDirectory = D:\Keil_v5\ARM\ARMCC` |
| OpenOCD | EIDE 自带 `~\.eide\tools\openocd_7a1adfbec_mingw32\bin\openocd.exe`，profile 里 `EIDE.OpenOCD.ExePath` 已指 |
| 工程配置 | `project/MDK(V5)/.eide/eide.yml`（EIDE 从 Keil 工程导入，target `LVGL`，toolchain `AC5`，outDir `build`） |
| 构建产物 | `project/MDK(V5)/build/LVGL/`：`Project.axf/.hex/.s19/.map`、`compile_commands.json` |
| IntelliSense | EIDE 自带 cpptools Configuration Provider（无需 `c_cpp_properties.json`）；工作区设置里把 `C_Cpp.intelliSenseEngine` 设回 `default`（STM32 profile 里原为 disabled，那是 ESP-IDF 用 clangd 的设置） |

### 14.2 关键修复：EIDE 构建缺 `--no_multibyte_chars`

EIDE 导入的 Keil 编译 Misc Controls 只有 `--diag_suppress=68,111,188,223,546,1295`，漏了 Keil 工程里同样写在 Misc Controls 的 **`--no_multibyte_chars`**。ARMCC V5 默认按系统中文代码页（GBK）解析源文件，而源码是 UTF-8 无 BOM，`freertos_app.c` 里的 `"ESP32: 未连接"` 字节被 GBK 吃掉了结尾引号 → `#8: missing closing quote` 等 2 个错误 + 14 个 multibyte 警告。

修复：`.eide/eide.yml` 的 `toolchainConfigMap.AC5.options.c/cpp-compiler` 里 `C_FLAGS` / `CXX_FLAGS` 追加 ` --no_multibyte_chars`：

```yaml
CXX_FLAGS: --diag_suppress=68,111,188,223,546,1295 --no_multibyte_chars
C_FLAGS: --diag_suppress=68,111,188,223,546,1295 --no_multibyte_chars
```

（也可在 EIDE 项目设置 → Builder Options → C/C++ Compiler 的 Misc Controls 里加，效果相同。）

### 14.3 验证（命令行跑 EIDE 的 unify_builder）

用 EIDE 生成的 `builder.params` 副本（`C_FLAGS/CXX_FLAGS` 加上同一参数）跑 `unify_builder.exe -p ... --rebuild`：

- 244 个 C + 1 个汇编，全量重建约 8 秒：**0 Error / 0 Warning**
- `Program Size: Code=177532 RO-data=138024 RW-data=820 ZI-data=95036`（与 Keil 构建一致，±几个字节）
- 产出 `build/LVGL/Project.hex`（888231 B）、`Project.axf`、`Project.s19`，并生成 `compile_commands.json`

### 14.4 清理与新增配置

- 删掉工程根目录被 CMake Tools 误触生成的 `build/`（CMakeCache 指向 `FreeRTOS/include`，arm-none-eabi-gcc）和根 `.vscode/settings.json`（`cmake.sourceDirectory`）
- `Project.code-workspace`：删掉无效的 `stm32cube-ide-clangd.path: "cube"`，改为 `stm32cube-ide-clangd.enable: false` + `cmake.configureOnOpen: false` + `C_Cpp.intelliSenseEngine: default`（IntelliSense 配置由 EIDE 的 cpptools Provider 提供，不设 `compileCommands`，见 14.6）
- `project/MDK(V5)/.vscode/launch.json`：原 CMake Script 配置换成 cortex-debug 的 OpenOCD（CMSIS-DAP）配置（executable = `build/LVGL/Project.axf`，`interface/cmsis-dap.cfg` + `target/stm32f4x.cfg`，gdb 用 STM32CubeCLT 的 `arm-none-eabi-gdb.exe`，SVD = `D:\STM32CubeCLT_1.18.0\STMicroelectronics_CMSIS_SVD\STM32F407.svd`，未接探针未实测）
- 烧录：EIDE 的 Flash（uploader=OpenOCD，interface cmsis-dap，target stm32f4x，与 Keil 里用的 CMSIS-DAP 调试器一致）

### 14.5 怎么用

- 打开 `project/MDK(V5)/Project.code-workspace`（VS Code 配置选 `STM32`）
- 底部状态栏 EIDE 的 Build / Flash 按钮，或 `Ctrl+Shift+B` 选 build/rebuild/flash 任务（`project/MDK(V5)/.vscode/tasks.json` 里的 EIDE 任务）
- 改了 `eide.yml` 后要 **Reload Window** 让 EIDE 重新读；若 EIDE 报 “Busy ! Please wait.” 删 `build/LVGL/.lock`
- 调试：F5 选 `Cortex Debug: OpenOCD (CMSIS-DAP)`

### 14.6 IntelliSense 修正：cpptools 报「无法使用 compilerPath armcc.exe 解析配置」

- 原因：之前工作区设置里加了 `C_Cpp.default.compileCommands` 指向 EIDE 的 `compile_commands.json`，cpptools 把命令里的 `D:\Keil_v5\ARM\ARMCC\bin\armcc.exe` 当 compilerPath 去探测内置宏（armcc 不支持 cpptools 的探测方式）→ 弹这条提示
- 修正：
  - 删掉 `C_Cpp.default.compileCommands`，改由 EIDE 的 cpptools Provider 直接下发 include/defines（compilerPath 为空，不再探测）
  - `.eide/eide.yml` incList 追加 `D:/Keil_v5/ARM/ARMCC/include`（EIDE Provider 不会自动带编译器系统头目录，补上后 `<stdint.h>` 等能解析）
  - `.eide/eide.yml` defineList 追加 `__CC_ARM`（EIDE 给 cpptools 过滤掉的内置宏里没有它，补上后 CMSIS 头走 `#if defined(__CC_ARM)` 分支；armcc 本身已预定义，`-D__CC_ARM` 实测无告警）
- 改完 `.eide/eide.yml` 需 Reload Window；全量重建验证仍 0 Error / 0 Warning、Size 不变

### 14.7 CMake Tools 误报「配置失败。是否要尝试使用 CMake 调试程序进行配置?」

- 原因：STM32 配置（profile）里装了 CMake Tools（STM32Cube Core 依赖它，卸载不掉），它扫到 `FreeRTOS/include/CMakeLists.txt`（FreeRTOS 自带的示例 CMake，和本工程无关），在根目录写了 `.vscode/settings.json` 的 `cmake.sourceDirectory=…/FreeRTOS/include` 并生成根 `build/`，用 arm-none-eabi-gcc 配置必然失败 → 弹提示
- 处理：删掉根 `.vscode/` 和根 `build/`；工作区 `Project.code-workspace` 设置里加 `cmake.configureOnOpen/configureOnEdit/automaticReconfigure/autoSelectActiveFolder/showConfigureWithDebuggerNotification` 全 `false`
- 本工程构建只走 EIDE，不用 CMake；若 CMake Tools 还弹，在扩展面板里对 CMake Tools 选「禁用（工作区）」

---

## 十五、附：记录来源会话

| 会话 | 日期（本地时间） | 会话文件 |
| --- | --- | --- |
| Keil5 修复 | 2026-12-13 15:03–16:49 | `~\.claude\projects\C--Users-PaleYonder\0336b879-28a9-4ba5-9a59-1bef6eae8217.jsonl` |
| 项目通读 + 详解 md | 2026-12-13 20:23–20:30 | `~\.claude\projects\C--Users-PaleYonder\a40d5c1c-434e-421d-af5d-1e186b1f6432.jsonl` |
| DHT11 方案评估 | 2026-12-14 20:27–20:37 | `~\.claude\projects\C--Users-PaleYonder\845f6813-6151-4682-9803-10eeb0af2650.jsonl` |
| DHT11 改造实施 | 2026-12-15 16:26–16:33 | `~\.claude\projects\C--Users-PaleYonder-Desktop\df9cd684-0dce-4251-8e01-f0cb9c2eae1a.jsonl` |
| 按《配置使用情况23.xlsx》重构引脚 | 2026-12-17 13:5x– | 会话 `392c09e6-a211-4291-bf14-3dc56a1b36ee` |
| 土壤标定 + DHT11 诊断 + 继电器 WiFi 控制 | 2026-12-17 晚 | 本次会话 `13c3d3fe-ff9e-4d87-b7eb-d8d20f24ba4b` |
| 屏幕开关增加继电器备用控制 | 2026-12-19 | 会话 `8e60adec-429d-4b4f-87ac-d83a8a6caf5c` |
| ESP32 网关联动（STM32 侧帧协议） | 2026-12-19 | 会话 `8e60adec-429d-4b4f-87ac-d83a8a6caf5c` |
| VS Code + EIDE 开发环境（STM32 侧） | 2026-12-19 | 会话 `27cb0f9e-5379-4f3c-8f25-d24ca3683923` |
