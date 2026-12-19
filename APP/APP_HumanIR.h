#ifndef APP_HUMANIR_H
#define APP_HUMANIR_H

#include "stm32f4xx.h"

// ==========================================
// 人体红外传感器接口定义
// ==========================================
typedef void (*Human_IR_Init)(void);
typedef uint8_t (*HumanIR_GetValue)(uint8_t index);

typedef struct
{
    Human_IR_Init    Init;
    HumanIR_GetValue Get;
} HumanIR_TypeDef;

extern const HumanIR_TypeDef HumanIR_Struct;

#endif
