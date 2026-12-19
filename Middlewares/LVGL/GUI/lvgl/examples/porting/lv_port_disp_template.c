/**
 * @file lv_port_disp.c
 */
#if 1

#include "lv_port_disp_template.h"
#include "../../lvgl.h"
#include "BSP_lcd.h"  

#define MY_DISP_HOR_RES    240
#define MY_DISP_VER_RES    320

static void disp_init(void);
static void disp_flush(lv_disp_drv_t * disp_drv, const lv_area_t * area, lv_color_t * color_p);

/* ========================================================= */
/* 兼容模式，在 main.c 中断里设置 DMA 完成标志位           */
/* ========================================================= */
extern volatile uint8_t g_dma_ready; 

void lv_port_disp_init(void)
{
    disp_init();

    static lv_disp_draw_buf_t draw_buf_dsc_1;
    static lv_color_t buf_1[MY_DISP_HOR_RES * 40];                          
    lv_disp_draw_buf_init(&draw_buf_dsc_1, buf_1, NULL, MY_DISP_HOR_RES * 40);   

    static lv_disp_drv_t disp_drv;                          
    lv_disp_drv_init(&disp_drv);                   

    disp_drv.hor_res = MY_DISP_HOR_RES;
    disp_drv.ver_res = MY_DISP_VER_RES;
    disp_drv.flush_cb = disp_flush;
    disp_drv.draw_buf = &draw_buf_dsc_1;

    lv_disp_drv_register(&disp_drv);
}

static void disp_init(void)
{
    LCD_Init();
}

static void disp_flush(lv_disp_drv_t * disp_drv, const lv_area_t * area, lv_color_t * color_p)
{
    /* 1. 确保前一次DMA传输完成，防止冲突 */
    while(!g_dma_ready);
    
    /* 2. 设置标志位 */
    g_dma_ready = 0;
    
    /* 3. 调用底层 DMA 填充 */
    LCD_Fill_DMA(area->x1, area->y1, area->x2, area->y2, (uint16_t*)color_p);
    
    /* 4. 兼容原逻辑，安全、稳妥、完全兼容 */
    while(!g_dma_ready); 
    
    /* 5. 通知 LVGL 刷新完成 */
    lv_disp_flush_ready(disp_drv);
}

#endif
