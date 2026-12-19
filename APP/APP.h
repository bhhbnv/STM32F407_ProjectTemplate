#ifndef APP_H
#define APP_H
#include <stdio.h>
#include <stm32f4xx.h>
#include "APP_led.h"   // 用户LED结构体接口
#include "bsp_led.h"  // LED驱动
#include "APP_key.h"   // 用户KEY结构体接口
#include "bsp_key.h"  // KEY驱动

#include "lvgl.h"
#include "BSP_lcd.h"
#include "lv_port_disp_template.h"  
#include "lv_port_indev_template.h" 
#include "lv_demo_stress.h"

#include "gui_guider.h"
#include "events_init.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "freertos_app.h"
#include "APP_UART.h"
#include "bsp_UART.h"

#include "bsp_dht11.h"
#include "APP_dht11.h"
#include "BSP_light.h"
#include "APP_light.h"

#include "app_gps.h"
#include "bsp_gps.h"

#include "bsp_wifi.h"
#include "APP_wifi.h"

#include <stdlib.h>
#include <string.h>

#include "BSP_SoilHumidity.h"
#include "APP_SoilHumidity.h"

#include "BSP_HumanIR.h"
#include "APP_HumanIR.h"

#include "BSP_relay.h"
#include "APP_relay.h"

#include "bsp_wifi_uart.h"
#include "app_uplink.h"
#include "app_downlink.h"
void APP_Init(void);

#endif
