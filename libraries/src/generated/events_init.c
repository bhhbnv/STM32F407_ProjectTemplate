/*
* Copyright 2026 NXP
* NXP Proprietary. This software is owned or controlled by NXP and may only be used strictly in
* accordance with the applicable license terms. By expressly accepting such terms or by downloading, installing,
* activating and/or otherwise using the software, you are agreeing that you have read, and that you agree to
* comply with and are bound by, such license terms.  If you do not agree to be bound by the applicable license
* terms, then you may not retain, install, activate or otherwise use the software.
*/

#include "events_init.h"
#include <stdio.h>
#include "lvgl.h"

#if LV_USE_GUIDER_SIMULATOR && LV_USE_FREEMASTER
#include "freemaster_client.h"
#endif

#include "APP.h"

static void screen_sw_1_event_handler (lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_VALUE_CHANGED:
    {
        lv_obj_t * status_obj = lv_event_get_target(e);
        int status = lv_obj_has_state(status_obj, LV_STATE_CHECKED) ? true : false;
        /* 开关1 控制继电器1（开=吸合 / 关=释放） */
        if(status) RELAY_Struct.On(0); else RELAY_Struct.Off(0);
        break;
    }
    default:
        break;
    }
}

static void screen_sw_2_event_handler (lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_VALUE_CHANGED:
    {
        lv_obj_t * status_obj = lv_event_get_target(e);
        int status = lv_obj_has_state(status_obj, LV_STATE_CHECKED) ? true : false;
        /* 开关2 控制继电器2（开=吸合 / 关=释放） */
        if(status) RELAY_Struct.On(1); else RELAY_Struct.Off(1);
        break;
    }
    default:
        break;
    }
}

static void screen_sw_4_event_handler (lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_VALUE_CHANGED:
    {
        lv_obj_t * status_obj = lv_event_get_target(e);
        int status = lv_obj_has_state(status_obj, LV_STATE_CHECKED) ? true : false;
        /* 开关4 控制继电器4（开=吸合 / 关=释放） */
        if(status) RELAY_Struct.On(3); else RELAY_Struct.Off(3);
        break;
    }
    default:
        break;
    }
}

static void screen_sw_3_event_handler (lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_VALUE_CHANGED:
    {
        lv_obj_t * status_obj = lv_event_get_target(e);
        int status = lv_obj_has_state(status_obj, LV_STATE_CHECKED) ? true : false;
        /* 开关3 控制继电器3（开=吸合 / 关=释放） */
        if(status) RELAY_Struct.On(2); else RELAY_Struct.Off(2);
        break;
    }
    default:
        break;
    }
}

static void screen_sw_mode_event_handler (lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_VALUE_CHANGED:
    {
        lv_obj_t * status_obj = lv_event_get_target(e);
        int status = lv_obj_has_state(status_obj, LV_STATE_CHECKED) ? true : false;
        /* ESP32 模式开关：开=AI 模式，关=云端模式；请求由 vTaskWifi 发 0x05 帧（带重试，
         * 收到相符 0x84 才确认）。标签先立即跟手；通知模式同步逻辑强制回写，
         * 请求失败/未连接时由后续 0x84 把开关与标签一起拨回实际模式 */
        lv_ui *ui = (lv_ui *)lv_event_get_user_data(e);
        if (ui != NULL && ui->screen_label_mode != NULL)
        {
            lv_label_set_text(ui->screen_label_mode, status ? "AI" : "云端");
        }
        App_ModeUi_Invalidate();
        Uplink_RequestModeSet(status ? 1 : 0);
        break;
    }
    default:
        break;
    }
}

static void screen_slider_1_event_handler (lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * target = lv_event_get_target(e);
    switch (code) {
    case LV_EVENT_VALUE_CHANGED:
    {

        int brightness_val = lv_slider_get_value(target); 
        
        // 3. 调用底层LCD接口设置PWM
        LCD_SetBrightness(brightness_val);
    }
    default:
        break;
    }
}

void events_init_screen (lv_ui *ui)
{
    lv_obj_add_event_cb(ui->screen_sw_1, screen_sw_1_event_handler, LV_EVENT_ALL, ui);
    lv_obj_add_event_cb(ui->screen_sw_2, screen_sw_2_event_handler, LV_EVENT_ALL, ui);
    lv_obj_add_event_cb(ui->screen_sw_4, screen_sw_4_event_handler, LV_EVENT_ALL, ui);
    lv_obj_add_event_cb(ui->screen_sw_3, screen_sw_3_event_handler, LV_EVENT_ALL, ui);
    lv_obj_add_event_cb(ui->screen_sw_mode, screen_sw_mode_event_handler, LV_EVENT_ALL, ui);
    lv_obj_add_event_cb(ui->screen_slider_1, screen_slider_1_event_handler, LV_EVENT_ALL, ui);
}


void events_init(lv_ui *ui)
{

}
