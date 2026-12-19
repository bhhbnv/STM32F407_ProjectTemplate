#include "bsp_key.h"
#include "app_key.h"

static void key_Init(void)
{
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA|RCC_AHB1Periph_GPIOC|RCC_AHB1Periph_GPIOE, ENABLE);
    GPIO_InitTypeDef GPIO_InitStruct;

    // 1. PE KEY1~KEY4：内部下拉，高电平按下
    GPIO_InitStruct.GPIO_Pin   = KEY1 | KEY2 | KEY3 | KEY4;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_IN;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_InitStruct.GPIO_PuPd  = GPIO_PuPd_NOPULL;
    GPIO_Init(GPIOE, &GPIO_InitStruct);

    // 2. PA LCD_KEY1：屏幕按键，低电平按下 → 内部上拉输入
    GPIO_InitStruct.GPIO_Pin   = LCD_KEY1;
    GPIO_Init(LCD_KEY1_PORT, &GPIO_InitStruct);

    // 3. PE LCD_KEY2：屏幕按键，上拉输入
    GPIO_InitStruct.GPIO_Pin   = LCD_KEY2;
    GPIO_Init(LCD_KEY2_PORT, &GPIO_InitStruct);

    // 4. PC LCD_KEY3：屏幕按键，上拉输入
    GPIO_InitStruct.GPIO_Pin   = LCD_KEY3;
    GPIO_Init(LCD_KEY3_PORT, &GPIO_InitStruct);
}

/* 防抖Scan：你原有判断不动，LCD按键==0按下、实体==1按下 */
static uint8_t key_Scan(void)
{
    uint8_t KeyNum = 0;
    static uint8_t key_state = 0;

    /* 读取按键电平 */
    if(GPIO_ReadInputDataBit(KEY_PORT, KEY1) == 1)
        KeyNum = 1;
    else if(GPIO_ReadInputDataBit(KEY_PORT, KEY2) == 1)
        KeyNum = 2;
    else if(GPIO_ReadInputDataBit(KEY_PORT, KEY3) == 1)
        KeyNum = 3;
    else if(GPIO_ReadInputDataBit(KEY_PORT, KEY4) == 1)
        KeyNum = 4;
    else if(GPIO_ReadInputDataBit(LCD_KEY1_PORT, LCD_KEY1) == 1)
        KeyNum = 5;
    else if(GPIO_ReadInputDataBit(LCD_KEY2_PORT, LCD_KEY2) == 1)
        KeyNum = 6;
    else if(GPIO_ReadInputDataBit(LCD_KEY3_PORT, LCD_KEY3) == 1)
        KeyNum = 7;
    else
        KeyNum = 0;
    
    /* 边沿触发防抖，单次按下只返回一次键值 */
    if(KeyNum != 0 && key_state == 0)
    {
        key_state = 1;
        return KeyNum;
    }
    if(KeyNum == 0)
    {
        key_state = 0;
    }
    return 0;
}

const KEY_TypeDef KEY = {
    .Init = key_Init,
    .Scan = key_Scan
};
