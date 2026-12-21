#include "app_downlink.h"
#include "app_uplink.h"
#include "bsp_wifi_uart.h"
#include "APP_relay.h"
#include "BSP_relay.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/*
 * app_downlink.c —— 下行帧处理（ESP32 -> STM32）
 *   0x81 执行器指令：{"cmd_id","ch"(1~5 单路 / 0 全部),"action"(on/off/toggle),"duration_ms"}
 *        执行后必回 0x03 ACK；成功时再补一帧 0x04 执行结果。
 *        duration_ms > 0 时到点自动 Off（最长按 24h 截断）。
 *   0x82 时间同步：{"ts":Unix 秒} -> Uplink_SetTime()
 *   0x83 配置下发：{"report_ms","heartbeat_ms"} -> 改上报/心跳周期并回 ACK
 *   0x84 心跳应答：刷新链路保活（已在收到有效帧时完成）；payload 的 mode 字段同步屏幕模式开关
 *   未知类型 / CRC 错误帧：回 NACK（result=3）
 *
 * 注意：payload 由 bsp_wifi_uart 的接收状态机在末尾补 '\0'，可直接按 C 字符串解析；
 *       解析函数里的最简 JSON 扫描只支持顶层字段（不支持嵌套/数组，转义处理有限），
 *       对协议约定的几个固定字段足够，不要在别处复用。
 */

#define DOWNLINK_RESULT_OK        0   /* 成功 */
#define DOWNLINK_RESULT_BAD_CH    1   /* 通道非法 */
#define DOWNLINK_RESULT_FAIL      2   /* 执行失败 */
#define DOWNLINK_RESULT_UNKNOWN   3   /* 未知指令 / 非法帧 */

#define DOWNLINK_DURATION_MAX_MS  86400000L  /* 定时最长 24h */
#define DOWNLINK_DURATION_CLAMP(v)  do { if ((v) < 0) (v) = 0; \
                                         if ((v) > DOWNLINK_DURATION_MAX_MS) (v) = DOWNLINK_DURATION_MAX_MS; } while (0)

static TickType_t s_auto_off_tick[RELAY_COUNT];
static uint8_t    s_auto_off_armed[RELAY_COUNT];

/* ESP32 上报的运行模式（0x84 心跳应答的 mode 字段）：-1 未知 / 0 cloud / 1 ai */
static int8_t s_esp_mode = -1;

/* ---------- 最小化 JSON 字段扫描（payload 已 NUL 结尾） ---------- */

static const char *json_find_value(const char *json, const char *key)
{
    char pat[40];
    if (strlen(key) > 30) return NULL;
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (p == NULL) return NULL;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') return NULL;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    return p;
}

static int json_get_int(const char *json, const char *key, long *out)
{
    const char *p = json_find_value(json, key);
    if (p == NULL) return 0;
    char *end = NULL;
    long v = strtol(p, &end, 10);
    if (end == p) return 0;
    *out = v;
    return 1;
}

static int json_get_str(const char *json, const char *key, char *out, uint16_t out_size)
{
    const char *p = json_find_value(json, key);
    if (p == NULL || *p != '"' || out_size == 0) return 0;
    p++;
    uint16_t i = 0;
    while (*p != '\0' && *p != '"' && i < (uint16_t)(out_size - 1))
    {
        if (*p == '\\' && p[1] != '\0') p++;
        out[i++] = *p++;
    }
    out[i] = '\0';
    return 1;
}

static void apply_channel(uint8_t index, const char *action)
{
    if (strcmp(action, "on") == 0)          RELAY_Struct.On(index);
    else if (strcmp(action, "off") == 0)    RELAY_Struct.Off(index);
    else if (strcmp(action, "toggle") == 0) RELAY_Struct.Toggle(index);
}

/* 处理 0x81 执行器指令。
 * ch：1~5 单路，0 表示全部 5 路；其他值 → BAD_CH。
 * action：仅 on/off/toggle，其他 → UNKNOWN。
 * duration_ms：<0 按 0（保持）处理，>24h 截断为 24h；仅 on/toggle 会启动定时自动 Off。 */
static void handle_cmd(uint16_t seq, const char *json)
{
    char cmd_id[64] = {0};
    char action[16] = {0};
    long ch = -1;
    long duration_ms = 0;

    json_get_str(json, "cmd_id", cmd_id, sizeof(cmd_id));
    json_get_str(json, "action", action, sizeof(action));
    json_get_int(json, "ch", &ch);
    json_get_int(json, "duration_ms", &duration_ms);

    int result = DOWNLINK_RESULT_OK;
    if (strcmp(action, "on") != 0 &&
        strcmp(action, "off") != 0 &&
        strcmp(action, "toggle") != 0)
    {
        result = DOWNLINK_RESULT_UNKNOWN;
    }
    else if (ch < 0 || ch > (long)RELAY_COUNT)
    {
        result = DOWNLINK_RESULT_BAD_CH;
    }

    uint32_t state = 0;
    if (result == DOWNLINK_RESULT_OK)
    {
        TickType_t now = xTaskGetTickCount();
        uint8_t start = (ch == 0) ? 0 : (uint8_t)(ch - 1);
        uint8_t end   = (ch == 0) ? (uint8_t)RELAY_COUNT : (uint8_t)ch;

        DOWNLINK_DURATION_CLAMP(duration_ms);

        for (uint8_t i = start; i < end; i++)
        {
            apply_channel(i, action);
            if (strcmp(action, "off") == 0)
            {
                s_auto_off_armed[i] = 0;
            }
            else if (duration_ms > 0)
            {
                s_auto_off_tick[i] = now + pdMS_TO_TICKS((uint32_t)duration_ms);
                s_auto_off_armed[i] = 1;
            }
        }

        state = (ch == 0) ? (uint32_t)Uplink_GetRelayBitmap()
                          : (uint32_t)RELAY_Struct.Get((uint8_t)(ch - 1));
    }

    /* 每条下行指令必回 ACK（含结果码） */
    Uplink_SendAck(seq, cmd_id, result);
    /* 执行成功再补一帧执行结果（通道、最终状态、时间戳） */
    if (result == DOWNLINK_RESULT_OK)
    {
        Uplink_SendExecResult(cmd_id, (uint8_t)ch, action, result, state);
    }
}

void Downlink_Init(void)
{
    memset(s_auto_off_armed, 0, sizeof(s_auto_off_armed));
    memset(s_auto_off_tick, 0, sizeof(s_auto_off_tick));
    s_esp_mode = -1;
}

int8_t Downlink_GetEspMode(void)
{
    return s_esp_mode;
}

/* 帧回调入口：payload 已由 bsp_wifi_uart 补齐 '\0'，len 不再单独使用 */
void Downlink_OnFrame(uint8_t type, uint16_t seq,
                      const uint8_t *payload, uint16_t len)
{
    const char *json = (const char *)payload;
    (void)len;

    if (type == WIFI_MSG_INVALID)
    {
        /* CRC 错误 / 非法帧：丢弃并回 NACK */
        Uplink_SendAck(seq, "", DOWNLINK_RESULT_UNKNOWN);
        return;
    }
    if (json == NULL) json = "";

    switch (type)
    {
    case WIFI_MSG_CMD:
        handle_cmd(seq, json);
        break;

    case WIFI_MSG_TIME_SYNC:
    {
        long ts = 0;
        if (json_get_int(json, "ts", &ts) && ts > 0)
        {
            Uplink_SetTime((uint32_t)ts);
        }
        break;
    }

    case WIFI_MSG_CONFIG:
    {
        long v = 0;
        if (json_get_int(json, "report_ms", &v))    Uplink_SetReportPeriod((uint32_t)v);
        if (json_get_int(json, "heartbeat_ms", &v)) Uplink_SetHeartbeatPeriod((uint32_t)v);
        Uplink_SendAck(seq, "", DOWNLINK_RESULT_OK);
        break;
    }

    case WIFI_MSG_HB_ACK:
    {
        /* 链路保活已在收到有效帧时完成；payload 里的 mode（0=cloud 1=ai）用于同步屏幕模式开关。
         * 0x05 刚发出时可能先到一条旧心跳 0x02 的回包（ESP32 尚未处理 0x05），由 Uplink_CheckEspModeReport 过滤 */
        long v = 0;
        if (json_get_int(json, "mode", &v))
        {
            uint8_t m = (v != 0) ? 1u : 0u;
            if (Uplink_CheckEspModeReport(m)) s_esp_mode = (int8_t)m;
        }
        break;
    }

    default:
        /* 未知类型 / 非下行类型：回 NACK */
        Uplink_SendAck(seq, "", DOWNLINK_RESULT_UNKNOWN);
        break;
    }
}

void Downlink_Process(void)
{
    TickType_t now = xTaskGetTickCount();
    for (uint8_t i = 0; i < RELAY_COUNT; i++)
    {
        if (s_auto_off_armed[i] && (int32_t)(now - s_auto_off_tick[i]) >= 0)
        {
            s_auto_off_armed[i] = 0;
            RELAY_Struct.Off(i);
            /* 继电器变化会被上行变化检测立刻以 0x01 上报 */
        }
    }
}
