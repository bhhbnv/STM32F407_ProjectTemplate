#ifndef __BSP_LCD_H
#define __BSP_LCD_H

#include "stm32f4xx.h"

/* ========================================================================= */
/* 硬件控制管脚宏定义 (根据用户原理图A/B/D/E 端口控制)                 */
/* ========================================================================= */
#define LCD_CS(x)   (x ? GPIO_SetBits(GPIOE, GPIO_Pin_14) : GPIO_ResetBits(GPIOE, GPIO_Pin_14))
#define LCD_DC(x)   (x ? GPIO_SetBits(GPIOD, GPIO_Pin_14) : GPIO_ResetBits(GPIOD, GPIO_Pin_14))
#define LCD_RST(x)  (x ? GPIO_SetBits(GPIOE, GPIO_Pin_1)  : GPIO_ResetBits(GPIOE, GPIO_Pin_1))
//#define LCD_BLK(x)  (x ? GPIO_ResetBits(GPIOB, GPIO_Pin_8) : GPIO_SetBits(GPIOB, GPIO_Pin_8))

/* ========================================================================= */
/* 外部接口函数声明                                                           */
/* ========================================================================= */

void LCD_SetBrightness(uint16_t brightness);

/* LCD 纯硬件初始化 */
void LCD_Init(void);

/* LVGL 专用底层 DMA 填充函数 (纯 8-bit 字节对齐) */
void LCD_Fill_DMA(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t *color_p);

/* 画点函数 (用于测试或非 DMA 填充) */
void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color);

/* 硬件延时 (用于 O3 优化版本) */
void LCD_HW_Delay_ms(uint32_t ms);

/* 提供外部 (lv_port_disp.c) 调用的 DMA 完成回调函数 */
void LCD_DMA_TC_Callback(void);

/* 硬件 1ms 定时器初始化 (提供给 LVGL 的无冲突同步) */
void LVGL_Timer_Init(void);

void LCD_Backlight_Off(void);

#endif /* __BSP_LCD_H */
