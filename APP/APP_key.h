#ifndef APP_KEY_H
#define APP_KEY_H

#include "stm32f4xx.h"

// 自定义函数指针（控制LED）
typedef uint8_t (*KEY_Scan)(void);
typedef void (*KEY_Init)(void);

typedef struct
{
    KEY_Init    Init;       // 初始化KEY
    KEY_Scan Scan;         // 读取KEY
}KEY_TypeDef;

extern const KEY_TypeDef KEY;

#endif
