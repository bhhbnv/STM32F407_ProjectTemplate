#ifndef APP_LED_H
#define APP_LED_H

#include "stm32f4xx.h"

// 自定义函数指针（控制LED）
typedef void (*LED_Control)(uint16_t pin);
typedef void (*LED_Init)(void);

typedef struct
{
    LED_Init    Init;       // 初始化LED
    LED_Control On;         // 点亮LED
    LED_Control Off;        // 熄灭LED
    LED_Control Toggle;     // 翻转LED
}LED_TypeDef;

extern const LED_TypeDef LED;

#endif
