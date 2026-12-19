#include "app_led.h"
#include "bsp_led.h"
#include <stm32f4xx.h>

static void led_init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOE, ENABLE);
    
    GPIO_InitStruct.GPIO_Pin = LED1 | LED2 | LED3 | LED4;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_InitStruct.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(LED_PORT, &GPIO_InitStruct);
    
    GPIO_ResetBits(LED_PORT, LED1 | LED2 | LED3 | LED4);
}

static void led_on(uint16_t pin)
{
    GPIO_SetBits(LED_PORT, pin);
}

static void led_off(uint16_t pin)
{
    GPIO_ResetBits(LED_PORT, pin);
}

static void led_toggle(uint16_t pin)
{
    if(GPIO_ReadOutputDataBit(LED_PORT, pin))
        GPIO_ResetBits(LED_PORT, pin);
    else
        GPIO_SetBits(LED_PORT, pin);
}

// 绑定结构体
const LED_TypeDef LED = {
    .Init    = led_init,
    .On      = led_on,
    .Off     = led_off,
    .Toggle  = led_toggle
};
