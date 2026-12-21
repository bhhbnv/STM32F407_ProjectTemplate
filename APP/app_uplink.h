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

/* 0x05 模式设置请求（屏幕模式开关调用；0=cloud 1=ai）：下一轮 Uplink_Process 发出。
 * 发出后等与请求相符的 0x84 mode 确认，1s 超时重发（最多 3 次）；重试耗尽后靠 0x84 心跳收敛。
 * 未连接时翻转开关不会生效，接通后由 0x84 自动同步。 */
void Uplink_RequestModeSet(uint8_t mode);

/* 0x84 的 mode 过滤：0x05 待确认期间忽略与请求不符的旧 mode（在途旧心跳回包），
 * 与请求相符即确认；返回 1=接受这次上报 0=忽略。由 app_downlink 的 0x84 处理调用 */
uint8_t Uplink_CheckEspModeReport(uint8_t mode);

/* 是否有 0x05 模式请求在途（已排队未发 / 已发出待确认 / 重试中）：
 * 期间界面保持用户翻转后的显示，不按旧 0x84 回写；重试耗尽后返回 0，由 0x84 回写实际模式 */
uint8_t Uplink_IsModePending(void);

#endif /* _APP_UPLINK_H_ */
