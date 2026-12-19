#ifndef APP_RELAY_H
#define APP_RELAY_H

#include "stm32f4xx.h"

// ==========================================
// 5 路继电器接口定义 (低电平触发)
// ==========================================
typedef void (*RELAY_Init_t)(void);
typedef void (*RELAY_Ctrl_t)(uint8_t index);
typedef uint8_t (*RELAY_Get_t)(uint8_t index);

typedef struct
{
    RELAY_Init_t Init;
    RELAY_Ctrl_t On;
    RELAY_Ctrl_t Off;
    RELAY_Ctrl_t Toggle;
    RELAY_Get_t  Get;
} RELAY_TypeDef;

extern const RELAY_TypeDef RELAY_Struct;

#endif
