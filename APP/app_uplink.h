#ifndef _APP_UPLINK_H_
#define _APP_UPLINK_H_

#include "stm32f4xx.h"
#include <stdint.h>

#define APP_FW_VERSION      "1.0.0"
#define APP_DEV_NAME        "stm32f407-01"

/* 上行调度：周期传感器帧(0x01) + 变化立即上报 + 心跳(0x02) */
void Uplink_Init(void);
void Uplink_Process(void);

/* 帧序号（0~65535 循环） */
uint16_t Uplink_NextSeq(void);

/* 链路状态：收到任意有效帧刷新；连续 3 个心跳周期无有效帧 -> 离线 */
void Uplink_NotifyRx(void);
/* 屏幕显示用：0=未连接（从未收到有效帧） 1=连接正常 2=连接断开（曾连接，超时） */
uint8_t Uplink_GetLinkState(void);

/* 5 路继电器状态位图：bit0~4 = 继电器1~5（1=吸合） */
uint8_t Uplink_GetRelayBitmap(void);

/* 时间同步（0x82）：未同步前 ts 上报 0 */
void Uplink_SetTime(uint32_t unix_ts);
uint32_t Uplink_GetTime(void);

/* 配置下发（0x83）可改的周期（带限幅） */
void Uplink_SetReportPeriod(uint32_t ms);
void Uplink_SetHeartbeatPeriod(uint32_t ms);

/* 下行指令应答(0x03) / 执行结果(0x04) */
void Uplink_SendAck(uint16_t seq, const char *cmd_id, int result);
void Uplink_SendExecResult(const char *cmd_id, uint8_t ch, const char *action,
                           int result, uint32_t state);

/* 0x05 模式设置请求（屏幕模式开关调用；0=cloud 1=ai）：下一轮 Uplink_Process 发出 */
void Uplink_RequestModeSet(uint8_t mode);

#endif /* _APP_UPLINK_H_ */
