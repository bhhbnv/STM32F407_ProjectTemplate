#include "APP.h"

void HumanIR_Init(void)
{
    RCC_AHB1PeriphClockCmd(RCC_HUMANIR,ENABLE);
    GPIO_InitTypeDef GPIO_InitStruct;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IN;
    GPIO_InitStruct.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStruct.GPIO_Pin = GPIO_HUMANIR1 | GPIO_HUMANIR2;
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_DOWN;   /* 输入模式，下拉 */
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(PORT_HUMANIR,&GPIO_InitStruct);
}

/* index: 0 = SR501-1(PC1), 1 = SR501-2(PC2); 检测到人输出高电平 */
uint8_t Get_HumanIR(uint8_t index)
{
    uint16_t pin = (index == 0) ? GPIO_HUMANIR1 : GPIO_HUMANIR2;
    return ( GPIO_ReadInputDataBit(PORT_HUMANIR, pin) ? 1 : 0);
}

const HumanIR_TypeDef HumanIR_Struct = {
    .Init = HumanIR_Init,
    .Get = Get_HumanIR
};
