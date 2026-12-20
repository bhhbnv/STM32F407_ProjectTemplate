#ifndef APP_H
#define APP_H

/*
 * APP.h —— 应用层公共头文件
 *
 * 分层约定：
 *   bsp/     硬件驱动层（引脚定义、外设初始化与寄存器级读写）
 *   APP_*.h  设备接口层（xxx_Struct / xxx_Dev 函数表，对 BSP 的面向对象封装）
 *   app_*.h  业务逻辑层（上行/下行帧协议、GPS 数据模型等）
 *   本文件汇集各层头文件，业务 .c 文件统一 #include "APP.h" 即可。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stm32f4xx.h>

/* 人机接口：LED / 按键 / LCD */
#include "APP_led.h"
#include "bsp_led.h"
#include "APP_key.h"
#include "bsp_key.h"
#include "BSP_lcd.h"
#include "lv_port_disp_template.h"
#include "lv_port_indev_template.h"
#include "lv_demo_stress.h"

/* LVGL 与 GUI Guider 生成的界面 */
#include "lvgl.h"
#include "gui_guider.h"
#include "events_init.h"

/* FreeRTOS 与任务入口 */
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "freertos_app.h"

/* 通信：调试串口 / GPS / ESP32 网关 */
#include "APP_uart.h"
#include "bsp_UART.h"
#include "app_gps.h"
#include "bsp_gps.h"
#include "bsp_wifi.h"
#include "APP_wifi.h"
#include "bsp_wifi_uart.h"
#include "app_uplink.h"
#include "app_downlink.h"

/* 传感器与执行器：DHT11 / 土壤湿度 / 人体红外 / 继电器 */
#include "bsp_dht11.h"
#include "APP_dht11.h"
#include "BSP_SoilHumidity.h"
#include "APP_SoilHumidity.h"
#include "BSP_HumanIR.h"
#include "APP_HumanIR.h"
#include "BSP_relay.h"
#include "APP_relay.h"

void APP_Init(void);

#endif
