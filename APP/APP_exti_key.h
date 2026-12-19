#ifndef APP_EXTI_KEY_H
#define APP_EXTI_KEY_H

#include "stm32f4xx.h"

// 自定义函数指针（控制LED）

typedef void(*EXTI_KEY_Init)(void);

typedef struct
{
 EXTI_KEY_Init Init;       // 初始化EXTI&外部KEY
}EXTI_KEY_TypeDef;

extern const EXTI_KEY_TypeDef EXTI_KEY;

#endif
