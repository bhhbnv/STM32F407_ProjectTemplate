/**
 * @file lv_conf.h
 * v8.2.0 配置文件 (针对 STM32F407 + 240x320 屏幕进行优化)
 */

#if 1 /* 设置为 "1" 以启用内容 */

#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

/*====================
   颜色设置
 *====================*/
/* 颜色深度 16 (RGB565) 适用于 TFT LCD */
#define LV_COLOR_DEPTH 16

/* 交换 RGB565 颜色的高低字节。这针对 SPI 显示屏非常关键，可防止颜色错误或渲染花屏 */
#define LV_COLOR_16_SWAP 1

#define LV_COLOR_SCREEN_TRANSP 0
#define LV_COLOR_MIX_ROUND_OFS (LV_COLOR_DEPTH == 32 ? 0: 128)
#define LV_COLOR_CHROMA_KEY lv_color_hex(0x00ff00)         /* 纯绿色 */

/*=========================
   内存设置
 *=========================*/
/* 0: 使用 LVGL 内置内存池，1: 使用标准的 malloc/free */
#define LV_MEM_CUSTOM 0

#if LV_MEM_CUSTOM == 0
    /* 🌟 优化点：分配 32KB。既能跑复杂 Demo，又绝对不会撑爆单片机 112KB 的内部 SRAM */
    #define LV_MEM_SIZE (32U * 1024U)          /* [字节] */
    #define LV_MEM_ADR 0                       /* 0: 未指定地址，让编译器自动分配 */
#else
    #define LV_MEM_CUSTOM_INCLUDE <stdlib.h>
    #define LV_MEM_CUSTOM_ALLOC   malloc
    #define LV_MEM_CUSTOM_FREE    free
    #define LV_MEM_CUSTOM_REALLOC realloc
#endif

#define LV_MEM_BUF_MAX_NUM 16
#define LV_MEMCPY_MEMSET_STD 0

/*====================
   硬件抽象层(HAL)设置
 *====================*/
#define LV_DISP_DEF_REFR_PERIOD 30      /* [毫秒] */
#define LV_INDEV_DEF_READ_PERIOD 5      /* [毫秒] */

/* 1: 开启自定义滴答定时器 */
#define LV_TICK_CUSTOM 1
#if LV_TICK_CUSTOM
    /* 包含 FreeRTOS 的头文件 */
    #define LV_TICK_CUSTOM_INCLUDE "FreeRTOS.h"
    
    /* 🌟 核心修改：使用 FreeRTOS 的 xTaskGetTickCount() 获取系统时间 ！ */
    #define LV_TICK_CUSTOM_SYS_TIME_EXPR (xTaskGetTickCount())
#endif
#define LV_DPI_DEF 130     /* [像素/英寸] */

/*=======================
 * 绘图配置
 *=======================*/
#define LV_DRAW_COMPLEX 1
#if LV_DRAW_COMPLEX != 0
    #define LV_CIRCLE_CACHE_SIZE 4
    #define LV_SHADOW_CACHE_SIZE 0
#endif

#define LV_IMG_CACHE_DEF_SIZE   0
#define LV_GRADIENT_MAX_STOPS       2
#define LV_GRAD_CACHE_DEF_SIZE      0
#define LV_DITHER_GRADIENT      0
#define LV_DISP_ROT_MAX_BUF (10*1024)

/*-------------
 * 图形处理器 (GPU)
 *-----------*/
#define LV_USE_GPU_STM32_DMA2D 0

/*-------------
 * 日志记录
 *-----------*/
#define LV_USE_LOG 0

/*-------------
 * 断言检查 (Assert)
 *-----------*/
/* 开启基础断言，帮助在内存越界或参数错误时迅速定位 */
#define LV_USE_ASSERT_NULL          1   /* 检查参数是否为 NULL */
#define LV_USE_ASSERT_MALLOC        1   /* 检查内存分配是否成功 */
#define LV_USE_ASSERT_STYLE         0
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0

#define LV_ASSERT_HANDLER_INCLUDE <stdint.h>
#define LV_ASSERT_HANDLER while(1);   /* 发生断言错误时挂起（死循环） */

/*-------------
 * 性能与监控
 *-----------*/
#define LV_USE_PERF_MONITOR 1
#define LV_USE_PERF_MONITOR_POS LV_ALIGN_TOP_RIGHT /* 默认右下角会盖住底部「继电器4」标签 */
#define LV_USE_MEM_MONITOR 0
#define LV_USE_REFR_DEBUG 0
#define LV_SPRINTF_CUSTOM 0
#if !LV_SPRINTF_CUSTOM
    #define LV_SPRINTF_USE_FLOAT 1
#endif

#define LV_USE_USER_DATA 1
#define LV_ENABLE_GC 0

/*=====================
 * 编译器配置
 *====================*/
#define LV_BIG_ENDIAN_SYSTEM 0
#define LV_ATTRIBUTE_TICK_INC
#define LV_ATTRIBUTE_TIMER_HANDLER
#define LV_ATTRIBUTE_FLUSH_READY
#define LV_ATTRIBUTE_MEM_ALIGN_SIZE 1
#define LV_ATTRIBUTE_MEM_ALIGN
#define LV_ATTRIBUTE_LARGE_CONST
#define LV_ATTRIBUTE_LARGE_RAM_ARRAY
#define LV_ATTRIBUTE_FAST_MEM
#define LV_ATTRIBUTE_FAST_MEM
#define LV_ATTRIBUTE_DMA
#define LV_EXPORT_CONST_INT(int_value) struct _silence_gcc_warning 
#define LV_USE_LARGE_COORD 0

/*==================
 * 字体设置
 *===================*/
#define LV_FONT_MONTSERRAT_8  0
#define LV_FONT_MONTSERRAT_10 0
#define LV_FONT_MONTSERRAT_12 0
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 0
#define LV_FONT_MONTSERRAT_20 0
#define LV_FONT_MONTSERRAT_22 0
#define LV_FONT_MONTSERRAT_24 0
#define LV_FONT_MONTSERRAT_26 0
#define LV_FONT_MONTSERRAT_28 0
#define LV_FONT_MONTSERRAT_30 0
#define LV_FONT_MONTSERRAT_32 0
#define LV_FONT_MONTSERRAT_34 0
#define LV_FONT_MONTSERRAT_36 0
#define LV_FONT_MONTSERRAT_38 0
#define LV_FONT_MONTSERRAT_40 0
#define LV_FONT_MONTSERRAT_42 0
#define LV_FONT_MONTSERRAT_44 0
#define LV_FONT_MONTSERRAT_46 0
#define LV_FONT_MONTSERRAT_48 0

#define LV_FONT_MONTSERRAT_12_SUBPX      0
#define LV_FONT_MONTSERRAT_28_COMPRESSED 0
#define LV_FONT_DEJAVU_16_PERSIAN_HEBREW 0
#define LV_FONT_SIMSUN_16_CJK            0
#define LV_FONT_UNSCII_8  0
#define LV_FONT_UNSCII_16 0
#define LV_FONT_CUSTOM_DECLARE
#define LV_FONT_DEFAULT &lv_font_montserrat_14
#define LV_FONT_FMT_TXT_LARGE 1
#define LV_USE_FONT_COMPRESSED 0
#define LV_USE_FONT_SUBPX 0

/*=================
 * 文本编码设置
 *=================*/
#define LV_TXT_ENC LV_TXT_ENC_UTF8
#define LV_TXT_BREAK_CHARS " ,.;:-_"
#define LV_TXT_LINE_BREAK_LONG_LEN 0
#define LV_TXT_LINE_BREAK_LONG_PRE_MIN_LEN 3
#define LV_TXT_LINE_BREAK_LONG_POST_MIN_LEN 3
#define LV_TXT_COLOR_CMD "#"
#define LV_USE_BIDI 0
#define LV_USE_ARABIC_PERSIAN_CHARS 0

/*==================
 * 基础控件 (WIDGET) 设置
 *===================*/
#define LV_USE_ARC        1
#define LV_USE_ANIMIMG    1
#define LV_USE_BAR        1
#define LV_USE_BTN        1
#define LV_USE_BTNMATRIX  1
#define LV_USE_CANVAS     1
#define LV_USE_CHECKBOX   1
#define LV_USE_DROPDOWN   1
#define LV_USE_IMG        1
#define LV_USE_LABEL      1
#if LV_USE_LABEL
    #define LV_LABEL_TEXT_SELECTION 1
    #define LV_LABEL_LONG_TXT_HINT 1
#endif
#define LV_USE_LINE       1
#define LV_USE_ROLLER     1
#if LV_USE_ROLLER
    #define LV_ROLLER_INF_PAGES 7
#endif
#define LV_USE_SLIDER     1
#define LV_USE_SWITCH     1
#define LV_USE_TEXTAREA   1
#if LV_USE_TEXTAREA != 0
    #define LV_TEXTAREA_DEF_PWD_SHOW_TIME 1500
#endif
#define LV_USE_TABLE      1

/*==================
 * 扩展组件
 *==================*/
#define LV_USE_CALENDAR   1
#if LV_USE_CALENDAR
    #define LV_CALENDAR_WEEK_STARTS_MONDAY 0
    #if LV_CALENDAR_WEEK_STARTS_MONDAY
        #define LV_CALENDAR_DEFAULT_DAY_NAMES {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"}
    #else
        #define LV_CALENDAR_DEFAULT_DAY_NAMES {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"}
    #endif
    #define LV_CALENDAR_DEFAULT_MONTH_NAMES {"January", "February", "March",  "April", "May",  "June", "July", "August", "September", "October", "November", "December"}
    #define LV_USE_CALENDAR_HEADER_ARROW 1
    #define LV_USE_CALENDAR_HEADER_DROPDOWN 1
#endif

#define LV_USE_CHART      1
#define LV_USE_COLORWHEEL 1
#define LV_USE_IMGBTN     1
#define LV_USE_KEYBOARD   1
#define LV_USE_LED        1
#define LV_USE_LIST       1
#define LV_USE_MENU       1
#define LV_USE_METER      1
#define LV_USE_MSGBOX     1
#define LV_USE_SPINBOX    1
#define LV_USE_SPINNER    1
#define LV_USE_TABVIEW    1
#define LV_USE_TILEVIEW   1
#define LV_USE_WIN        1
#define LV_USE_SPAN       1
#if LV_USE_SPAN
    #define LV_SPAN_SNIPPET_STACK_SIZE 64
#endif

/*-----------
 * 主题设置
 *----------*/
#define LV_USE_THEME_DEFAULT 1
#if LV_USE_THEME_DEFAULT
    #define LV_THEME_DEFAULT_DARK 0
    #define LV_THEME_DEFAULT_GROW 1
    #define LV_THEME_DEFAULT_TRANSITION_TIME 80
#endif
#define LV_USE_THEME_BASIC 1
#define LV_USE_THEME_MONO 1

/*-----------
 * 布局设置
 *----------*/
#define LV_USE_FLEX 1
#define LV_USE_GRID 1

/*---------------------
 * 第三方库
 *--------------------*/
#define LV_USE_FS_STDIO 0
#define LV_USE_FS_POSIX 0
#define LV_USE_FS_WIN32 0
#define LV_USE_FS_FATFS  0
#define LV_USE_PNG 0
#define LV_USE_BMP 0
#define LV_USE_SJPG 0
#define LV_USE_GIF 0
#define LV_USE_QRCODE 1
#define LV_USE_FREETYPE 0
#define LV_USE_RLOTTIE 0
#define LV_USE_FFMPEG  0

/*-----------
 * 其它工具
 *----------*/
#define LV_USE_SNAPSHOT 0
#define LV_USE_MONKEY   0
#define LV_USE_GRIDNAV  0

/*==================
 * 示例
 *==================*/
#define LV_BUILD_EXAMPLES 1

/*===================
 * 演示 (DEMO) 使用
 *====================*/
#define LV_USE_DEMO_WIDGETS        0
#define LV_USE_DEMO_KEYPAD_AND_ENCODER     0
#define LV_USE_DEMO_BENCHMARK   0

/* 运行性能压力测试或音乐组件演示 */
#define LV_USE_DEMO_STRESS      0                           
#define LV_USE_DEMO_MUSIC       0

#endif /*LV_CONF_H*/
#endif /* 结束 "启用内容" */
