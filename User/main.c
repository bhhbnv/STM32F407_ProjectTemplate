#include "stm32f4xx.h"
#include "APP.h"

volatile uint8_t g_dma_ready = 1;

void LCD_DMA_TC_Callback(void)
{ 
    g_dma_ready = 1; 
}

int main(void)
{
    APP_Init();
    while(1);
}
