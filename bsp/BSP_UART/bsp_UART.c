#include "bsp_UART.h"
#include "app_UART.h"
#include <stdio.h>
#include <stdarg.h>

/* 包含FreeRTOS头文件 */
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define RX_BUFFER_SIZE 256
#define TX_BUFFER_SIZE 256

uint8_t Rx_Buffer[RX_BUFFER_SIZE]; 
volatile uint16_t Rx_Length = 0;   

static uint8_t DMA_TX_Buffer[TX_BUFFER_SIZE]; 

/* FreeRTOS专用系统资源和外部中断回调（在bsp中） */
static SemaphoreHandle_t xUartRxSemaphore = NULL; // 用于接收唤醒
static SemaphoreHandle_t xUartTxSemaphore = NULL; // 等待DMA发送完成
static SemaphoreHandle_t xUartTxMutex = NULL;     // 防止Printf多个任务冲突

/* ========================================================= */
/* 初始化                                                    */
/* ========================================================= */
static void UART_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef GPIO_InitStruct;
    USART_InitTypeDef USART_InitStruct;
    NVIC_InitTypeDef NVIC_InitStruct;
    DMA_InitTypeDef DMA_InitStruct;

    /* 1. 创建RTOS资源 */
    if(xUartRxSemaphore == NULL) xUartRxSemaphore = xSemaphoreCreateBinary();
    if(xUartTxSemaphore == NULL) xUartTxSemaphore = xSemaphoreCreateBinary();
    if(xUartTxMutex == NULL) xUartTxMutex = xSemaphoreCreateMutex();

    /* 时钟和GPIO初始化 */
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA | RCC_AHB1Periph_DMA2, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
    
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStruct.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStruct.GPIO_Pin = UART_TX_PIN | UART_RX_PIN; 
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(UART_PORT, &GPIO_InitStruct);
    
    GPIO_PinAFConfig(UART_PORT, GPIO_PinSource9, GPIO_AF_USART1);
    GPIO_PinAFConfig(UART_PORT, GPIO_PinSource10, GPIO_AF_USART1);
    
    /* USART初始化 */
    USART_InitStruct.USART_BaudRate = baudrate;
    USART_InitStruct.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStruct.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_InitStruct.USART_Parity = USART_Parity_No;
    USART_InitStruct.USART_StopBits = USART_StopBits_1;
    USART_InitStruct.USART_WordLength = USART_WordLength_8b;
    USART_Init(USART1, &USART_InitStruct);
    
    /* DMA RX初始化 */
    DMA_DeInit(DMA2_Stream2);
    DMA_InitStruct.DMA_Channel = DMA_Channel_4;
    DMA_InitStruct.DMA_PeripheralBaseAddr = (uint32_t)&USART1->DR;
    DMA_InitStruct.DMA_Memory0BaseAddr = (uint32_t)Rx_Buffer;
    DMA_InitStruct.DMA_DIR = DMA_DIR_PeripheralToMemory;
    DMA_InitStruct.DMA_BufferSize = RX_BUFFER_SIZE;
    DMA_InitStruct.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    DMA_InitStruct.DMA_MemoryInc = DMA_MemoryInc_Enable;
    DMA_InitStruct.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
    DMA_InitStruct.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte;
    DMA_InitStruct.DMA_Mode = DMA_Mode_Normal; 
    DMA_InitStruct.DMA_Priority = DMA_Priority_High;
    DMA_InitStruct.DMA_FIFOMode = DMA_FIFOMode_Disable;
    DMA_InitStruct.DMA_FIFOThreshold = DMA_FIFOThreshold_1QuarterFull;
    DMA_InitStruct.DMA_MemoryBurst = DMA_MemoryBurst_Single;
    DMA_InitStruct.DMA_PeripheralBurst = DMA_PeripheralBurst_Single;
    DMA_Init(DMA2_Stream2, &DMA_InitStruct);
    DMA_Cmd(DMA2_Stream2, ENABLE);

    /* DMA TX初始化 */
    DMA_DeInit(DMA2_Stream7);
    DMA_InitStruct.DMA_Channel = DMA_Channel_4;
    DMA_InitStruct.DMA_PeripheralBaseAddr = (uint32_t)&USART1->DR;
    DMA_InitStruct.DMA_Memory0BaseAddr = (uint32_t)NULL; 
    DMA_InitStruct.DMA_DIR = DMA_DIR_MemoryToPeripheral;
    DMA_InitStruct.DMA_BufferSize = 0; 
    DMA_Init(DMA2_Stream7, &DMA_InitStruct);

    /* 开启DMA TX完成中断（TC） */
    DMA_ITConfig(DMA2_Stream7, DMA_IT_TC, ENABLE);
    NVIC_InitStruct.NVIC_IRQChannel = DMA2_Stream7_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = 6; // 必须在FreeRTOS可管理范围（5~15）
    NVIC_InitStruct.NVIC_IRQChannelSubPriority = 0;
    NVIC_Init(&NVIC_InitStruct);

    USART_DMACmd(USART1, USART_DMAReq_Rx | USART_DMAReq_Tx, ENABLE);
    USART_ITConfig(USART1, USART_IT_IDLE, ENABLE);
    
    NVIC_InitStruct.NVIC_IRQChannel = USART1_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = 6; // 必须在FreeRTOS可管理范围
    NVIC_Init(&NVIC_InitStruct);

    USART_Cmd(USART1, ENABLE);
}

/* ========================================================= */
/* 串口空闲中断：停止接收并通知RTOS任务提取数据               */
/* ========================================================= */
void USART1_IRQHandler(void)
{
    if(USART_GetITStatus(USART1, USART_IT_IDLE) != RESET)
    {
        uint32_t temp = USART1->SR;
        temp = USART1->DR;
        (void)temp; 

        /* 1. 关闭 DMA，暂停接收，保护 Rx_Buffer 不被新数据覆盖 */
        DMA_Cmd(DMA2_Stream2, DISABLE);
        
        /* 2. 清除相关标志位，防止下次开启时误触发 */
        DMA_ClearFlag(DMA2_Stream2, DMA_FLAG_TCIF2 | DMA_FLAG_HTIF2);

        /* 3. 计算本次接收到的数据长度 */
        Rx_Length = RX_BUFFER_SIZE - DMA_GetCurrDataCounter(DMA2_Stream2);
        
        /* 4. 释放信号量，唤醒等待接收的任务 */
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        if (xUartRxSemaphore != NULL) {
            xSemaphoreGiveFromISR(xUartRxSemaphore, &xHigherPriorityTaskWoken);
        }

        /* ⚠️ 注意：这里不再重新开启 DMA！等待任务把数据安全取走后再开 */
        
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

/* ========================================================= */
/* DMA发送完成中断：释放CPU控制权，硬件完成直接通知             */
/* ========================================================= */
void DMA2_Stream7_IRQHandler(void)
{
    if(DMA_GetITStatus(DMA2_Stream7, DMA_IT_TCIF7) != RESET)
    {
        DMA_ClearITPendingBit(DMA2_Stream7, DMA_IT_TCIF7);
        DMA_Cmd(DMA2_Stream7, DISABLE); // 关闭DMA

        /* 释放信号量，通知发送任务完成 */
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        if(xUartTxSemaphore != NULL) {
            xSemaphoreGiveFromISR(xUartTxSemaphore, &xHigherPriorityTaskWoken);
        }
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

/* ========================================================= */
/* 接收API：支持超时等待，接收后重新启动DMA                   */
/* ========================================================= */
static uint16_t UART_ReceiveData(uint8_t *out_buffer, uint32_t timeout_ms)
{
    uint16_t len = 0;
    
    /* 等待中断释放信号量 */
    if(xUartRxSemaphore != NULL && xSemaphoreTake(xUartRxSemaphore, pdMS_TO_TICKS(timeout_ms)) == pdTRUE)
    {
        /* 此时 DMA 是关闭的，Rx_Buffer 里的数据绝对安全，不会被串口新数据覆盖 */
        len = Rx_Length;
        for (uint16_t i = 0; i < len; i++) {
            out_buffer[i] = Rx_Buffer[i];
        }
        Rx_Length = 0;

        /* 数据已安全转移，重新配置并开启 DMA，准备接收下一帧 */
        DMA_SetCurrDataCounter(DMA2_Stream2, RX_BUFFER_SIZE);
        DMA_Cmd(DMA2_Stream2, ENABLE);
    }
    return len; 
}

/* ========================================================= */
/* 发送API：DMA+信号量等待机制，不阻塞CPU                     */
/* ========================================================= */
static void UART_Transmit_DMA(uint8_t *data, uint16_t len)
{
    /* 1. 确保DMA关闭状态 */
    DMA_Cmd(DMA2_Stream7, DISABLE);

    /* 2. 清除之前的标志位和中断 */
    DMA_ClearITPendingBit(DMA2_Stream7, DMA_IT_TCIF7);
    DMA_ClearFlag(DMA2_Stream7, DMA_FLAG_TCIF7 | DMA_FLAG_HTIF7 | DMA_FLAG_TEIF7 | DMA_FLAG_DMEIF7 | DMA_FLAG_FEIF7);
    
    /* 3. 设置目标地址和长度，启动硬件 */
    DMA2_Stream7->M0AR = (uint32_t)data;         
    DMA_SetCurrDataCounter(DMA2_Stream7, len);   
    DMA_Cmd(DMA2_Stream7, ENABLE); 

    /* 4. 阻塞任务，让出CPU控制权，直到硬件触发DMA完成中断释放信号量 */
    if(xUartTxSemaphore != NULL)
    {
        xSemaphoreTake(xUartTxSemaphore, portMAX_DELAY);
    }
}

/* ========================================================= */
/* 格式化打印API：自带互斥锁保护，支持多任务调用               */
/* ========================================================= */
static void UART_Printf_DMA(const char *format, ...)
{
    /* 互斥锁：防止任务A拼字符串，任务B同时也printf冲掉 */
    if(xUartTxMutex != NULL && xSemaphoreTake(xUartTxMutex, portMAX_DELAY) == pdTRUE)
    {
        va_list args;
        va_start(args, format);
        int len = vsnprintf((char*)DMA_TX_Buffer, TX_BUFFER_SIZE, format, args);
        va_end(args);

        if(len > TX_BUFFER_SIZE - 1) len = TX_BUFFER_SIZE - 1;

        if(len > 0) {
            UART_Transmit_DMA(DMA_TX_Buffer, len);
        }
        
        xSemaphoreGive(xUartTxMutex); /* 释放锁 */
    }
}

/* ========================================================= */
/* 接口结构体映射                                            */
/* ========================================================= */
const UART_TypeDef UART = {
    .Init        = UART_Init,
    .Receive     = UART_ReceiveData,
    .TransmitDMA = UART_Transmit_DMA,
    .Printf      = UART_Printf_DMA
};
