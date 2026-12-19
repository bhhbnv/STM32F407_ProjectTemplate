#ifndef APP_OLED_H
#define APP_OLED_H

#include "stm32f4xx.h"

// 全局函数指针封装，实现void + 正确返回
typedef void (*OLED_Init_t)(void);
typedef void (*OLED_ShowChar_t)(uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
typedef void (*OLED_ShowChar6x8_t)(uint8_t,uint8_t,uint8_t,uint8_t);
typedef void (*OLED_ShowString_t)(uint8_t,uint8_t,char*,uint8_t,uint8_t);
typedef void (*OLED_ShowNum_t)(uint8_t,uint8_t,uint32_t,uint8_t,uint8_t,uint8_t);
typedef void (*OLED_ShowChinese_t)(uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
typedef void (*OLED_ShowPicture_t)(uint8_t,uint8_t,uint8_t,uint8_t,uint8_t[],uint8_t);

typedef void (*OLED_DrawPoint_t)(uint8_t,uint8_t,uint8_t);
typedef void (*OLED_DrawLine_t)(uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
typedef void (*OLED_DrawCircle_t)(uint8_t,uint8_t,uint8_t);

typedef void (*OLED_ClearPoint_t)(uint8_t,uint8_t);
typedef void (*OLED_Clear_t)(void);

typedef void (*OLED_ColorTurn_t)(uint8_t);
typedef void (*OLED_DisplayTurn_t)(uint8_t);
typedef void (*OLED_DisplayOn_t)(void);
typedef void (*OLED_DisplayOff_t)(void);
typedef void (*OLED_Refresh_t)(void);
typedef void (*OLED_ScrollDisplay_t)(uint8_t,uint8_t,uint8_t);

// 结构体
typedef struct
{
    OLED_Init_t             Init;

    OLED_ShowChar_t         ShowChar;
    OLED_ShowChar6x8_t      ShowChar6x8;
    OLED_ShowString_t       ShowString;
    OLED_ShowNum_t          ShowNum;
    OLED_ShowChinese_t      ShowChinese;
    OLED_ShowPicture_t      ShowPicture;

    OLED_DrawPoint_t        DrawPoint;
    OLED_DrawLine_t         DrawLine;
    OLED_DrawCircle_t       DrawCircle;

    OLED_ClearPoint_t       ClearPoint;
    OLED_Clear_t            Clear;

    OLED_ColorTurn_t        ColorTurn;

    OLED_DisplayTurn_t      DisplayTurn;
    OLED_DisplayOn_t        DisplayOn;
    OLED_DisplayOff_t       DisplayOff;

    OLED_Refresh_t          Refresh;
    OLED_ScrollDisplay_t    ScrollDisplay;

}OLED_TypeDef;

extern const OLED_TypeDef OLED_Struct;

#endif
