#ifndef __BSP_LIGHT_H
#define __BSP_LIGHT_H

#include "stm32f4xx.h"

// ==========================================
// 光照传感器底层接口 (PC0, Channel 10, ADC1 + DMA2_Stream0)
// ==========================================
void LightSensor_ADC_DMA_Init(void);
uint16_t LightSensor_GetRawADC(void);
float LightSensor_GetPercent(void);

#endif
