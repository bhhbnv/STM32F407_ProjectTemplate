#include "APP.h"

lv_ui guider_ui;

/* 屏幕电源状态：1=亮屏（上电默认），0=息屏；由 KEY5 在 vTaskKey 中切换 */
volatile uint8_t lcd_state = 1;

/*
 * APP_Init —— 系统启动初始化（在 main 中调用一次，启动调度器后不再返回）
 *   1) 硬件外设：人机接口、传感器/执行器、通信接口
 *   2) LVGL 中间层：lv_init、显示/输入移植层、GUI 事件绑定
 *   3) 创建任务并启动 FreeRTOS 调度器（FreeRTOS_App_Init 不返回）
 */
void APP_Init(void)
{
    /* 中断分组：4 位抢占优先级、0 位响应优先级（FreeRTOS 要求） */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    /* --- 1. 人机接口：LCD、LED、按键 --- */
    LCD_Init();
    LED.Init();
    KEY.Init();

    /* --- 2. 传感器与执行器：DHT11、三路土壤、两路人体红外、五路继电器 --- */
    DHT11_Struct.Init();   /* 温湿度（PB12） */
    SOIL_Struct.Init();    /* 土壤湿度 1~3：ADC1 + DMA2_Stream0 */
    HumanIR_Struct.Init(); /* 人体红外 SR501 ×2 */
    RELAY_Struct.Init();   /* 继电器 1~5（低电平触发，上电先置高） */

    /* --- 3. 通信接口：调试串口 USART1、GPS USART3、ESP32 网关 UART5 --- */
    UART.Init(115200);     /* UART1 调试口：每秒打印读数 + DHT11 诊断 */
    GPS_Dev.Init(9600);    /* DX-GP22 GNSS 模块，出厂波特率 9600 */
    WIFI.Init(115200);     /* UART5 接 ESP32-S3（二进制帧协议） */

    /* --- 4. LVGL 移植层：显示设备、输入设备 --- */
    lv_init();
    lv_port_disp_init();
    lv_port_indev_init();

    /* --- 5. GUI 事件回调绑定 --- */
    events_init(&guider_ui);

    /* --- 6. 创建任务并启动调度器（不返回） --- */
    FreeRTOS_App_Init();
}
