#include "APP.h"

/* ========================================================= */
/* 私有全局变量与 RTOS 资源                                   */
/* ========================================================= */
static uint8_t Gps_Rx_Buffer[GPS_RX_BUFFER_SIZE];
static GPS_Data_t latest_gps_data;

static SemaphoreHandle_t xGpsRxSemaphore = NULL; // 接收唤醒信号量
static SemaphoreHandle_t xGpsDataMutex = NULL;   // 结构体数据保护锁

/* ========================================================= */
/* 硬件初始化：串口 + DMA + NVIC + RTOS 资源                    */
/* ========================================================= */
static void GPS_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef GPIO_InitStruct;
    USART_InitTypeDef USART_InitStruct;
    NVIC_InitTypeDef NVIC_InitStruct;
    DMA_InitTypeDef DMA_InitStruct;

    /* 1. 创建 RTOS 资源 */
    if(xGpsRxSemaphore == NULL) xGpsRxSemaphore = xSemaphoreCreateBinary();
    if(xGpsDataMutex == NULL)   xGpsDataMutex = xSemaphoreCreateMutex();

    /* 2. 使能时钟 (注意 USART3 在 APB1，DMA 在 DMA1) */
    RCC_AHB1PeriphClockCmd(GPS_PORT_CLK | GPS_DMA_CLK, ENABLE);
    RCC_APB1PeriphClockCmd(GPS_USART_CLK, ENABLE); 
    
    /* 3. GPIO 初始化 */
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStruct.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStruct.GPIO_Pin = GPS_TX_PIN | GPS_RX_PIN; 
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPS_PORT, &GPIO_InitStruct);
    
    GPIO_PinAFConfig(GPS_PORT, GPS_PIN_SOURCE_TX, GPS_AF_USART);
    GPIO_PinAFConfig(GPS_PORT, GPS_PIN_SOURCE_RX, GPS_AF_USART);
    
    /* 4. USART 初始化 */
    USART_InitStruct.USART_BaudRate = baudrate;
    USART_InitStruct.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStruct.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_InitStruct.USART_Parity = USART_Parity_No;
    USART_InitStruct.USART_StopBits = USART_StopBits_1;
    USART_InitStruct.USART_WordLength = USART_WordLength_8b;
    USART_Init(GPS_USART, &USART_InitStruct);
    
    /* 5. DMA RX 初始化 (USART3_RX 对应 DMA1) */
    DMA_DeInit(GPS_DMA_STREAM);
    DMA_InitStruct.DMA_Channel = GPS_DMA_CHANNEL;
    DMA_InitStruct.DMA_PeripheralBaseAddr = (uint32_t)&GPS_USART->DR;
    DMA_InitStruct.DMA_Memory0BaseAddr = (uint32_t)Gps_Rx_Buffer;
    DMA_InitStruct.DMA_DIR = DMA_DIR_PeripheralToMemory;
    DMA_InitStruct.DMA_BufferSize = GPS_RX_BUFFER_SIZE;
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
    DMA_Init(GPS_DMA_STREAM, &DMA_InitStruct);
    DMA_Cmd(GPS_DMA_STREAM, ENABLE);

    /* 6. 配置串口与中断 */
    USART_DMACmd(GPS_USART, USART_DMAReq_Rx, ENABLE);
    USART_ITConfig(GPS_USART, USART_IT_IDLE, ENABLE); // 开启空闲中断
    
    NVIC_InitStruct.NVIC_IRQChannel = GPS_USART_IRQn;
    NVIC_InitStruct.NVIC_IRQChannelCmd = ENABLE;
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = GPS_IRQ_PRIO; 
    NVIC_InitStruct.NVIC_IRQChannelSubPriority = 0;
    NVIC_Init(&NVIC_InitStruct);

    USART_Cmd(GPS_USART, ENABLE);
    memset(&latest_gps_data, 0, sizeof(GPS_Data_t));
}

/* ========================================================= */
/* 私有函数：NMEA 字符串解析                                   */
/* ========================================================= */
static char* find_comma(char *str, uint8_t count) {
    char *p = str;
    while (*p) {
        if (*p == ',') {
            count--;
            if (count == 0) return p;
        }
        p++;
    }
    return NULL;
}

static bool GPS_Parse_RMC(char *buffer, GPS_Data_t *out) {
    char *frame = strstr(buffer, "$GNRMC");
    if (frame == NULL) frame = strstr(buffer, "$GPRMC");
    if (frame == NULL) return false;

    char *p;
    
    /* 1. 无条件解析时间 (保证时钟独立秒跳动) */
    p = find_comma(frame, 1);
    if (p != NULL && *(p + 1) != ',') {
        uint32_t raw_time = atol(p + 1);
        out->hour = raw_time / 10000;
        out->minute = (raw_time % 10000) / 100;
        out->second = raw_time % 100;
    }

    /* 2. 无条件解析日期 */
    p = find_comma(frame, 9);
    if (p != NULL && *(p + 1) != ',') {
        uint32_t raw_date = atol(p + 1);
        out->day   = raw_date / 10000;
        out->month = (raw_date % 10000) / 100;
        out->year  = raw_date % 100;
    }

    /* 3. 检查定位状态 (A=有效, V=无效) */
    p = find_comma(frame, 2);
    if (p != NULL) out->is_valid = (*(p + 1) == 'A');

    /* 4. 只有在定位有效时，才去解析经纬度和速度 */
    if (out->is_valid) {
        p = find_comma(frame, 3);
        if (p != NULL && *(p + 1) != ',') {
            double raw_lat = atof(p + 1);
            int deg = (int)(raw_lat / 100);
            out->latitude = deg + (raw_lat - deg * 100) / 60.0;
        }

        p = find_comma(frame, 5);
        if (p != NULL && *(p + 1) != ',') {
            double raw_lon = atof(p + 1);
            int deg = (int)(raw_lon / 100);
            out->longitude = deg + (raw_lon - deg * 100) / 60.0;
        }

        p = find_comma(frame, 7);
        if (p != NULL && *(p + 1) != ',') {
            out->speed_kmh = atof(p + 1) * 1.852f; // 转换为真实公里/小时
        }
    } else {
        out->latitude = 0;
        out->longitude = 0;
        out->speed_kmh = 0;
    }
    
    /* 5. 从同一包缓冲中无视定位状态，直接提取总卫星数 (GGA语句) */
    out->satellites = 0;
    char *gga_frame = strstr(buffer, "$GNGGA");
    if (gga_frame == NULL) gga_frame = strstr(buffer, "$GPGGA");
    if (gga_frame != NULL) {
        p = find_comma(gga_frame, 7);
        if (p != NULL && *(p + 1) != ',') {
            out->satellites = atoi(p + 1);
        }
    }

    /* 6. 核心功能升级：提取并遍历所有的 GSA 语句，深度剥离四大星系颗数 */
    out->sats_gps = 0;
    out->sats_bds = 0;
    out->sats_glo = 0;
    out->sats_gal = 0;
    
    char *p_gsa = buffer;
    while ((p_gsa = strstr(p_gsa, "GSA")) != NULL) {
        // 计算当前这行 GSA 语句中实际连上的有效卫星编号个数 (第3到第14字段)
        int sat_count = 0;
        for (int i = 3; i <= 14; i++) {
            char *p_field = find_comma(p_gsa, i);
            if (p_field != NULL && *(p_field + 1) != ',' && *(p_field + 1) != '*') {
                sat_count++;
            }
        }
        
        // 识别报文前缀判断其所属国家星系
        if (p_gsa >= buffer + 2) {
            char t1 = *(p_gsa - 2);
            char t2 = *(p_gsa - 1);
            
            if (t1 == 'G' && t2 == 'P') out->sats_gps += sat_count;      // 美国 GPS
            else if (t1 == 'B' && t2 == 'D') out->sats_bds += sat_count; // 中国 北斗
            else if (t1 == 'G' && t2 == 'L') out->sats_glo += sat_count; // 俄罗斯 GLONASS
            else if (t1 == 'G' && t2 == 'A') out->sats_gal += sat_count; // 欧盟 伽利略 Galileo
            else if (t1 == 'G' && t2 == 'N') { 
                // 如果是GN混合模式前缀，通过协议尾部的 System ID 字段进行高版本精准匹配
                char *p_sys = find_comma(p_gsa, 18);
                if (p_sys != NULL && *(p_sys + 1) != '*' && *(p_sys + 1) != ',') {
                    int sys_id = atoi(p_sys + 1);
                    if (sys_id == 1)      out->sats_gps += sat_count;
                    else if (sys_id == 2) out->sats_glo += sat_count;
                    else if (sys_id == 3) out->sats_gal += sat_count;
                    else if (sys_id == 4) out->sats_bds += sat_count;
                }
            }
        }
        p_gsa++; // 指针步进，继续向后搜索下一行 GSA 语句
    }
    
    return true; 
}

/* ========================================================= */
/* API: 阻塞等待新数据                                       */
/* ========================================================= */
static bool GPS_WaitForNewData(GPS_Data_t *out_data, uint32_t timeout_ms)
{
    if(xGpsRxSemaphore != NULL && xSemaphoreTake(xGpsRxSemaphore, pdMS_TO_TICKS(timeout_ms)) == pdTRUE)
    {
        GPS_Data_t temp_data;
        memset(&temp_data, 0, sizeof(temp_data));

        /* 此时 DMA 是关闭的，Gps_Rx_Buffer 里的数据绝对安全，执行解析 */
        bool parse_success = GPS_Parse_RMC((char *)Gps_Rx_Buffer, &temp_data);
        
        /* [核心修复] 数据已安全提取解析完毕，重新配置并开启 DMA 接收下一帧 */
        DMA_SetCurrDataCounter(GPS_DMA_STREAM, GPS_RX_BUFFER_SIZE);
        DMA_Cmd(GPS_DMA_STREAM, ENABLE);

        if(parse_success)
        {
            if(xGpsDataMutex != NULL && xSemaphoreTake(xGpsDataMutex, portMAX_DELAY) == pdTRUE) {
                latest_gps_data = temp_data;
                xSemaphoreGive(xGpsDataMutex);
            }
            if(out_data != NULL) *out_data = temp_data;
            return true;
        }
    }
    return false; 
}

/* ========================================================= */
/* API: 获取最新缓存数据                                     */
/* ========================================================= */
static void GPS_GetLatest(GPS_Data_t *out_data)
{
    if(xGpsDataMutex != NULL && xSemaphoreTake(xGpsDataMutex, portMAX_DELAY) == pdTRUE) {
        if (out_data != NULL) *out_data = latest_gps_data;
        xSemaphoreGive(xGpsDataMutex);
    }
}

/* ========================================================= */
/* 暴露对外的实例化对象                                       */
/* ========================================================= */
const GPS_Device_t GPS_Dev = {
    .Init           = GPS_Init,
    .WaitForNewData = GPS_WaitForNewData,
    .GetLatest      = GPS_GetLatest
};

/* ========================================================= */
/* 串口中断：USART3 IDLE 空闲中断，接收完一整包后释放信号量     */
/* ========================================================= */
void GPS_USART_IRQHandler(void)
{
    if(USART_GetITStatus(GPS_USART, USART_IT_IDLE) != RESET)
    {
        uint32_t temp = GPS_USART->SR;
        temp = GPS_USART->DR;
        (void)temp; 

        /* 1. 关闭 DMA，暂停接收，保护 Gps_Rx_Buffer 不被新数据覆盖 */
        DMA_Cmd(GPS_DMA_STREAM, DISABLE);
        
        /* [已修复] 删除了可能导致整个 MCU 中断瘫痪的死等 (while(DMA_GetCmdStatus...)) */

        /* 2. 清除相关标志位 */
        DMA_ClearFlag(GPS_DMA_STREAM, DMA_FLAG_TCIF1 | DMA_FLAG_HTIF1 | DMA_FLAG_TEIF1 | DMA_FLAG_DMEIF1 | DMA_FLAG_FEIF1);
        
        /* 3. 补充字符串结束符，防止越界解析 */
        uint16_t rx_len = GPS_RX_BUFFER_SIZE - DMA_GetCurrDataCounter(GPS_DMA_STREAM);
        if (rx_len < GPS_RX_BUFFER_SIZE) {
            Gps_Rx_Buffer[rx_len] = '\0'; 
        } else {
            Gps_Rx_Buffer[GPS_RX_BUFFER_SIZE - 1] = '\0';
        }
        
        /* 4. 释放信号量，唤醒等待接收的任务 */
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        if (xGpsRxSemaphore != NULL) {
            xSemaphoreGiveFromISR(xGpsRxSemaphore, &xHigherPriorityTaskWoken);
        }

        /* [已修复] 删除了在这里重新开启 DMA 的逻辑，移至任务中安全开启 */
        
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
    
    if(USART_GetFlagStatus(GPS_USART, USART_FLAG_ORE) != RESET)
    {
        uint32_t temp = GPS_USART->SR;
        temp = GPS_USART->DR;
        (void)temp;
    }
}
