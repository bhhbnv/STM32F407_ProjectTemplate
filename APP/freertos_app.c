#include "APP.h"

/*
 * freertos_app.c —— FreeRTOS 应用任务与共享状态
 *
 * 任务（在 FreeRTOS_App_Init 中创建）：
 *   vTaskUI     优先级 3  界面初始化；亮屏时循环调用 lv_timer_handler()
 *   vTaskKey    优先级 4  按键扫描：KEY1~4 翻转 LED1~4，KEY5 切换亮屏/息屏
 *   vTaskSensor 优先级 4  每 20ms 读土壤湿度、人体红外并刷新屏幕；DHT11 成功才更新温湿度
 *   vTaskGPS    优先级 4  解析 GPS 数据并刷新时间 / 卫星数量标签
 *   vTaskWifi   优先级 4  UART5 帧协议收发（上行 0x01~0x04，下行 0x81~0x84）
 *
 * 共享状态与约束：
 *   g_env_temp / g_env_humi / g_env_soil[3] / g_env_human
 *                  传感器快照，由 vTaskSensor 写、app_uplink 读（用于组帧上报）
 *   xGuiMutex      LVGL 不是线程安全的：任何任务写控件前都必须持锁（统一调用 ui_set_label）
 *   ui_ready       setup_ui() 完成后置 1，此前禁止写控件
 *   lcd_state      1=亮屏（默认） 0=息屏；息屏时停止 LVGL 刷新且不占用 UI 锁
 */

SemaphoreHandle_t xGuiMutex = NULL;

/* ========================================================= */
/* 全局变量：多任务共享数据                                    */
/* ========================================================= */
volatile float g_env_temp = 0.0f;
volatile float g_env_humi = 0.0f;
volatile float g_env_soil[3] = {0.0f, 0.0f, 0.0f}; /* 土壤湿度1~3（0~100%） */
volatile uint8_t g_env_human = 0;                  /* 人体红外位图：bit0=SR501-1 bit1=SR501-2 */

extern volatile uint8_t lcd_state;  /* 定义在 APP.c，由 KEY5 切换亮/息屏 */
volatile uint8_t ui_ready = 0;      /* 界面是否已初始化完成 */

extern lv_ui guider_ui;

/* ========================================================= */
/* 通用辅助函数                                               */
/* ========================================================= */

/* 线程安全地刷新一个 LVGL 标签：UI 未就绪或息屏时跳过。
 * 文本没变时不调用 lv_label_set_text（LVGL 8.2 每次调用都会 free + alloc 重设文本并整块
 * 重绘；vTaskSensor 每 20ms 刷 5 个标签，正文基本不变，重复调用既费 CPU 又造成 LVGL 堆
 * 持续抖动），只在内容变化时才真正写入。
 * 返回 1 表示已写入（或内容本来就一致），0 表示本次未写（UI 未就绪/息屏）。 */
static uint8_t ui_set_label(lv_obj_t *label, const char *text)
{
    if (ui_ready != 1 || lcd_state != 1) return 0;
    if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) != pdTRUE) return 0;
    const char *cur = lv_label_get_text(label);
    if (cur == NULL || strcmp(cur, text) != 0)
    {
        lv_label_set_text(label, text);
    }
    xSemaphoreGive(xGuiMutex);
    return 1;
}

/* 把浮点数拆成整数位和 1 位小数（ARMCC 的 printf 不支持 %f，统一手动格式化） */
static void split_tenth(float v, int *int_part, int *dec_part)
{
    int v10 = (int)(v * 10.0f);
    *int_part = v10 / 10;
    *dec_part = v10 % 10;
    if (*dec_part < 0) *dec_part = -*dec_part;
}

/* 线程安全地设置开关的选中状态（程序改状态不会触发 LVGL 的 VALUE_CHANGED 事件） */
static uint8_t ui_set_switch(lv_obj_t *sw, uint8_t on)
{
    if (ui_ready != 1 || lcd_state != 1) return 0;
    if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) != pdTRUE) return 0;
    if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    else    lv_obj_clear_state(sw, LV_STATE_CHECKED);
    xSemaphoreGive(xGuiMutex);
    return 1;
}

/* ========================================================= */
/* 1. UI 任务：界面初始化 + LVGL 心跳循环                      */
/* ========================================================= */
static void vTaskUI(void *pvParameters)
{
    /* 初始化界面；完成后置 ui_ready=1，其他任务才允许写控件 */
    if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
    {
        setup_ui(&guider_ui);
        ui_ready = 1;
        xSemaphoreGive(xGuiMutex);
    }

    while(1)
    {
        /* 仅亮屏时运行 LVGL；息屏时跳过，不读触摸屏也不占用 UI 锁 */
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
/* 2. 按键任务：KEY1~4 翻转 LED1~4，KEY5 切换亮/息屏            */
/*    按键不控制继电器（继电器由屏幕开关与 UART5 下行命令控制）   */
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
                    lcd_state = !lcd_state;     /* 翻转屏幕电源状态 */

                    if (lcd_state == 1)
                    {
                        /* 亮屏：恢复触摸屏，背光亮度取滑块当前值（读控件需持锁） */
                        uint16_t mem_brightness = 500;
                        if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) == pdTRUE)
                        {
                            mem_brightness = (uint16_t)lv_slider_get_value(guider_ui.screen_slider_1);
                            xSemaphoreGive(xGuiMutex);
                        }
                        FT6336_WakeUp();
                        LCD_SetBrightness(mem_brightness);
                    }
                    else
                    {
                        /* 息屏：触摸芯片休眠、引脚切模拟输入防漏电，背光占空比写 0 */
                        FT6336_Close();
                        LCD_Backlight_Off();
                    }
                    break;

                default: break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20)); /* 每 20ms 扫描一次按键 */
    }
}

/* ========================================================= */
/* 3. 传感器任务：土壤湿度、人体红外、DHT11                    */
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

        ui_set_label(guider_ui.screen_label_light, str_soil1);
        ui_set_label(guider_ui.screen_label_lat, str_soil2);
        ui_set_label(guider_ui.screen_label_lon, str_soil3);
        ui_set_label(guider_ui.screen_label_speed, str_human1);
        ui_set_label(guider_ui.screen_label_date, str_human2);

        if(DHT11_Struct.Data(&temp, &humi) == 1)
        {
            g_env_temp = temp;
            g_env_humi = humi;

            int t_int, t_dec, h_int, h_dec;
            split_tenth(temp, &t_int, &t_dec);
            split_tenth(humi, &h_int, &h_dec);

            snprintf(str_temp, sizeof(str_temp), "%d.%d C", t_int, t_dec);
            snprintf(str_humi, sizeof(str_humi), "%d.%d%%", h_int, h_dec);

            ui_set_label(guider_ui.screen_label_temp, str_temp);
            ui_set_label(guider_ui.screen_label_humi, str_humi);
        }
#if DHT11_DEBUG
        else
        {
            /* 失败诊断：约每 2s 经 UART1(115200) 打印原因码，码值见 BSP_dht11.h */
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
/* 4. GPS 任务：刷新时间与卫星数量标签                        */
/*    中部 4 个标签（lat/lon/speed/date）已改作土壤2/3、人体1/2，*/
/*    GPS 只写时间与卫星数量                                   */
/* ========================================================= */
static void vTaskGPS(void *pvParameters)
{
    GPS_Data_t gps_data;

    char str_time[32];
    char str_gps[32], str_bds[32], str_glo[32], str_gal[32], str_sats[32];

    while(1)
    {
        if (GPS_Dev.WaitForNewData(&gps_data, 1500) == true)
        {
            uint8_t bjt_hour = (gps_data.hour + 8) % 24;

            snprintf(str_time, sizeof(str_time), "时间: %02d:%02d:%02d ", bjt_hour, gps_data.minute, gps_data.second);

            snprintf(str_gps, sizeof(str_gps), "美国 GPS: %d 颗 ", gps_data.sats_gps);
            snprintf(str_bds, sizeof(str_bds), "中国 北斗: %d 颗 ", gps_data.sats_bds);
            snprintf(str_glo, sizeof(str_glo), "俄罗斯 GLO: %d 颗 ", gps_data.sats_glo);
            snprintf(str_gal, sizeof(str_gal), "欧盟 伽利略: %d 颗 ", gps_data.sats_gal);
            snprintf(str_sats, sizeof(str_sats), "总计卫星数: %d 颗 ", gps_data.satellites);

            ui_set_label(guider_ui.screen_label_time, str_time);
            ui_set_label(guider_ui.screen_label_gps, str_gps);
            ui_set_label(guider_ui.screen_label_bds, str_bds);
            ui_set_label(guider_ui.screen_label_glo, str_glo);
            ui_set_label(guider_ui.screen_label_gal, str_gal);
            ui_set_label(guider_ui.screen_label_sats, str_sats);
        }
        else
        {
            /* 1.5s 内没有收到有效 GPS 数据：提示模块无响应 */
            ui_set_label(guider_ui.screen_label_time, "状态: 模块无响应 ");
            vTaskDelay(pdMS_TO_TICKS(1000));
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

/* ========================================================= */
/* 5. WiFi/网关任务：STM32 <-> ESP32 串口帧协议（UART5）        */
/*    帧格式见 bsp_wifi_uart.h：AA 55 | ver | type | seq | len | */
/*    JSON 载荷 | CRC16/MODBUS（《新大陆云平台网关接入需求文档》7.1） */
/* ========================================================= */
static void vTaskWifiFrameCallback(uint8_t type, uint16_t seq,
                                   const uint8_t *payload, uint16_t len)
{
    /* 任何有效帧都算链路保活；异常帧(0xFF)不算 */
    if (type != WIFI_MSG_INVALID) Uplink_NotifyRx();
    Downlink_OnFrame(type, seq, payload, len);
}

/* 按 Uplink_GetLinkState() 刷新屏幕上的 ESP32 连接状态（仅状态变化时写屏；
 * 息屏时保持待更新，亮屏后下一次轮询自动补上）。
 * 字库没有「已/等」字形，在线状态写作「连接正常」。 */
static void update_esp_link_label(void)
{
    static uint8_t s_esp_shown_state = 0xFF;
    uint8_t link_state = Uplink_GetLinkState();
    if (link_state == s_esp_shown_state) return;

    const char *txt = (link_state == 1) ? "ESP32: 连接正常" :
                      (link_state == 2) ? "ESP32: 连接断开" : "ESP32: 未连接";
    if (ui_set_label(guider_ui.screen_label_esp, txt))
    {
        s_esp_shown_state = link_state;
    }
}

/* 用户翻转模式开关（events_init.c，UI 任务）时置 1：下一次 0x84 到来时即使 mode 与
 * 上次显示相同也强制回写一次（请求失败/未连接时把开关与标签拨回 ESP32 实际模式） */
static volatile uint8_t s_mode_ui_dirty = 0;

void App_ModeUi_Invalidate(void)
{
    s_mode_ui_dirty = 1;
}

/* 把 ESP32 上报的模式（0x84 的 mode 字段）同步到屏幕：模式开关位置 + 模式标签（AI / 云端）。
 * 0x05 待确认期间（Uplink_IsModePending）不按旧值回写，保持用户翻转后的即时显示；
 * 0x84 的旧 mode 已在 app_downlink 过滤；用户翻过开关（s_mode_ui_dirty）时强制回写一次。 */
static void update_esp_mode_ui(void)
{
    static int8_t s_shown_mode = -2;
    if (Uplink_IsModePending()) return;
    int8_t mode = Downlink_GetEspMode();
    if (mode < 0) return;
    if (mode == s_shown_mode && !s_mode_ui_dirty) return;

    uint8_t ok_sw = ui_set_switch(guider_ui.screen_sw_mode, (uint8_t)(mode == 1));
    uint8_t ok_lb = ui_set_label(guider_ui.screen_label_mode, (mode == 1) ? "AI" : "云端");
    if (ok_sw && ok_lb)
    {
        s_shown_mode = mode;
        s_mode_ui_dirty = 0;
    }
}

/* 把继电器1~4 的实际状态同步到屏幕底部开关 screen_sw_1~4。
 * 云端下行 0x81 指令和 duration_ms 到点自动 Off 只改继电器引脚，不经过触摸事件，
 * LVGL 开关不会自己变（lv_obj_add_state/clear_state 不触发 VALUE_CHANGED，也不会
 * 反过来再调一次 RELAY_Struct）；所以 vTaskWifi 每轮比对继电器实际状态，有变化就把
 * 开关拨到一致。继电器5 没有屏幕控件，不参与。
 * 息屏时不写控件也不更新缓存，亮屏后下一次轮询自动补上。 */
static void update_relay_ui(void)
{
    static uint8_t s_relay_shown = 0xFF;
    lv_obj_t *sw[4] = {
        guider_ui.screen_sw_1, guider_ui.screen_sw_2,
        guider_ui.screen_sw_3, guider_ui.screen_sw_4
    };

    uint8_t bitmap = 0;
    for (uint8_t i = 0; i < 4; i++)
    {
        if (RELAY_Struct.Get(i)) bitmap |= (uint8_t)(1u << i);
    }
    if (bitmap == s_relay_shown) return;
    if (ui_ready != 1 || lcd_state != 1) return;
    if (xSemaphoreTake(xGuiMutex, portMAX_DELAY) != pdTRUE) return;

    /* 持锁后按继电器实际状态重新对齐，避免与触摸点击事件交错 */
    uint8_t now_bitmap = 0;
    for (uint8_t i = 0; i < 4; i++)
    {
        uint8_t on = RELAY_Struct.Get(i);
        uint8_t checked = lv_obj_has_state(sw[i], LV_STATE_CHECKED) ? 1 : 0;
        if (on) now_bitmap |= (uint8_t)(1u << i);
        if (on == checked) continue;
        if (on) lv_obj_add_state(sw[i], LV_STATE_CHECKED);
        else    lv_obj_clear_state(sw[i], LV_STATE_CHECKED);
    }

    xSemaphoreGive(xGuiMutex);
    s_relay_shown = now_bitmap;
}

static void vTaskWifi(void *pvParameters)
{
    /* WIFI.Receive 单次最多拷贝 256 字节（BSP_wifi 的 RX 缓冲大小），缓冲必须够大 */
    static uint8_t rx_buf[256];
    TickType_t xLastDebugTime = xTaskGetTickCount();

    WifiUart_Init();
    Uplink_Init();
    Downlink_Init();

    while(1)
    {
        uint16_t len = WIFI.Receive(rx_buf, 10);    /* 等 UART5 空闲中断，最长 10ms */
        if(len > 0)
        {
            WifiUart_Feed(rx_buf, len, vTaskWifiFrameCallback);
        }

        Downlink_Process();   /* duration_ms 到点自动关闭继电器 */
        Uplink_Process();     /* 周期上报 / 变化上报 / 心跳 / 链路超时检测 */

        update_esp_link_label();
        update_esp_mode_ui();
        update_relay_ui();

        /* UART1 调试口：每秒打印人体红外 + 三路土壤原始 ADC（标定用） */
        if( (xTaskGetTickCount() - xLastDebugTime) >= pdMS_TO_TICKS(1000) )
        {
            xLastDebugTime = xTaskGetTickCount();
            UART.Printf("Human:%d SoilRaw:%u,%u,%u\r\n", (uint8_t)g_env_human,
                        SOIL_Struct.GetRaw(0), SOIL_Struct.GetRaw(1), SOIL_Struct.GetRaw(2));
        }
    }
}

/* ========================================================= */
/* 初始化入口：创建互斥锁与 5 个任务，启动调度器（不返回）       */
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
