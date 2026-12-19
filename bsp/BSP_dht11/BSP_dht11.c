#include "BSP_dht11.h"
#include "APP_dht11.h"

/* 引入 FreeRTOS，使用延时和临界区保护 */
#include "FreeRTOS.h"
#include "task.h"

// ============================================================================
// DHT11 驱动（单总线 + DWT 周期计数器微秒计时）
// 时序依据《DHT11 说明书》（2022-12）表 7：
//   起始信号低电平 18~30ms；响应低 78~88us + 高 80~92us
//   数据位：50~58us 低 + 23~27us 高 = 0；50~58us 低 + 68~74us 高 = 1
//   两次通信最小间隔 2s；上电后至少等待 2s 再读取
// ============================================================================

#define DHT11_SAMPLE_INTERVAL_MS   2000u    /* 两次通信最小间隔 2s */
#define DHT11_START_LOW_MS         20u      /* 起始信号：拉低 20ms（18~30ms 之间） */

#define DHT11_RESPONSE_TIMEOUT_US  200u     /* 等待响应电平的超时 */
#define DHT11_BIT_WAIT_US          120u     /* 等待位起始上升沿 / 高电平结束的超时 */
#define DHT11_BIT1_MIN_US          45u      /* 高电平 >45us 判为 1（0 约 24us，1 约 71us） */

static float s_last_temp = 0.0f;
static float s_last_humi = 0.0f;
static uint8_t s_has_data = 0;
static uint8_t s_first_call = 1;
static TickType_t s_last_read_tick = 0;

/* 诊断：最近一次失败原因码 + 原始 5 字节（详见 BSP_dht11.h 顶部说明） */
volatile uint8_t g_dht11_err = 0;
volatile uint8_t g_dht11_raw[5] = {0, 0, 0, 0, 0};

#define DHT11_DQ_LOW()      GPIO_ResetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN)
#define DHT11_DQ_HIGH()     GPIO_SetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN)
#define DHT11_DQ_READ()     GPIO_ReadInputDataBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN)

static inline uint32_t DHT11_UsToCycles(uint32_t us)
{
    return us * (SystemCoreClock / 1000000u);
}

/* 开漏输出模式：写 0 拉低总线，写 1 释放总线（由上拉电阻拉高） */
static void DHT11_Pin_Output(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;
    GPIO_InitStruct.GPIO_Pin = DHT11_GPIO_PIN;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_InitStruct.GPIO_OType = GPIO_OType_OD;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);
}

/* 上拉输入模式：释放总线并读取传感器电平 */
static void DHT11_Pin_Input(void)
{
    GPIO_InitTypeDef GPIO_InitStruct;
    GPIO_InitStruct.GPIO_Pin = DHT11_GPIO_PIN;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IN;
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStruct);
}

static void DHT11_DWT_Init(void)
{
    /* 打开 DWT 周期计数器：1us = SystemCoreClock/1000000 个周期 */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void DHT11_Init(void)
{
    RCC_AHB1PeriphClockCmd(DHT11_GPIO_CLK, ENABLE);

    /* 空闲状态：开漏输出高电平，释放总线 */
    DHT11_Pin_Output();
    DHT11_DQ_HIGH();

    DHT11_DWT_Init();

    s_first_call = 1;
    s_has_data = 0;
    s_last_read_tick = 0;
}

/* 等待总线到达指定电平，超时返回 0 */
static uint8_t DHT11_WaitLevel(uint8_t level, uint32_t timeout_cycles)
{
    uint32_t start = DWT->CYCCNT;
    while(DHT11_DQ_READ() != level)
    {
        if((uint32_t)(DWT->CYCCNT - start) > timeout_cycles)
            return 0;
    }
    return 1;
}

/* 读取 1 个字节（高位在前）：每位 = 约 54us 低电平 + 高电平(0 约 24us / 1 约 71us) */
static uint8_t DHT11_ReadByte(uint8_t *byte)
{
    uint8_t i;
    uint8_t value = 0;
    uint32_t cycles_per_us = SystemCoreClock / 1000000u;

    for(i = 0; i < 8; i++)
    {
        /* 等待本位的低电平结束（上升沿） */
        if(!DHT11_WaitLevel(1, DHT11_UsToCycles(DHT11_BIT_WAIT_US)))
            return 0;

        /* 测量高电平持续时间 */
        uint32_t start = DWT->CYCCNT;
        if(!DHT11_WaitLevel(0, DHT11_UsToCycles(DHT11_BIT_WAIT_US)))
            return 0;
        uint32_t high_us = (uint32_t)(DWT->CYCCNT - start) / cycles_per_us;

        value <<= 1;
        if(high_us > DHT11_BIT1_MIN_US)
            value |= 0x01;
    }

    *byte = value;
    return 1;
}

/* 发起一次完整通信并读取 5 个字节（湿度高/低、温度高/低、校验） */
static uint8_t DHT11_ReadRaw(uint8_t data[5])
{
    uint8_t i;
    uint8_t ok = 0;
    uint8_t idle_low = 0;

    /* 0. 起始前先看总线空闲电平：输入上拉，正常应读回高电平。
     *    若为空闲低电平 → 没上拉 / 线被拉死 / 传感器供电异常，记下原因码，
     *    但起始信号照发（把传感器状态机拉回来），后续若读成功会把原因码清掉 */
    DHT11_Pin_Input();
    if(DHT11_DQ_READ() == Bit_RESET)
    {
        idle_low = 1;
        g_dht11_err = 1;
    }

    /* 1. 主机起始信号：拉低 20ms */
    DHT11_Pin_Output();
    DHT11_DQ_LOW();
    vTaskDelay(pdMS_TO_TICKS(DHT11_START_LOW_MS));

    /* 2. 先关中断、再释放总线：从释放到采样全程不被中断/调度打断 */
    taskENTER_CRITICAL();
    DHT11_Pin_Input();

    do
    {
        /* 传感器应答：低电平 ~83us，随后高电平 ~87us */
        if(!DHT11_WaitLevel(0, DHT11_UsToCycles(DHT11_RESPONSE_TIMEOUT_US))) { if(!idle_low) g_dht11_err = 2; break; } /* 等待应答低电平 */
        if(!DHT11_WaitLevel(1, DHT11_UsToCycles(DHT11_RESPONSE_TIMEOUT_US))) { if(!idle_low) g_dht11_err = 3; break; } /* 应答低电平结束 */
        if(!DHT11_WaitLevel(0, DHT11_UsToCycles(DHT11_RESPONSE_TIMEOUT_US))) { if(!idle_low) g_dht11_err = 4; break; } /* 应答高电平结束 */

        /* 3. 连续读取 40bit 数据（高位在前） */
        for(i = 0; i < 5; i++)
        {
            if(!DHT11_ReadByte(&data[i]))
            {
                if(!idle_low) g_dht11_err = 5;
                break;
            }
        }
        if(i == 5)
        {
            ok = 1;
            g_dht11_err = 0;   /* 读取成功：清掉空闲低电平的提示 */
        }
    } while(0);

    taskEXIT_CRITICAL();

    /* 4. 恢复空闲状态：开漏输出高电平，释放总线 */
    DHT11_Pin_Output();
    DHT11_DQ_HIGH();

    return ok;
}

uint8_t DHT11_GetTempHumi(float *temp, float *humi)
{
    uint8_t raw[5];
    uint8_t i;
    TickType_t now = xTaskGetTickCount();

    /* 上电后至少等待 2s 再进行首次通信：第一次调用只记录起始时间 */
    if(s_first_call)
    {
        s_first_call = 0;
        s_last_read_tick = now;
        return 0;
    }

    /* 两次通信间隔不得小于 2s：未到期直接返回上一次的有效缓存值 */
    if((now - s_last_read_tick) < pdMS_TO_TICKS(DHT11_SAMPLE_INTERVAL_MS))
    {
        if(s_has_data)
        {
            *temp = s_last_temp;
            *humi = s_last_humi;
            return 1;
        }
        return 0;
    }
    s_last_read_tick = now;

    g_dht11_err = 0;
    for(i = 0; i < 5; i++) g_dht11_raw[i] = 0;

    if(!DHT11_ReadRaw(raw))
        return 0;

    for(i = 0; i < 5; i++) g_dht11_raw[i] = raw[i];

    /* 校验：前 4 字节之和的低 8 位 == 校验字节 */
    if((uint8_t)(raw[0] + raw[1] + raw[2] + raw[3]) != raw[4])
    {
        g_dht11_err = 6;
        return 0;
    }

    /* 湿度：整数 + 小数（×0.1）；温度低字节 bit7 为符号位，bit6~0 为小数 */
    float humi_val = (float)raw[0] + (float)raw[1] * 0.1f;
    float temp_val = (float)raw[2] + (float)(raw[3] & 0x7F) * 0.1f;
    if(raw[3] & 0x80)
        temp_val = -temp_val;

    s_last_humi = humi_val;
    s_last_temp = temp_val;
    s_has_data = 1;

    *humi = humi_val;
    *temp = temp_val;
    return 1;
}

const DHT11_TypeDef DHT11_Struct = {
    .Init = DHT11_Init,
    .Data = DHT11_GetTempHumi
};
