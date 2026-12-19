/**
 * @file lv_port_indev.c
 *
 */

/* 1. 确保这个宏定义为 1，启用这个文件 */
#if 1

/*********************
 * INCLUDES
 *********************/
#include "lv_port_indev_template.h"
#include "../../lvgl.h"
#include "BSP_ft6336.h"  /* 包含你写好的触摸屏头文件 */

/*********************
 * DEFINES
 *********************/

/**********************
 * TYPEDEFS
 **********************/

/**********************
 * STATIC PROTOTYPES
 **********************/
static void touchpad_init(void);
static void touchpad_read(lv_indev_drv_t * indev_drv, lv_indev_data_t * data);

/**********************
 * STATIC VARIABLES
 **********************/
lv_indev_t * indev_touchpad;

/**********************
 * GLOBAL FUNCTIONS
 **********************/

void lv_port_indev_init(void)
{
    static lv_indev_drv_t indev_drv;

    /* 初始化底层触摸硬件 */
    touchpad_init();

    /* 注册 LVGL 输入设备 */
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = touchpad_read; /* 设置 LVGL 刷新回调 */
    indev_touchpad = lv_indev_drv_register(&indev_drv);
}

/*------------------
 * Touchpad 底层接口
 *-----------------*/

/* 初始化触摸屏 */
static void touchpad_init(void)
{
    FT6336_Init(); /* 调用你写好的初始化 */
}

/* LVGL 触摸读取回调 (通常每 10~30ms LVGL 自动调用一次) */
static void touchpad_read(lv_indev_drv_t * indev_drv, lv_indev_data_t * data)
{
    static lv_coord_t last_x = 0;
    static lv_coord_t last_y = 0;
    
    uint16_t touch_x = 0;
    uint16_t touch_y = 0;
    uint8_t  touch_press = 0;

    /* 每次读取时通过 I2C 读取一次，获取当前实际 X/Y 和是否按下的状态 */
    FT6336_ReadTouch(&touch_x, &touch_y, &touch_press);

    if(touch_press) 
    {
        /* 这里可能显示触摸数据和 LVGL 期望值相反，比如按钮没反应或坐标相反
         * 可以在这里直接对坐标进行处理，比如翻转，例如：
         * last_x = LCD_WIDTH - touch_x; (X轴翻转)
         * 或者交换 XY：last_x = touch_y; last_y = touch_x; 
         */
        last_x = (lv_coord_t)touch_x;
        last_y = (lv_coord_t)touch_y;
        
        data->state = LV_INDEV_STATE_PR; /* 告诉 LVGL，当前是按下状态 */
    } 
    else 
    {
        data->state = LV_INDEV_STATE_REL; /* 告诉 LVGL，当前是释放状态 */
    }

    /* 把最后有效坐标给 LVGL */
    data->point.x = last_x;
    data->point.y = last_y;
}

#endif
