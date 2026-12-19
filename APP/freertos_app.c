#include "APP.h"

/*
 * 定义一个互斥锁 (Mutex) 句柄。
 * 【核心作用】：LVGL 原生 API 不是线程安全的！
 * 如果在多个任务中需要更新屏幕数据，必须在调用前后加锁。
 */
SemaphoreHandle_t xGuiMutex = NULL;

/* ========================================================= */
/* 全局变量：多任务共享数据与状态通行证                        */
/* ========================================================= */
volatile float g_env_temp = 0.0f;
volatile float g_env_humi = 0.0f;
volatile float g_env_soil[3] = {0.0f, 0.0f, 0.0f}; /* 土壤湿度1~3 */
volatile uint8_t g_env_human = 0;                  /* bit0 = SR501-1, bit1 = SR501-2 */

/* 🌟 核心防线：全局电源状态与UI就绪标志位 */
extern volatile uint8_t lcd_state; // 引用 app.c 中已经定义好的变量
volatile uint8_t ui_ready = 0;     // 这个是 freertos_app.c 专属的，保留定义

extern lv_ui guider_ui;

/* ========================================================= */
/* 1. UI 刷新任务（包含低功耗断流控制）                        */
/* ========================================================= */
static void vTaskUI(void *pvParameters)
{
    /* --- 第一阶段：UI 界面初始化 --- */
    if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
    {
        setup_ui(&guider_ui); 
        
        ui_ready = 1; // 🌟 界面初始化圆满完成，对其他数据任务开放操作权
        
        xSemaphoreGive(xGuiMutex);
    }
    
    /* --- 第二阶段：LVGL 核心心跳循环 --- */
    while(1)
    {
        /* 🌟 亮屏状态下才允许运转核心引擎，息屏时直接断流，不读触摸屏、不卡互斥锁 */
        if (lcd_state == 1)
        {
            if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
            {
                lv_timer_handler();
                xSemaphoreGive(xGuiMutex);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10)); 
    }
}

/* ========================================================= */
/* 2. 纯净版：按键控制任务（移除UART接收，完美融入低功耗连招）   */
/* ========================================================= */
static void vTaskKey(void *pvParameters)
{  
    while(1)
    {
        uint8_t key_val = KEY.Scan();
        if (key_val != 0) 
        {
            switch (key_val) {
                case 1: LED.Toggle(LED1); break;
                case 2: LED.Toggle(LED2); break;
                case 3: LED.Toggle(LED3); break;
                case 4: LED.Toggle(LED4); break;
                
                case 5: 
                    lcd_state = !lcd_state; // 翻转唯一的全局状态
                    
                    if (lcd_state == 1) 
                    {
                        uint16_t mem_brightness = 500; // 设定防错默认
                        // 跨任务访问控件，安全抢锁
                        if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
                        {
                            mem_brightness = (uint16_t)lv_slider_get_value(guider_ui.screen_slider_1);
                            xSemaphoreGive(xGuiMutex); 
                        }
                        FT6336_WakeUp();                  // 1. 优先恢复触摸屏引脚状态和中断
                        LCD_SetBrightness(mem_brightness);// 2. 写入记忆占空比（硬件自动输出低电平点亮背光）
                    }
                    else 
                    {
                        FT6336_Close();       // 1. 将触摸芯片送入休眠，引脚切为模拟输入彻底防漏电                            
                        LCD_Backlight_Off(); // 2. 写入0占空比（硬件自动输出100%高电平实现彻底熄灭）
                    }
                    break;
                    
                default: break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20)); // 按键扫描20ms一次，灵敏且不空转浪费算力
    }
}

/* ========================================================= */
/* 3. 传感器任务（加入空指针防护与息屏保护）                    */
/* ========================================================= */
static void vTaskSensor(void *pvParameters)
{

    float temp, humi;
    uint16_t soil[3];
    uint8_t human;

    char str_temp[16];
    char str_humi[16];
    char str_soil1[16];
    char str_soil2[16];
    char str_soil3[16];
    char str_human1[16];
    char str_human2[16];

    while(1)
    {
        soil[0] = SOIL_Struct.GetPercent(0);
        soil[1] = SOIL_Struct.GetPercent(1);
        soil[2] = SOIL_Struct.GetPercent(2);
        human = HumanIR_Struct.Get(0) | (HumanIR_Struct.Get(1) << 1);

        /* 土壤湿度与人体红外不依赖 DHT11，每轮都更新 */
        g_env_soil[0] = soil[0];
        g_env_soil[1] = soil[1];
        g_env_soil[2] = soil[2];
        g_env_human = human;

        snprintf(str_soil1, sizeof(str_soil1), "%d", soil[0]);
        snprintf(str_soil2, sizeof(str_soil2), "土壤2: %d", soil[1]);
        snprintf(str_soil3, sizeof(str_soil3), "土壤3: %d", soil[2]);
        snprintf(str_human1, sizeof(str_human1), "人体1: %d", (human & 0x01));
        snprintf(str_human2, sizeof(str_human2), "人体2: %d", ((human >> 1) & 0x01));

        if (ui_ready == 1 && lcd_state == 1)
        {
            if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
            {
                lv_label_set_text(guider_ui.screen_label_light, str_soil1);
                lv_label_set_text(guider_ui.screen_label_lat, str_soil2);
                lv_label_set_text(guider_ui.screen_label_lon, str_soil3);
                lv_label_set_text(guider_ui.screen_label_speed, str_human1);
                lv_label_set_text(guider_ui.screen_label_date, str_human2);
                xSemaphoreGive(xGuiMutex);
            }
        }

        if(DHT11_Struct.Data(&temp, &humi) == 1)
        {
            g_env_temp = temp;
            g_env_humi = humi;

            int t_int = (int)temp;
            int t_dec = (int)((temp - t_int) * 10);
            if(t_dec < 0) t_dec = -t_dec;

            int h_int = (int)humi;
            int h_dec = (int)((humi - h_int) * 10);
            if(h_dec < 0) h_dec = -h_dec;

            snprintf(str_temp, sizeof(str_temp), "%d.%d C", t_int, t_dec);
            snprintf(str_humi, sizeof(str_humi), "%d.%d%%", h_int, h_dec);

            /* 🌟 双重保护：只有UI完全建好，且屏幕亮着时，才执行抢锁和刷屏 */
            if (ui_ready == 1 && lcd_state == 1)
            {
                if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
                {
                    lv_label_set_text(guider_ui.screen_label_temp, str_temp);
                    lv_label_set_text(guider_ui.screen_label_humi, str_humi);
                    xSemaphoreGive(xGuiMutex);
                }
            }
        }
#if DHT11_DEBUG
        else
        {
            /* 失败诊断：约每 2s 打一行到 UART1(115200)，原因码见 BSP_dht11.h */
            static TickType_t s_last_dht_diag = 0;
            TickType_t now_tick = xTaskGetTickCount();
            if(g_dht11_err != 0 && (now_tick - s_last_dht_diag) >= pdMS_TO_TICKS(2000))
            {
                s_last_dht_diag = now_tick;
                UART.Printf("[DHT11] err=%d raw=%02X %02X %02X %02X %02X\r\n",
                            (int)g_dht11_err,
                            g_dht11_raw[0], g_dht11_raw[1], g_dht11_raw[2],
                            g_dht11_raw[3], g_dht11_raw[4]);
            }
        }
#endif
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

/* ========================================================= */
/* 4. GPS任务（同样加入空指针防护与息屏保护）                    */
/* ========================================================= */
static void vTaskGPS(void *pvParameters)
{
    GPS_Data_t gps_data;
    
    char str_date[32], str_time[32];
    char str_gps[32], str_bds[32], str_glo[32], str_gal[32], str_sats[32];
    char str_lat[32], str_lon[32], str_speed[32];

    while(1)
    {
        if (GPS_Dev.WaitForNewData(&gps_data, 1500) == true)
        {
            uint8_t bjt_hour = (gps_data.hour + 8) % 24; 
            
            if (gps_data.year > 0) {
                snprintf(str_date, sizeof(str_date), "日期: 20%02d-%02d-%02d ", gps_data.year, gps_data.month, gps_data.day);
            } else {
                snprintf(str_date, sizeof(str_date), "日期: 同步星历中... ");
            }
            snprintf(str_time, sizeof(str_time), "时间: %02d:%02d:%02d ", bjt_hour, gps_data.minute, gps_data.second);

            snprintf(str_gps, sizeof(str_gps), "美国 GPS: %d 颗 ", gps_data.sats_gps);
            snprintf(str_bds, sizeof(str_bds), "中国 北斗: %d 颗 ", gps_data.sats_bds);
            snprintf(str_glo, sizeof(str_glo), "俄罗斯 GLO: %d 颗 ", gps_data.sats_glo);
            snprintf(str_gal, sizeof(str_gal), "欧盟 伽利略: %d 颗 ", gps_data.sats_gal);
            snprintf(str_sats, sizeof(str_sats), "总计卫星数: %d 颗 ", gps_data.satellites);

            if (gps_data.is_valid) {
                int lat_int = (int)gps_data.latitude;
                int lat_dec = (int)((gps_data.latitude - lat_int) * 1000000.0f);
                if(lat_dec < 0) lat_dec = -lat_dec;
                
                int lon_int = (int)gps_data.longitude;
                int lon_dec = (int)((gps_data.longitude - lon_int) * 1000000.0f);
                if(lon_dec < 0) lon_dec = -lon_dec;
                
                int spd_int = (int)gps_data.speed_kmh;
                int spd_dec = (int)((gps_data.speed_kmh - spd_int) * 10.0f);
                if(spd_dec < 0) spd_dec = -spd_dec;

                snprintf(str_lat, sizeof(str_lat), "纬度: %d.%06d N ", lat_int, lat_dec);
                snprintf(str_lon, sizeof(str_lon), "经度: %d.%06d E ", lon_int, lon_dec);
                snprintf(str_speed, sizeof(str_speed), "地面速率: %d.%d km/h ", spd_int, spd_dec);
            } else {
                snprintf(str_lat, sizeof(str_lat), "纬度: 搜索卫星中... ");
                snprintf(str_lon, sizeof(str_lon), "经度: 搜索卫星中... ");
                snprintf(str_speed, sizeof(str_speed), "地面速率: 0.0 km/h ");
            }

            /* 🌟 双重保护：只有UI建好且亮屏时才刷屏，息屏不占用锁 */
            if (ui_ready == 1 && lcd_state == 1)
            {
                if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
                {
                    /* 注：lat/lon/speed/date 四个标签已改为显示土壤2/土壤3/人体1/人体2，GPS 不再写这四项 */
                    lv_label_set_text(guider_ui.screen_label_time, str_time);

                    lv_label_set_text(guider_ui.screen_label_gps, str_gps);
                    lv_label_set_text(guider_ui.screen_label_bds, str_bds);
                    lv_label_set_text(guider_ui.screen_label_glo, str_glo);
                    lv_label_set_text(guider_ui.screen_label_gal, str_gal);
                    lv_label_set_text(guider_ui.screen_label_sats, str_sats);

                    xSemaphoreGive(xGuiMutex);
                }
            }
        }
        else
        {
            //UART.Printf("[GPS] Hardware offline or signal timeout...\r\n");
            
            if (ui_ready == 1 && lcd_state == 1) {
                if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE) {
                    lv_label_set_text(guider_ui.screen_label_time, "状态: 模块无响应 ");
                    xSemaphoreGive(xGuiMutex);
                }
            }
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

/* ========================================================= */
/* 5. WiFi任务：STM32 <-> ESP32 网关串口帧协议                  */
/*    UART5 上跑《新大陆云平台网关接入需求文档》7.1 的二进制帧：  */
/*    0xAA 0x55 | ver | type | seq | len | JSON载荷 | CRC16       */
/* ========================================================= */
static void vTaskWifiFrameCallback(uint8_t type, uint16_t seq,
                                   const uint8_t *payload, uint16_t len)
{
    /* 任何有效帧都算链路保活；异常帧(0xFF)不算 */
    if (type != WIFI_MSG_INVALID) Uplink_NotifyRx();
    Downlink_OnFrame(type, seq, payload, len);
}

static void vTaskWifi(void *pvParameters)
{
    /* WIFI.Receive 一次最多拷贝 BSP_wifi 的 RX_BUFFER_SIZE(256) 字节，缓冲必须够大 */
    static uint8_t rx_buf[256];
    TickType_t xLastDebugTime = xTaskGetTickCount();

    WifiUart_Init();
    Uplink_Init();
    Downlink_Init();

    while(1)
    {
        uint16_t len = WIFI.Receive(rx_buf, 10);
        if(len > 0)
        {
            WifiUart_Feed(rx_buf, len, vTaskWifiFrameCallback);
        }

        Downlink_Process();   /* duration_ms 定时复位 */
        Uplink_Process();     /* 周期上报 / 变化上报 / 心跳 / 链路超时 */

        /* 屏幕显示 ESP32 连接状态：未连接 / 连接正常 / 连接断开（仅状态变化时刷屏） */
        {
            static uint8_t s_esp_shown_state = 0xFF;
            uint8_t link_state = Uplink_GetLinkState();
            if(link_state != s_esp_shown_state && ui_ready == 1 && lcd_state == 1)
            {
                const char *txt = (link_state == 1) ? "ESP32: 连接正常" :
                                  (link_state == 2) ? "ESP32: 连接断开" : "ESP32: 未连接";
                if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
                {
                    lv_label_set_text(guider_ui.screen_label_esp, txt);
                    xSemaphoreGive(xGuiMutex);
                    s_esp_shown_state = link_state;
                }
            }
        }

        /* UART1 调试口：人体红外 + 三路土壤原始 ADC（标定用，改 SOIL_CAL_DRY/WET 时看这里） */
        if( (xTaskGetTickCount() - xLastDebugTime) >= pdMS_TO_TICKS(1000) )
        {
            xLastDebugTime = xTaskGetTickCount();
            UART.Printf("Human:%d SoilRaw:%u,%u,%u\r\n", (uint8_t)g_env_human,
                        SOIL_Struct.GetRaw(0), SOIL_Struct.GetRaw(1), SOIL_Struct.GetRaw(2));
        }
    }
}

/* ========================================================= */
/* 核心初始化入口                                             */
/* ========================================================= */
void FreeRTOS_App_Init(void)
{
    xGuiMutex = xSemaphoreCreateMutex();
    
    if (xGuiMutex != NULL)
    {
        xTaskCreate(vTaskUI,     "UI_Task",     1024, NULL, 3, NULL); 
        xTaskCreate(vTaskKey,    "Key_Task",    256,  NULL, 4, NULL); 
        xTaskCreate(vTaskSensor, "Sensor_Task", 512,  NULL, 4, NULL); 
        xTaskCreate(vTaskGPS,    "GPS_Task",    1024, NULL, 4, NULL); 
        xTaskCreate(vTaskWifi,   "Wifi_Task",   512,  NULL, 4, NULL); 
    }
    
    vTaskStartScheduler();
}
