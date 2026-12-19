#ifndef __APP_WIFI_H
#define __APP_WIFI_H

#include "stm32f4xx.h"
#include <stdint.h>

typedef void     (*WIFI_InitFunc)(uint32_t baudrate);
/* 阻塞等待 timeout_ms，没有数据超时自动让出 CPU */
typedef uint16_t (*WIFI_RecvFunc)(uint8_t *out_buffer, uint32_t timeout_ms); 
typedef void     (*WIFI_TransmitDMAFunc)(uint8_t *data, uint16_t len);   
typedef void     (*WIFI_PrintfFunc)(const char *format, ...);            

typedef struct
{
    WIFI_InitFunc           Init;           
    WIFI_RecvFunc           Receive;        
    WIFI_TransmitDMAFunc    TransmitDMA;    
    WIFI_PrintfFunc         Printf;         
} WIFI_TypeDef;

extern const WIFI_TypeDef WIFI;

#endif
