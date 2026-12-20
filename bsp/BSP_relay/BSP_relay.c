#include "BSP_relay.h"
#include "APP_relay.h"

/* 5 路继电器引脚：PD0 / PD1 / PD3 / PD4 / PD5 (PD2 已被 UART5_RX 占用) */
static const uint16_t relay_pin[RELAY_COUNT] = {
    GPIO_Pin_0, GPIO_Pin_1, GPIO_Pin_3, GPIO_Pin_4, GPIO_Pin_5
};

/* 5 路引脚位掩码（与 relay_pin[] 对应）：用于一次性置高电平和初始化 */
#define RELAY_PIN_MASK  (GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_3 | GPIO_Pin_4 | GPIO_Pin_5)

static void Relay_Init_Impl(void)
{
    RCC_AHB1PeriphClockCmd(RELAY_PORT_CLK, ENABLE);

    /* 先写输出高电平（无效电平，不吸合），再切换为推挽输出，避免复位期间误吸合 */
    GPIO_SetBits(RELAY_PORT, RELAY_PIN_MASK);

    GPIO_InitTypeDef GPIO_InitStruct;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_InitStruct.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_InitStruct.GPIO_Pin = RELAY_PIN_MASK;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RELAY_PORT, &GPIO_InitStruct);
}

/* index: 0~4 对应继电器 1~5 */
static void Relay_On_Impl(uint8_t index)
{
    if(index >= RELAY_COUNT) return;
    GPIO_ResetBits(RELAY_PORT, relay_pin[index]);   /* 低电平触发吸合 */
}

static void Relay_Off_Impl(uint8_t index)
{
    if(index >= RELAY_COUNT) return;
    GPIO_SetBits(RELAY_PORT, relay_pin[index]);     /* 高电平释放 */
}

static void Relay_Toggle_Impl(uint8_t index)
{
    if(index >= RELAY_COUNT) return;
    if(GPIO_ReadOutputDataBit(RELAY_PORT, relay_pin[index]) == Bit_RESET)
        GPIO_SetBits(RELAY_PORT, relay_pin[index]);
    else
        GPIO_ResetBits(RELAY_PORT, relay_pin[index]);
}

/* 返回 1 表示继电器吸合 */
static uint8_t Relay_Get_Impl(uint8_t index)
{
    if(index >= RELAY_COUNT) return 0;
    return (GPIO_ReadOutputDataBit(RELAY_PORT, relay_pin[index]) == Bit_RESET) ? 1 : 0;
}

const RELAY_TypeDef RELAY_Struct = {
    .Init = Relay_Init_Impl,
    .On = Relay_On_Impl,
    .Off = Relay_Off_Impl,
    .Toggle = Relay_Toggle_Impl,
    .Get = Relay_Get_Impl
};
