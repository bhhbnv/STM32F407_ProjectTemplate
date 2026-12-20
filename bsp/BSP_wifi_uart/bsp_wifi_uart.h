#ifndef _BSP_WIFI_UART_H_
#define _BSP_WIFI_UART_H_

#include "stm32f4xx.h"
#include <stdint.h>

/* ============================================================
 * STM32 <-> ESP32 串口帧协议（《新大陆云平台网关接入需求文档》7.1）
 *
 * 帧格式：
 *   | 帧头 0xAA 0x55 | ver 0x01 | type 1B | seq 2B(大端) |
 *   | len 2B(大端) | payload N (JSON, N<=1024) | crc16 2B(小端) |
 *   CRC16/MODBUS（初值 0xFFFF，多项式 0xA001），覆盖 ver ~ payload。
 *
 * 串口硬件仍用 BSP_wifi 的 UART5（PC12 TX / PD2 RX，115200 8N1）。
 * 本模块只负责：帧组装/发送、字节流接收状态机、CRC16。
 * ============================================================ */

#define WIFI_FRAME_HEAD0        0xAAu
#define WIFI_FRAME_HEAD1        0x55u
#define WIFI_FRAME_VER          0x01u
#define WIFI_FRAME_MAX_PAYLOAD  1024u
#define WIFI_FRAME_OVERHEAD     10u     /* 2 帧头 + ver + type + seq2 + len2 + crc2 */
#define WIFI_FRAME_MAX_SIZE     (WIFI_FRAME_MAX_PAYLOAD + WIFI_FRAME_OVERHEAD)

/* 消息类型（需求文档 7.2） */
#define WIFI_MSG_SENSOR         0x01u   /* STM32 -> ESP32 传感器数据 */
#define WIFI_MSG_HEARTBEAT      0x02u   /* STM32 -> ESP32 心跳/状态 */
#define WIFI_MSG_ACK            0x03u   /* STM32 -> ESP32 指令应答（ACK/NACK） */
#define WIFI_MSG_EXEC_RESULT    0x04u   /* STM32 -> ESP32 执行结果 */
#define WIFI_MSG_MODE_SET       0x05u   /* STM32 -> ESP32 设置网关运行模式 {"mode":0|1}（0=cloud 1=ai） */
#define WIFI_MSG_CMD            0x81u   /* ESP32 -> STM32 执行器指令 */
#define WIFI_MSG_TIME_SYNC      0x82u   /* ESP32 -> STM32 时间同步 */
#define WIFI_MSG_CONFIG         0x83u   /* ESP32 -> STM32 配置下发 */
#define WIFI_MSG_HB_ACK         0x84u   /* ESP32 -> STM32 心跳应答 */
#define WIFI_MSG_INVALID        0xFFu   /* 仅回调使用：CRC 错误等异常帧（用于回 NACK） */

/* 帧回调：payload 已补 '\0'，可直接按 C 字符串做最小化解析 */
typedef void (*WifiUart_FrameCb_t)(uint8_t type, uint16_t seq,
                                   const uint8_t *payload, uint16_t len);

void WifiUart_Init(void);
uint16_t WifiUart_CRC16(const uint8_t *buf, uint16_t len);
uint16_t WifiUart_BuildFrame(uint8_t type, uint16_t seq, const char *payload,
                             uint8_t *out, uint16_t out_size);
uint16_t WifiUart_SendFrame(uint8_t type, uint16_t seq, const char *payload);
void WifiUart_Feed(const uint8_t *data, uint16_t len, WifiUart_FrameCb_t cb);

#endif /* _BSP_WIFI_UART_H_ */
