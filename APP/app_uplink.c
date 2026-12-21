/*
 * app_uplink.c —— 上行调度（STM32 -> ESP32）
 *   0x01 传感器数据：周期 5s 上报；数据变化时立即上报（最小间隔 200ms）
 *   0x02 心跳：周期 10s（state/relay/fw/uptime），ESP32 每条都必须回 0x84
 *   0x03 指令 ACK：seq 沿用下行指令帧的 seq
 *   0x04 执行结果：cmd_id / ch / action / result / state
 *   0x05 模式设置：屏幕开关触发，{"mode":0|1}；发出后等相符的 0x84 mode 确认，
 *        1s 超时重发（最多 3 次），重试耗尽后靠心跳 0x84 收敛
 * 链路保活：收到任意有效帧调用 Uplink_NotifyRx()；连续 3 个心跳周期无帧判离线。
 * ts 时间戳来自 0x82 时间同步，未同步前上报 0。
 */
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

/* 0x05 模式设置请求：0xFF=无请求；由屏幕开关事件（UI 任务）写入，Uplink_Process 发出后清零 */
static volatile uint8_t s_mode_req = 0xFF;

/* 0x05 待确认请求（0x05 本身没有 ACK，靠 ESP32 回的 0x84 mode 确认）：
 * 发出后进入 pending（记请求值 + deadline）；收到与请求相符的 0x84 mode 即确认清除；
 * 每次等待 UPLINK_MODE_SET_WAIT_MS（1s）超时未确认 -> 重发 0x05，最多重发 UPLINK_MODE_SET_MAX_RETRY 次；
 * 重试耗尽仍未确认 -> 清 pending（之后任何 0x84 都接受，靠心跳收敛）。
 * 等待期间收到与请求不符的 mode 视为旧心跳应答在途（0x05 之前发出的 0x02 的回包），忽略。 */
#define UPLINK_MODE_SET_WAIT_MS    1000u
#define UPLINK_MODE_SET_MAX_RETRY  3u
static uint8_t    s_mode_pending = 0;        /* 1 = 0x05 已发出、正在等相符的 0x84 确认 */
static uint8_t    s_mode_pending_value = 0;  /* 正在确认的模式：0=cloud 1=ai */
static uint8_t    s_mode_retry = 0;          /* 已重发次数（不含首次发送） */
static TickType_t s_mode_deadline = 0;       /* 下次重发/放弃等待的时刻 */

typedef struct
{
    int     temp_x10;
    int     humi_x10;
    int     soil[3];
    uint8_t human;
    uint8_t relay;
    uint8_t valid;
} uplink_snapshot_t;

/* 上次上报的快照；Uplink_Init 中清零（valid=0），保证启动后第一帧必发 */
static uplink_snapshot_t s_last_sent;

static char s_json[320];

/* 5 路继电器状态位图：bit0~4 对应继电器1~5（1=吸合）。app_downlink 也复用此函数 */
uint8_t Uplink_GetRelayBitmap(void)
{
    uint8_t mask = 0;
    for (uint8_t i = 0; i < RELAY_COUNT; i++)
    {
        if (RELAY_Struct.Get(i)) mask |= (uint8_t)(1u << i);
    }
    return mask;
}

/* 采集一次传感器快照（变化检测与上报内容共用同一份数据） */
static void snapshot_take(uplink_snapshot_t *s)
{
    s->temp_x10 = (int)(g_env_temp * 10.0f);
    s->humi_x10 = (int)(g_env_humi * 10.0f);
    s->soil[0] = (int)g_env_soil[0];
    s->soil[1] = (int)g_env_soil[1];
    s->soil[2] = (int)g_env_soil[2];
    s->human = (uint8_t)g_env_human;
    s->relay = Uplink_GetRelayBitmap();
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

/* 由快照生成 0x01 传感器帧 JSON（数值与变化检测使用同一份快照） */
static void build_sensor_json(const uplink_snapshot_t *s, char *buf, uint16_t size)
{
    int t_int = s->temp_x10 / 10;
    int t_dec = s->temp_x10 % 10;
    if (t_dec < 0) t_dec = -t_dec;

    int h_int = s->humi_x10 / 10;
    int h_dec = s->humi_x10 % 10;
    if (h_dec < 0) h_dec = -h_dec;

    uint8_t human = s->human;

    snprintf(buf, size,
        "{\"ts\":%lu,\"dev\":\"%s\",\"sensors\":{\"temp\":%d.%d,\"humi\":%d.%d,"
        "\"soil1\":%d,\"soil2\":%d,\"soil3\":%d,"
        "\"human\":%d,\"human1\":%d,\"human2\":%d},"
        "\"relay\":[%d,%d,%d,%d,%d]}",
        (unsigned long)Uplink_GetTime(), APP_DEV_NAME,
        t_int, t_dec, h_int, h_dec,
        s->soil[0], s->soil[1], s->soil[2],
        (int)human, (int)(human & 0x01u), (int)((human >> 1) & 0x01u),
        (int)((s->relay >> 0) & 0x01u), (int)((s->relay >> 1) & 0x01u),
        (int)((s->relay >> 2) & 0x01u), (int)((s->relay >> 3) & 0x01u),
        (int)((s->relay >> 4) & 0x01u));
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
    s_mode_req = 0xFF;
    s_mode_pending = 0;
    s_mode_pending_value = 0;
    s_mode_retry = 0;
    s_mode_deadline = 0;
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

/* 发送一帧 0x05 模式设置（首次发送与超时重发共用） */
static void send_mode_set(uint8_t mode)
{
    snprintf(s_json, sizeof(s_json), "{\"mode\":%u}", (unsigned int)mode);
    WifiUart_SendFrame(WIFI_MSG_MODE_SET, Uplink_NextSeq(), s_json);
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

    /* 变化上报：数据与上次不同，且距上次上报至少 200ms（防止传感器抖动刷爆串口） */
    int changed = !snapshot_equal(&cur, &s_last_sent);
    int periodic_due = (now - s_last_report_tick) >= pdMS_TO_TICKS(s_report_ms);
    int change_due = changed &&
                     (now - s_last_change_tick) >= pdMS_TO_TICKS(UPLINK_CHANGE_MIN_INTERVAL_MS);

    if (periodic_due || change_due)
    {
        build_sensor_json(&cur, s_json, sizeof(s_json));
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
                 (int)cur.relay, APP_FW_VERSION,
                 (unsigned long)(now / (TickType_t)configTICK_RATE_HZ));
        WifiUart_SendFrame(WIFI_MSG_HEARTBEAT, Uplink_NextSeq(), s_json);
    }

    /* 0x05 模式设置请求（屏幕开关→ESP32）：发出后清除并进入待确认状态 */
    if (s_mode_req != 0xFF)
    {
        uint8_t mode = s_mode_req;
        s_mode_req = 0xFF;
        send_mode_set(mode);
        s_mode_pending = 1;
        s_mode_pending_value = mode;
        s_mode_retry = 0;
        s_mode_deadline = now + pdMS_TO_TICKS(UPLINK_MODE_SET_WAIT_MS);
    }
    else if (s_mode_pending && (int32_t)(now - s_mode_deadline) >= 0)
    {
        /* 等待确认超时：重发 0x05，重试耗尽则放弃等待（之后任何 0x84 都接受） */
        if (s_mode_retry < UPLINK_MODE_SET_MAX_RETRY)
        {
            s_mode_retry++;
            send_mode_set(s_mode_pending_value);
            s_mode_deadline = now + pdMS_TO_TICKS(UPLINK_MODE_SET_WAIT_MS);
        }
        else
        {
            s_mode_pending = 0;
        }
    }
}

/* 记录一次模式设置请求（0=cloud 1=ai），由 Uplink_Process 发出 0x05 帧 */
void Uplink_RequestModeSet(uint8_t mode)
{
    s_mode_req = (mode != 0) ? 1u : 0u;
}

/* 0x84 收到 mode 时调用：返回 1=接受这次上报，0=忽略（0x05 待确认期间的旧 mode） */
uint8_t Uplink_CheckEspModeReport(uint8_t mode)
{
    if (!s_mode_pending) return 1;
    if (mode == s_mode_pending_value)
    {
        s_mode_pending = 0;   /* ESP32 已切到请求的模式：确认 */
        return 1;
    }
    return 0;                 /* 待确认期间与请求不符：在途旧心跳回包，忽略 */
}

/* 是否有 0x05 模式请求在途（已排队未发 / 已发出待确认 / 重试中） */
uint8_t Uplink_IsModePending(void)
{
    return (s_mode_req != 0xFF || s_mode_pending) ? 1u : 0u;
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
