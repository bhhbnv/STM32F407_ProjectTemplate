#include "BSP_lcd.h"

/* ================= 弱定义函数（可被外部重写）================ */
__weak void LCD_HW_Delay_ms(uint32_t ms)
{
    volatile uint32_t i, j;
    for(i = 0; i < ms; i++)
        for(j = 0; j < 20000; j++);
}

__weak void LCD_DMA_TC_Callback(void)
{
}
/* ========================================================= */

/* ========================================================= */
/* 底层SPI读写字节                                           */
/* ========================================================= */
static void SPI1_WriteByte(uint8_t data)
{
    uint32_t timeout;
    
    timeout = 0xFFFF;
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_TXE) == RESET) {
        if((timeout--) == 0) return; /* 加入超时防卡死 */
    }
    
    SPI_I2S_SendData(SPI1, data);
    
    timeout = 0xFFFF;
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_BSY) == SET) {
        if((timeout--) == 0) return; /* 加入超时防卡死 */
    }
}

static void LCD_WriteCmd(uint8_t cmd)
{
    LCD_DC(0);
    SPI1_WriteByte(cmd);
}

static void LCD_WriteData(uint8_t data)
{
    LCD_DC(1);
    SPI1_WriteByte(data);
}

static void LCD_SetWindow(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    LCD_WriteCmd(0x2A);
    LCD_WriteData(x1 >> 8); LCD_WriteData(x1 & 0xFF);
    LCD_WriteData(x2 >> 8); LCD_WriteData(x2 & 0xFF);

    LCD_WriteCmd(0x2B);
    LCD_WriteData(y1 >> 8); LCD_WriteData(y1 & 0xFF);
    LCD_WriteData(y2 >> 8); LCD_WriteData(y2 & 0xFF);
    
    LCD_WriteCmd(0x2C);
}

/**
 * @brief  设置LCD背光亮度
 * @param  brightness: 亮度值，范围0~1000
 *         0为全黑，1000为最亮（高电平有效）
 */
void LCD_SetBrightness(uint16_t brightness)
{
    if (brightness > 1000) {
        brightness = 1000; // 限制最大值，防止溢出Period
    }
    // 修改TIM4 Channel3比较值，改变占空比
    TIM_SetCompare3(TIM4, brightness); 
}

/* ========================================================= */
/* 初始化全流程（GPIO + SPI + DMA + LCD寄存器）              */
/* ========================================================= */
void LCD_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    SPI_InitTypeDef  SPI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;
    DMA_InitTypeDef  DMA_InitStructure;

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA | RCC_AHB1Periph_GPIOB | 
                           RCC_AHB1Periph_GPIOD | RCC_AHB1Periph_GPIOE | 
                           RCC_AHB1Periph_DMA2, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_SPI1, ENABLE);

    GPIO_PinAFConfig(GPIOA, GPIO_PinSource5, GPIO_AF_SPI1);
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource5, GPIO_AF_SPI1); 

    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd  = GPIO_PuPd_UP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_5;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_OUT;
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_14 | GPIO_Pin_1;
    GPIO_Init(GPIOE, &GPIO_InitStructure);
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_14;
    GPIO_Init(GPIOD, &GPIO_InitStructure);
    
 /****************************** 屏幕背光PWM (TIM4 CH3 -> PB8) **************** */   
    TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStruct;
    TIM_OCInitTypeDef TIM_OCInitStruct;

    // 1. 使能时钟
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4, ENABLE);
    // 注意：前面已经RCC_AHB1PeriphClockCmd正确使能了GPIOB时钟

    // 2. 配置PB8为复用功能
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd  = GPIO_PuPd_UP; // 上拉
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_8;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    
    // 3. 将PB8连接到TIM4
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource8, GPIO_AF_TIM4); 

    // 4. 定时器参数配置
    // 假设APB1定时器时钟为84MHz，84M / 84 / 1000 = 1kHz PWM频率，非常合适
    TIM_TimeBaseInitStruct.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInitStruct.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInitStruct.TIM_Period = 1000 - 1;       // 周期，占空比直接设为0-1000
    TIM_TimeBaseInitStruct.TIM_Prescaler = 84 - 1;      // 预分频系数
    TIM_TimeBaseInitStruct.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM4, &TIM_TimeBaseInitStruct);
    
    // 5. 定时器通道3（CH3）PWM输出配置
    TIM_OCInitStruct.TIM_OCMode =  TIM_OCMode_PWM1;
    TIM_OCInitStruct.TIM_OCPolarity = TIM_OCPolarity_Low; // 低电平有效（根据实际硬件连接）
    TIM_OCInitStruct.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStruct.TIM_Pulse = 500; // 初始占空比500/1000（50%亮度）
    
    TIM_OC3Init(TIM4, &TIM_OCInitStruct);
    
    // 6. 使能预装功能和定时器
    TIM_OC3PreloadConfig(TIM4, TIM_OCPreload_Enable);
    TIM_Cmd(TIM4, ENABLE);
/******************************************************************************/

    SPI_InitStructure.SPI_Direction = SPI_Direction_1Line_Tx;
    SPI_InitStructure.SPI_Mode = SPI_Mode_Master;
    SPI_InitStructure.SPI_DataSize = SPI_DataSize_8b;
    SPI_InitStructure.SPI_CPOL = SPI_CPOL_Low;
    SPI_InitStructure.SPI_CPHA = SPI_CPHA_1Edge;
    SPI_InitStructure.SPI_NSS = SPI_NSS_Soft;
    SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_2; 
    SPI_InitStructure.SPI_FirstBit = SPI_FirstBit_MSB;
    SPI_InitStructure.SPI_CRCPolynomial = 7;
    SPI_Init(SPI1, &SPI_InitStructure);
    
    SPI_I2S_DMACmd(SPI1, SPI_I2S_DMAReq_Tx, ENABLE);
    SPI_Cmd(SPI1, ENABLE);

    DMA_DeInit(DMA2_Stream3);
    DMA_InitStructure.DMA_Channel = DMA_Channel_3;
    DMA_InitStructure.DMA_PeripheralBaseAddr = (uint32_t)&(SPI1->DR);
    DMA_InitStructure.DMA_Memory0BaseAddr = 0; 
    DMA_InitStructure.DMA_DIR = DMA_DIR_MemoryToPeripheral;
    DMA_InitStructure.DMA_BufferSize = 0;      
    DMA_InitStructure.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    DMA_InitStructure.DMA_MemoryInc = DMA_MemoryInc_Enable;
    DMA_InitStructure.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte; 
    DMA_InitStructure.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte;         
    DMA_InitStructure.DMA_Mode = DMA_Mode_Normal;
    DMA_InitStructure.DMA_Priority = DMA_Priority_High;
    DMA_InitStructure.DMA_FIFOMode = DMA_FIFOMode_Disable;
    DMA_InitStructure.DMA_FIFOThreshold = DMA_FIFOThreshold_HalfFull;
    DMA_InitStructure.DMA_MemoryBurst = DMA_MemoryBurst_Single;
    DMA_InitStructure.DMA_PeripheralBurst = DMA_PeripheralBurst_Single;
    DMA_Init(DMA2_Stream3, &DMA_InitStructure);

    DMA_ITConfig(DMA2_Stream3, DMA_IT_TC, ENABLE);
    NVIC_InitStructure.NVIC_IRQChannel = DMA2_Stream3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 5; 
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    LCD_RST(0);
    LCD_HW_Delay_ms(100);
    LCD_RST(1);
    LCD_HW_Delay_ms(50);
    LCD_CS(1);

    LCD_CS(0);
    LCD_WriteCmd(0x11);
    LCD_HW_Delay_ms(120);
    LCD_WriteCmd(0x36);
    LCD_WriteData(0x00); 
    LCD_WriteCmd(0x3A);
    LCD_WriteData(0x55); 
    LCD_WriteCmd(0x21);
    LCD_WriteCmd(0x29);
    LCD_CS(1);
    
    LCD_SetBrightness(500); //50%亮度，太亮或太暗请自行调整
}

/* ========================================================= */
/* LVGL专用刷屏接口：8-bit字节 + DMA                         */
/* ========================================================= */
void LCD_Fill_DMA(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t *color_p)
{
    uint32_t total_bytes = (x2 - x1 + 1) * (y2 - y1 + 1) * 2; 

    LCD_CS(0);
    LCD_SetWindow(x1, y1, x2, y2);
    LCD_DC(1); 

    DMA_Cmd(DMA2_Stream3, DISABLE);
    
    /* 加入防死等超时，防止 DMA 硬件状态异常导致任务挂起 */
    uint32_t timeout = 0xFFFF;
    while (DMA_GetCmdStatus(DMA2_Stream3) != DISABLE) {
        if((timeout--) == 0) break; 
    }
    
    DMA_ClearFlag(DMA2_Stream3, DMA_FLAG_TCIF3 | DMA_FLAG_TEIF3 | DMA_FLAG_HTIF3 | DMA_FLAG_FEIF3);

    DMA2_Stream3->M0AR = (uint32_t)color_p; 
    DMA2_Stream3->NDTR = total_bytes;        

    DMA_Cmd(DMA2_Stream3, ENABLE);
}

void LCD_Backlight_Off(void)
{
    // 直接复用已有的亮度调节接口，传入 0
    LCD_SetBrightness(0); 
}

/* ========================================================= */
/* DMA中断处理（立刻回调函数）                               */
/* ========================================================= */
void DMA2_Stream3_IRQHandler(void)
{
    if (DMA_GetITStatus(DMA2_Stream3, DMA_IT_TCIF3))
    {
        DMA_ClearITPendingBit(DMA2_Stream3, DMA_IT_TCIF3);
        
        /* 等待BSY标志超时处理 */
        volatile uint32_t timeout = 10000;
        while ((SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_BSY) == SET) && (timeout > 0))
        {
            timeout--;
        }
        
        LCD_CS(1); 

        /* 直接回调main.c中的回调函数，通知g_dma_ready置为1 */
        LCD_DMA_TC_Callback();
    }
}

/* ========================================================= */
/* 单CPU像素点绘制函数                                        */
/* ========================================================= */
void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color)
{
    LCD_CS(0);
    LCD_SetWindow(x, y, x, y);
    LCD_DC(1);
    SPI1_WriteByte(color & 0xFF);
    SPI1_WriteByte(color >> 8);
    LCD_CS(1);
}
