#ifndef _BSP_SOILHUMIDITY_H_
#define _BSP_SOILHUMIDITY_H_

#include "stm32f4xx.h"

/* ================= 硬件物理层映射 ================= */
/* 三路土壤湿度共用 ADC1，依次扫描 IN1 / IN10 / IN13，DMA2_Stream0 循环搬运 */
#define SOIL_CHANNEL_NUM            3

/* 土壤湿度1: PA1 -> ADC1_IN1 */
#define RCC_SOILHUMIDITY_GPIO_1     RCC_AHB1Periph_GPIOA
#define PORT_SOILHUMIDITY_1         GPIOA
#define GPIO_SOILHUMIDITY_1         GPIO_Pin_1
#define CHANNEL_SOILHUMIDITY_1      ADC_Channel_1

/* 土壤湿度2: PC0 -> ADC1_IN10 */
#define RCC_SOILHUMIDITY_GPIO_2     RCC_AHB1Periph_GPIOC
#define PORT_SOILHUMIDITY_2         GPIOC
#define GPIO_SOILHUMIDITY_2         GPIO_Pin_0
#define CHANNEL_SOILHUMIDITY_2      ADC_Channel_10

/* 土壤湿度3: PC3 -> ADC1_IN13（与土壤湿度2 同在 GPIOC，初始化时共用 GPIO_2 的端口/时钟宏） */
#define GPIO_SOILHUMIDITY_3         GPIO_Pin_3
#define CHANNEL_SOILHUMIDITY_3      ADC_Channel_13

/* ADC1 + DMA2_Stream0 映射 */
#define RCC_SOILHUMIDITY_ADC        RCC_APB2Periph_ADC1
#define PORT_ADC                    ADC1
#define SOIL_DMA_STREAM             DMA2_Stream0
#define SOIL_DMA_CHANNEL            DMA_Channel_0
#define RCC_SOILHUMIDITY_DMA        RCC_AHB1Periph_DMA2

/* ================= 土壤湿度两点标定 =================
 * 当前探头（12-29 换）：电容式土壤湿度传感器 v2.0（TELESKY MK011169 / HW-390）
 *   三线接口 GND / VCC / AOUT；模块支持 3.3~5.5V，本板除继电器外所有传感器统一 VCC=3.3V 供电
 *   （与 ADC 参考 VDDA 同源，比例式测量）；AOUT 0~3.0V；
 *   越湿输出越低（干点 ADC 大、湿点 ADC 小）；插入深度不要超过板上红色警戒线。
 *   板载 ADC 为 12 位、参考 3.3V：3.0V 约对应 raw 3723，不会超出引脚输入范围。
 *
 * 每个通道用「干点」「湿点」两个 ADC 原始值做线性换算：
 *   raw == 干点 → 0% ；raw == 湿点 → 100% ；中间线性插值，超出范围截断。
 * 若探头方向相反，把对应通道的干点/湿点两个数对调即可。
 * 标定方法（说明书「干湿度校准」）：看 UART1(115200) 调试口每秒打印的 SoilRaw:a,b,c 原始值 —
 *   1) 探头放空气中             记下该通道数 → 填 SOIL_CAL_DRY_x
 *   2) 探头浸入水中（到标记深度） 记下该通道数 → 填 SOIL_CAL_WET_x
 * 下面是占位默认值：手册示例 Air=520 / Water=260 是 Arduino 10 位、5V 供电下的读数；
 * 本板 VCC=3.3V 供电时输出幅度按电源比例缩小，按同比例换算到 12 位：
 *   520/1023*4095≈2081，260/1023*4095≈1041。
 * 实际读数和供电/插入深度/土壤松紧有关，务必用 SoilRaw 实测后替换。
 */
#define SOIL_CAL_DRY_1              2081u
#define SOIL_CAL_WET_1              1041u
#define SOIL_CAL_DRY_2              2081u
#define SOIL_CAL_WET_2              1041u
#define SOIL_CAL_DRY_3              2081u
#define SOIL_CAL_WET_3              1041u

#endif /* _BSP_SOILHUMIDITY_H_ */
