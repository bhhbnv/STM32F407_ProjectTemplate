#ifndef __APP_UART_H
#define __APP_UART_H

#include "stm32f4xx.h"
#include <stdint.h>

typedef void     (*UART_InitFunc)(uint32_t baudrate);
/* 阻塞等待 timeout_ms，没有数据超时自动让出 CPU */
typedef uint16_t (*UART_RecvFunc)(uint8_t *out_buffer, uint32_t timeout_ms); 
typedef void     (*UART_TransmitDMAFunc)(uint8_t *data, uint16_t len);   
typedef void     (*UART_PrintfFunc)(const char *format, ...);            

typedef struct
{
    UART_InitFunc           Init;           
    UART_RecvFunc           Receive;        
    UART_TransmitDMAFunc    TransmitDMA;    
    UART_PrintfFunc         Printf;         
} UART_TypeDef;

extern const UART_TypeDef UART;

#endif
