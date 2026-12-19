#include "app_uplink.h"
#include "bsp_wifi_uart.h"
#include "APP_relay.h"
#include "BSP_relay.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>
#include <string.h>

/* 传感器数据由 vTaskSensor 写在 freertos_app.c 的全局变量里 */
extern volatile float   g_env_temp;
extern volatile float   g_env_humi;
extern volatile float   g_env_soil[3];
extern volatile uint8_t g_env_human;      /* bit0 = SR501-1, bit1 = SR501-2 */

#define UPLINK_DEFAULT_REPORT_MS       5000u
#define UPLINK_DEFAULT_HEARTBEAT_MS    10000u
#define UPLINK_CHANGE_MIN_INTERVAL_MS  200u
#define UPLINK_REPORT_MIN_MS           500u
#define UPLINK_REPORT_MAX_MS           600000u
#define UPLINK_HB_MIN_MS               1000u
#define UPLINK_HB_MAX_MS               600000u

static uint16_t s_seq = 0;
static uint32_t s_report_ms = UPLINK_DEFAULT_REPORT_MS;
static uint32_t s_heartbeat_ms = UPLINK_DEFAULT_HEARTBEAT_MS;

static TickType_t s_last_report_tick = 0;
static TickType_t s_last_heartbeat_tick = 0;
static TickType_t s_last_change_tick = 0;
static TickType_t s_last_rx_tick = 0;
static uint8_t s_link_online = 0;
static uint8_t s_ever_online = 0;   /* 曾经收到过有效帧（用于区分 未连接 / 已断开） */
static uint8_t s_started = 0;

static uint32_t s_time_base = 0;
static TickType_t s_time_tick = 0;
static uint8_t s_time_valid = 0;

typedef struct
{
    int     temp_x10;
    int     humi_x10;
    int     soil[3];
    uint8_t human;
    uint8_t relay;
    uint8_t valid;
} uplink_snapshot_t;

static uplink_snapshot_t s_last_sent;

static char s_json[320];

static uint8_t relay_bitmap(void)
{
    uint8_t mask = 0;
    for (uint8_t i = 0; i < RELAY_COUNT; i++)
    {
        if (RELAY_Struct.Get(i)) mask |= (uint8_t)(1u << i);
    }
    return mask;
}

static void snapshot_take(uplink_snapshot_t *s)
{
    s->temp_x10 = (int)(g_env_temp * 10.0f);
    s->humi_x10 = (int)(g_env_humi * 10.0f);
    s->soil[0] = (int)g_env_soil[0];
    s->soil[1] = (int)g_env_soil[1];
    s->soil[2] = (int)g_env_soil[2];
    s->human = (uint8_t)g_env_human;
    s->relay = relay_bitmap();
    s->valid = 1;
}

static int snapshot_equal(const uplink_snapshot_t *a, const uplink_snapshot_t *b)
{
    if (a->valid != b->valid) return 0;
    if (a->temp_x10 != b->temp_x10) return 0;
    if (a->humi_x10 != b->humi_x10) return 0;
    if (a->soil[0] != b->soil[0]) return 0;
    if (a->soil[1] != b->soil[1]) return 0;
    if (a->soil[2] != b->soil[2]) return 0;
    if (a->human != b->human) return 0;
    if (a->relay != b->relay) return 0;
    return 1;
}

static void build_sensor_json(char *buf, uint16_t size)
{
    int t10 = (int)(g_env_temp * 10.0f);
    int t_int = t10 / 10;
    int t_dec = t10 % 10;
    if (t_dec < 0) t_dec = -t_dec;

    int h10 = (int)(g_env_humi * 10.0f);
    int h_int = h10 / 10;
    int h_dec = h10 % 10;
    if (h_dec < 0) h_dec = -h_dec;

    uint8_t rb = relay_bitmap();
    uint8_t human = (uint8_t)g_env_human;

    snprintf(buf, size,
        "{\"ts\":%lu,\"dev\":\"%s\",\"sensors\":{\"temp\":%d.%d,\"humi\":%d.%d,"
        "\"soil1\":%d,\"soil2\":%d,\"soil3\":%d,"
        "\"human\":%d,\"human1\":%d,\"human2\":%d},"
        "\"relay\":[%d,%d,%d,%d,%d]}",
        (unsigned long)Uplink_GetTime(), APP_DEV_NAME,
        t_int, t_dec, h_int, h_dec,
        (int)g_env_soil[0], (int)g_env_soil[1], (int)g_env_soil[2],
        (int)human, (int)(human & 0x01u), (int)((human >> 1) & 0x01u),
        (int)((rb >> 0) & 0x01u), (int)((rb >> 1) & 0x01u),
        (int)((rb >> 2) & 0x01u), (int)((rb >> 3) & 0x01u),
        (int)((rb >> 4) & 0x01u));
}

void Uplink_Init(void)
{
    s_seq = 0;
    s_report_ms = UPLINK_DEFAULT_REPORT_MS;
    s_heartbeat_ms = UPLINK_DEFAULT_HEARTBEAT_MS;
    s_last_report_tick = 0;
    s_last_heartbeat_tick = 0;
    s_last_change_tick = 0;
    s_last_rx_tick = 0;
    s_link_online = 0;
    s_ever_online = 0;
    s_started = 0;
    s_time_base = 0;
    s_time_tick = 0;
    s_time_valid = 0;
    memset(&s_last_sent, 0, sizeof(s_last_sent));
}

uint16_t Uplink_NextSeq(void)
{
    s_seq++;
    return s_seq;
}

void Uplink_NotifyRx(void)
{
    s_last_rx_tick = xTaskGetTickCount();
    s_link_online = 1;
    s_ever_online = 1;
}

uint8_t Uplink_IsOnline(void)
{
    return s_link_online;
}

uint8_t Uplink_GetLinkState(void)
{
    if (s_link_online) return 1;
    return s_ever_online ? 2 : 0;
}

void Uplink_SetTime(uint32_t unix_ts)
{
    s_time_base = unix_ts;
    s_time_tick = xTaskGetTickCount();
    s_time_valid = 1;
}

uint32_t Uplink_GetTime(void)
{
    if (!s_time_valid) return 0;
    TickType_t elapsed = xTaskGetTickCount() - s_time_tick;
    return s_time_base + (uint32_t)(elapsed / (TickType_t)configTICK_RATE_HZ);
}

void Uplink_SetReportPeriod(uint32_t ms)
{
    if (ms < UPLINK_REPORT_MIN_MS) ms = UPLINK_REPORT_MIN_MS;
    if (ms > UPLINK_REPORT_MAX_MS) ms = UPLINK_REPORT_MAX_MS;
    s_report_ms = ms;
}

void Uplink_SetHeartbeatPeriod(uint32_t ms)
{
    if (ms < UPLINK_HB_MIN_MS) ms = UPLINK_HB_MIN_MS;
    if (ms > UPLINK_HB_MAX_MS) ms = UPLINK_HB_MAX_MS;
    s_heartbeat_ms = ms;
}

void Uplink_Process(void)
{
    TickType_t now = xTaskGetTickCount();

    if (!s_started)
    {
        s_started = 1;
        s_last_report_tick = now;
        s_last_heartbeat_tick = now;
        s_last_change_tick = now;
    }

    /* 连续 3 个心跳周期没收到任何有效帧 -> 链路断开 */
    if (s_link_online &&
        (now - s_last_rx_tick) > pdMS_TO_TICKS(3u * s_heartbeat_ms))
    {
        s_link_online = 0;
    }

    uplink_snapshot_t cur;
    snapshot_take(&cur);

    int changed = !snapshot_equal(&cur, &s_last_sent);
    int periodic_due = (now - s_last_report_tick) >= pdMS_TO_TICKS(s_report_ms);
    int change_due = changed &&
                     (now - s_last_change_tick) >= pdMS_TO_TICKS(UPLINK_CHANGE_MIN_INTERVAL_MS);

    if (periodic_due || change_due)
    {
        build_sensor_json(s_json, sizeof(s_json));
        WifiUart_SendFrame(WIFI_MSG_SENSOR, Uplink_NextSeq(), s_json);
        s_last_report_tick = now;
        s_last_change_tick = now;
        s_last_sent = cur;
    }

    if ((now - s_last_heartbeat_tick) >= pdMS_TO_TICKS(s_heartbeat_ms))
    {
        s_last_heartbeat_tick = now;
        snprintf(s_json, sizeof(s_json),
                 "{\"state\":1,\"relay\":%d,\"fw\":\"%s\",\"uptime\":%lu}",
                 (int)relay_bitmap(), APP_FW_VERSION,
                 (unsigned long)(now / (TickType_t)configTICK_RATE_HZ));
        WifiUart_SendFrame(WIFI_MSG_HEARTBEAT, Uplink_NextSeq(), s_json);
    }
}

void Uplink_SendAck(uint16_t seq, const char *cmd_id, int result)
{
    char buf[96];
    if (cmd_id == NULL) cmd_id = "";
    snprintf(buf, sizeof(buf),
             "{\"cmd_id\":\"%s\",\"result\":%d}", cmd_id, result);
    /* ACK 帧序号沿用下行指令帧的 seq，便于 ESP32 按序号匹配 */
    WifiUart_SendFrame(WIFI_MSG_ACK, seq, buf);
}

void Uplink_SendExecResult(const char *cmd_id, uint8_t ch, const char *action,
                           int result, uint32_t state)
{
    char buf[144];
    if (cmd_id == NULL) cmd_id = "";
    if (action == NULL) action = "";
    snprintf(buf, sizeof(buf),
             "{\"ts\":%lu,\"cmd_id\":\"%s\",\"ch\":%u,\"action\":\"%s\","
             "\"result\":%d,\"state\":%lu}",
             (unsigned long)Uplink_GetTime(), cmd_id, (unsigned int)ch,
             action, result, (unsigned long)state);
    WifiUart_SendFrame(WIFI_MSG_EXEC_RESULT, Uplink_NextSeq(), buf);
}
