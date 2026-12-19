#ifndef APP_LIGHT_H
#define APP_LIGHT_H

#include "stm32f4xx.h"

// ==========================================
// 光照传感器接口定义 (ADC + DMA)
// ==========================================
typedef void (*LIGHT_Init)(void);
typedef uint16_t (*LIGHT_GetRaw)(void);
typedef float (*LIGHT_GetPercent)(void);

typedef struct
{
    LIGHT_Init       Init;
    LIGHT_GetRaw     GetRaw;
    LIGHT_GetPercent GetPercent;
} LIGHT_TypeDef;

extern const LIGHT_TypeDef LIGHT_Struct;

#endif
