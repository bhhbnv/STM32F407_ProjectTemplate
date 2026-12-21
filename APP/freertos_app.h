#ifndef __FREERTOS_APP_H
#define __FREERTOS_APP_H

/* ========================================================= */
/* FreeRTOS应用层接口声明                                    */
/* ========================================================= */

/* FreeRTOS任务创建和启动调度器 */
void FreeRTOS_App_Init(void);

/* 用户翻转 ESP32 模式开关（events_init.c）时调用：标记模式界面需要一次强制回写，
 * 请求失败/未连接时把开关与标签拨回 0x84 上报的实际模式 */
void App_ModeUi_Invalidate(void);

#endif /* __FREERTOS_APP_H */
