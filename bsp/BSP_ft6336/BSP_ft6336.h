#ifndef _BSP_FT6336_H
#define _BSP_FT6336_H

#include "stm32f4xx.h"
#include "FreeRTOS.h"
#include "task.h"

void FT6336_Init(void);
void FT6336_ReadTouch(uint16_t *x, uint16_t *y, uint8_t *press);
void FT6336_Close(void);
void FT6336_WakeUp(void);
/* ================== 内部接口预留 ================== */
void FT6336_EXTI_Callback(BaseType_t *pxHigherPriorityTaskWoken);

#endif
