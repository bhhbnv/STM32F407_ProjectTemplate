#ifndef __BSP_GPS_H
#define __BSP_GPS_H

#include "stm32f4xx.h"

/* ========================================================= */
/* 硬件资源映射 (切换至 USART3: PB10=TX, PB11=RX)              */
/* ========================================================= */
#define GPS_USART               USART3
#define GPS_USART_CLK           RCC_APB1Periph_USART3 // 注意：USART3 挂载在 APB1

#define GPS_RX_PIN              GPIO_Pin_11
#define GPS_TX_PIN              GPIO_Pin_10
#define GPS_PORT                GPIOB
#define GPS_PORT_CLK            RCC_AHB1Periph_GPIOB
#define GPS_PIN_SOURCE_RX       GPIO_PinSource11
#define GPS_PIN_SOURCE_TX       GPIO_PinSource10
#define GPS_AF_USART            GPIO_AF_USART3

/* DMA 资源映射 (USART3_RX 硬件固定对应 DMA1_Stream1_Channel4) */
#define GPS_DMA_CLK             RCC_AHB1Periph_DMA1
#define GPS_DMA_STREAM          DMA1_Stream1
#define GPS_DMA_CHANNEL         DMA_Channel_4

/* 中断资源 */
#define GPS_USART_IRQn          USART3_IRQn
#define GPS_USART_IRQHandler    USART3_IRQHandler
#define GPS_IRQ_PRIO            6  // 必须在 FreeRTOS 可管理的范围 (通常>=5)

/* 缓冲区大小 */
#define GPS_RX_BUFFER_SIZE      1024

#endif /* __BSP_GPS_H */
