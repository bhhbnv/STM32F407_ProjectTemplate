#ifndef APP_DHT11_H
#define APP_DHT11_H

#include "stm32f4xx.h"

// ==========================================
// DHT11 温湿度传感器接口定义
// ==========================================
typedef void (*DHT11_Init_t)(void);
typedef uint8_t (*DHT11_GetData_t)(float *temp, float *humi);

typedef struct
{
    DHT11_Init_t    Init;
    DHT11_GetData_t Data;
} DHT11_TypeDef;

extern const DHT11_TypeDef DHT11_Struct;

#endif
