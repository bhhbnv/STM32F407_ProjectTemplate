#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

#include "stm32f4xx.h"

// ==========================================
// DHT11 温湿度传感器底层接口（单总线）
// DATA 引脚：PB12
// 接线：VCC 3.3~5.5V，GND，DATA -> PB12
//       DATA 经 4.7kΩ 上拉电阻接到 VCC（模块通常自带上拉）
// ==========================================
#define DHT11_GPIO_PORT     GPIOB
#define DHT11_GPIO_PIN      GPIO_Pin_12
#define DHT11_GPIO_CLK      RCC_AHB1Periph_GPIOB

/* ================= 诊断 =================
 * g_dht11_err：最近一次读取失败的原因码（0 = 成功）
 *   1 = 起始前总线空闲就是低电平（上拉/接线/供电问题）
 *   2 = 等传感器应答低电平超时（传感器无响应：接线/引脚/供电）
 *   3 = 等应答低电平结束超时
 *   4 = 等应答高电平结束超时
 *   5 = 等数据位超时（应答正常，数据位时序不对）
 *   6 = 校验失败（应答正常但不是有效数据）
 * DHT11_DEBUG = 1 时，vTaskSensor 在失败后每 2s 往 UART1(115200) 打一行：
 *   [DHT11] err=N raw=xx xx xx xx xx
 * 调试完把 DHT11_DEBUG 改回 0 即可关闭串口输出。
 */
#define DHT11_DEBUG         1

extern volatile uint8_t g_dht11_err;
extern volatile uint8_t g_dht11_raw[5];

void DHT11_Init(void);
uint8_t DHT11_GetTempHumi(float *temp, float *humi);

#endif
