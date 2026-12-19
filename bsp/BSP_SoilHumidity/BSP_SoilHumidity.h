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

/* 土壤湿度3: PC3 -> ADC1_IN13 */
#define RCC_SOILHUMIDITY_GPIO_3     RCC_AHB1Periph_GPIOC
#define PORT_SOILHUMIDITY_3         GPIOC
#define GPIO_SOILHUMIDITY_3         GPIO_Pin_3
#define CHANNEL_SOILHUMIDITY_3      ADC_Channel_13

/* ADC1 + DMA2_Stream0 映射 */
#define RCC_SOILHUMIDITY_ADC        RCC_APB2Periph_ADC1
#define PORT_ADC                    ADC1
#define SOIL_DMA_STREAM             DMA2_Stream0
#define SOIL_DMA_CHANNEL            DMA_Channel_0
#define RCC_SOILHUMIDITY_DMA        RCC_AHB1Periph_DMA2

/* ================= 土壤湿度两点标定 =================
 * 每个通道用「干点」「湿点」两个 ADC 原始值做线性换算：
 *   raw == 干点 → 0% ；raw == 湿点 → 100% ；中间线性插值，超出范围截断。
 * 常见电阻式/电容式土壤探头都是越湿 ADC 读数越小（干点 > 湿点）；
 * 如果你的探头方向相反，把对应通道的干点/湿点两个数对调即可。
 * 标定方法：看 UART1(115200) 调试口每秒打印的 SoilRaw:a,b,c 原始值 —
 *   1) 探头放空气中  记下该通道数 → 填 SOIL_CAL_DRY_x
 *   2) 探头浸入水中  记下该通道数 → 填 SOIL_CAL_WET_x
 * 下面是占位默认值（按常见 12 位探头估），建议实测后替换。
 */
#define SOIL_CAL_DRY_1              4095u
#define SOIL_CAL_WET_1              1500u
#define SOIL_CAL_DRY_2              4095u
#define SOIL_CAL_WET_2              1500u
#define SOIL_CAL_DRY_3              4095u
#define SOIL_CAL_WET_3              1500u

#endif /* _BSP_SOILHUMIDITY_H_ */
