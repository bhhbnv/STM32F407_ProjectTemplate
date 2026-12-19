#ifndef _APP_DOWNLINK_H_
#define _APP_DOWNLINK_H_

#include "stm32f4xx.h"
#include <stdint.h>

/* 下行帧处理：0x81 执行器指令 / 0x82 时间同步 / 0x83 配置 / 0x84 心跳应答 */
void Downlink_Init(void);
void Downlink_OnFrame(uint8_t type, uint16_t seq,
                      const uint8_t *payload, uint16_t len);
/* 定时自动复位（duration_ms）轮询，放在主循环里调用 */
void Downlink_Process(void);

#endif /* _APP_DOWNLINK_H_ */
