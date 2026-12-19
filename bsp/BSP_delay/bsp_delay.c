#include "stm32f4xx.h"
#include "bsp_delay.h"
/* ========================================================= */
/* 硬件定时器 TIM6 初始化（专用于微秒级精准延时）             */
/* ========================================================= */
void TIM6_Delay_Init(void)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;

    /* 1. 使能 TIM6 时钟（挂载在APB1上，时钟频率通常为84MHz） */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM6, ENABLE);

    /* 2. 配置定时器参数 */
    /* 预分频：84MHz / 84 = 1MHz（也就是每1微秒一个tick） */
    TIM_TimeBaseStructure.TIM_Prescaler = 84 - 1; 
    
    /* 自动重装载值：设为最大65535（因此一次最大延时65.535毫秒） */
    TIM_TimeBaseStructure.TIM_Period = 0xFFFF;
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    
    /* 计数器模式（从0计数到65535） */
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;

    TIM_TimeBaseInit(TIM6, &TIM_TimeBaseStructure);
    
    /* 注意：初始化时先不要启动定时器，需要时再启动 */
    TIM_Cmd(TIM6, DISABLE);
}

/* ========================================================= */
/* 软件硬件方式微秒延时（只支持单次延时65535微秒）           */
/* 注意：在有OS的工程中，建议使用延时1000微秒（1ms）以内的  */
/* ========================================================= */
void TIM6_Delay_us(uint16_t us)
{
    /* 1. 清零计数器，准备开始计时 */
    TIM_SetCounter(TIM6, 0);
    
    /* 2. 启动定时器，开始计数 */
    TIM_Cmd(TIM6, ENABLE);
    
    /* 3. 循环等待，直到计数达到需要的微秒数 */
    while(TIM_GetCounter(TIM6) < us);
    
    /* 4. 时间到达，关闭定时器，停止计时 */
    TIM_Cmd(TIM6, DISABLE);
}
