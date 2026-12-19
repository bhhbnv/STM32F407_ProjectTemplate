#ifndef APP_AP3216C_H
#define APP_AP3216C_H

#include "stm32f4xx.h"

typedef void (*AP3216C_Init)(void);
typedef uint16_t (*AP3216C_ReadData)(void);

typedef struct
{
    AP3216C_Init    Init;
    AP3216C_ReadData Light;
    AP3216C_ReadData Pir;
    AP3216C_ReadData Dist;
}AP3216C_TypeDef;

extern const AP3216C_TypeDef AP3216C;

#endif
