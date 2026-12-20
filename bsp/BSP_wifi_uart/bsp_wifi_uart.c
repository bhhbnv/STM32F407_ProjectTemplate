#include "bsp_wifi_uart.h"
#include "APP_wifi.h"
#include <string.h>

/* 接收解析缓冲：ver..payload（6 字节头 + 最多 1024 载荷 + 1 字节 '\0'） */
static uint8_t  s_rx_buf[6 + WIFI_FRAME_MAX_PAYLOAD + 1];
static uint16_t s_rx_pos;
static uint8_t  s_state;
static uint8_t  s_type;
static uint16_t s_seq;
static uint16_t s_len;
static uint16_t s_crc;

/* 发送帧缓冲（DMA 期间保持有效） */
static uint8_t  s_tx_buf[WIFI_FRAME_MAX_SIZE];

enum {
    ST_HEAD0 = 0,
    ST_HEAD1,
    ST_VER,
    ST_TYPE,
    ST_SEQ_H,
    ST_SEQ_L,
    ST_LEN_H,
    ST_LEN_L,
    ST_PAYLOAD,
    ST_CRC_L,
    ST_CRC_H
};

void WifiUart_Init(void)
{
    s_state = ST_HEAD0;
    s_rx_pos = 0;
    s_type = 0;
    s_seq = 0;
    s_len = 0;
    s_crc = 0;
}

/* CRC-16/MODBUS */
uint16_t WifiUart_CRC16(const uint8_t *buf, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++)
    {
        crc ^= buf[i];
        for (uint8_t j = 0; j < 8; j++)
        {
            if (crc & 0x0001)
                crc = (uint16_t)((crc >> 1) ^ 0xA001);
            else
                crc = (uint16_t)(crc >> 1);
        }
    }
    return crc;
}

/* 组帧：返回整帧长度，失败返回 0 */
uint16_t WifiUart_BuildFrame(uint8_t type, uint16_t seq, const char *payload,
                             uint8_t *out, uint16_t out_size)
{
    uint16_t plen = payload ? (uint16_t)strlen(payload) : 0;
    uint16_t total = (uint16_t)(plen + WIFI_FRAME_OVERHEAD);
    if (plen > WIFI_FRAME_MAX_PAYLOAD) return 0;
    if (out_size < total) return 0;

    uint16_t p = 0;
    out[p++] = WIFI_FRAME_HEAD0;
    out[p++] = WIFI_FRAME_HEAD1;
    out[p++] = WIFI_FRAME_VER;
    out[p++] = type;
    out[p++] = (uint8_t)(seq >> 8);
    out[p++] = (uint8_t)(seq & 0xFF);
    out[p++] = (uint8_t)(plen >> 8);
    out[p++] = (uint8_t)(plen & 0xFF);
    if (plen > 0) memcpy(&out[p], payload, plen);
    p += plen;

    /* CRC 覆盖 ver ~ payload（从 out[2] 起共 6+plen 字节） */
    uint16_t crc = WifiUart_CRC16(&out[2], (uint16_t)(6 + plen));
    out[p++] = (uint8_t)(crc & 0xFF);   /* 低字节在前 */
    out[p++] = (uint8_t)(crc >> 8);
    return p;
}

/* 组帧并经 UART5 发送（DMA 阻塞至发完） */
uint16_t WifiUart_SendFrame(uint8_t type, uint16_t seq, const char *payload)
{
    uint16_t n = WifiUart_BuildFrame(type, seq, payload, s_tx_buf, sizeof(s_tx_buf));
    if (n > 0)
    {
        WIFI.TransmitDMA(s_tx_buf, n);
    }
    return n;
}

/* 字节流解析状态机，状态可跨多次 Feed 调用保持（串口分片到达也能正确拼帧）：
 *   HEAD0(0xAA) → HEAD1(0x55) → VER(0x01) → TYPE → SEQ_H/L → LEN_H/L
 *   → PAYLOAD（收满 len 字节）→ CRC_L/H → 校验 CRC16/MODBUS（覆盖 ver~payload）
 *   CRC 正确：payload 末尾补 '\0' 后回调 cb(type, seq, payload, len)；
 *   CRC 错误：回调 cb(WIFI_MSG_INVALID, ...) 由上层回 NACK；
 *   帧头/版本/长度任一不合法：丢弃并回到 HEAD0 重新找帧头。 */
void WifiUart_Feed(const uint8_t *data, uint16_t len, WifiUart_FrameCb_t cb)
{
    for (uint16_t i = 0; i < len; i++)
    {
        uint8_t b = data[i];
        switch (s_state)
        {
        case ST_HEAD0:
            if (b == WIFI_FRAME_HEAD0) s_state = ST_HEAD1;
            break;

        case ST_HEAD1:
            if (b == WIFI_FRAME_HEAD1)      s_state = ST_VER;
            else if (b == WIFI_FRAME_HEAD0) s_state = ST_HEAD1; /* 连续 0xAA 时仍可重新对齐 */
            else                            s_state = ST_HEAD0;
            break;

        case ST_VER:
            if (b != WIFI_FRAME_VER) { s_state = ST_HEAD0; break; }
            s_rx_buf[0] = b;
            s_state = ST_TYPE;
            break;

        case ST_TYPE:
            s_rx_buf[1] = b;
            s_type = b;
            s_state = ST_SEQ_H;
            break;

        case ST_SEQ_H:
            s_rx_buf[2] = b;
            s_seq = (uint16_t)((uint16_t)b << 8);
            s_state = ST_SEQ_L;
            break;

        case ST_SEQ_L:
            s_rx_buf[3] = b;
            s_seq |= b;
            s_state = ST_LEN_H;
            break;

        case ST_LEN_H:
            s_rx_buf[4] = b;
            s_len = (uint16_t)((uint16_t)b << 8);
            s_state = ST_LEN_L;
            break;

        case ST_LEN_L:
            s_rx_buf[5] = b;
            s_len |= b;
            if (s_len > WIFI_FRAME_MAX_PAYLOAD)
            {
                s_state = ST_HEAD0;     /* 长度越界：丢弃并重新找帧头 */
                break;
            }
            s_rx_pos = 0;
            s_state = (s_len > 0) ? ST_PAYLOAD : ST_CRC_L;
            break;

        case ST_PAYLOAD:
            s_rx_buf[6 + s_rx_pos] = b;
            s_rx_pos++;
            if (s_rx_pos >= s_len) s_state = ST_CRC_L;
            break;

        case ST_CRC_L:
            s_crc = b;
            s_state = ST_CRC_H;
            break;

        case ST_CRC_H:
        {
            s_crc |= (uint16_t)((uint16_t)b << 8);
            uint16_t calc = WifiUart_CRC16(s_rx_buf, (uint16_t)(6 + s_len));
            s_state = ST_HEAD0;
            if (calc != s_crc)
            {
                /* CRC 错误：丢弃并通知上层回 NACK */
                if (cb) cb(WIFI_MSG_INVALID, s_seq, NULL, 0);
                break;
            }
            s_rx_buf[6 + s_len] = '\0';
            if (cb) cb(s_type, s_seq, &s_rx_buf[6], s_len);
            break;
        }

        default:
            s_state = ST_HEAD0;
            break;
        }
    }
}
