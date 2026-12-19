#include "BSP_light.h"
#include "APP_light.h"

// ============================================================================
// 光照传感器驱动部分 (单通道模式: IN10(PC0) + DMA2_Stream0)
// ============================================================================

/* 全局变量，DMA 会把 ADC 转换结果持续搬运到这里 */
static volatile uint16_t Light_ADC_Value = 0;

void LightSensor_ADC_DMA_Init(void)
{
    /* 1. 开启 GPIO、ADC 和 DMA 时钟 (只留 GPIOC) */
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE);
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_DMA2, ENABLE);

    GPIO_InitTypeDef GPIO_InitStruct;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_AN;
    GPIO_InitStruct.GPIO_PuPd = GPIO_PuPd_NOPULL;

    /* 2. 初始化 PC0 (Channel 10) */
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_0;
    GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* 3. DMA 配置 */
    DMA_DeInit(DMA2_Stream0);
    DMA_InitTypeDef DMA_InitStruct;
    DMA_InitStruct.DMA_Channel = DMA_Channel_0;
    DMA_InitStruct.DMA_PeripheralBaseAddr = (uint32_t)&ADC1->DR;
    DMA_InitStruct.DMA_Memory0BaseAddr = (uint32_t)&Light_ADC_Value; // 指向单一变量地址
    DMA_InitStruct.DMA_DIR = DMA_DIR_PeripheralToMemory;
    DMA_InitStruct.DMA_BufferSize = 1;                               // 只搬运 1 个数据
    DMA_InitStruct.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    DMA_InitStruct.DMA_MemoryInc = DMA_MemoryInc_Disable;            // 关闭内存递增 (一直往同一个变量里写)
    DMA_InitStruct.DMA_PeripheralDataSize = DMA_PeripheralDataSize_HalfWord;
    DMA_InitStruct.DMA_MemoryDataSize = DMA_MemoryDataSize_HalfWord;
    DMA_InitStruct.DMA_Mode = DMA_Mode_Circular;                     // 循环搬运
    DMA_InitStruct.DMA_Priority = DMA_Priority_High;
    DMA_InitStruct.DMA_FIFOMode = DMA_FIFOMode_Disable;
    DMA_InitStruct.DMA_FIFOThreshold = DMA_FIFOThreshold_HalfFull;
    DMA_InitStruct.DMA_MemoryBurst = DMA_MemoryBurst_Single;
    DMA_InitStruct.DMA_PeripheralBurst = DMA_PeripheralBurst_Single;
    DMA_Init(DMA2_Stream0, &DMA_InitStruct);

    DMA_Cmd(DMA2_Stream0, ENABLE);

    /* 4. ADC 公共配置 */
    ADC_CommonInitTypeDef ADC_CommonInitStruct;
    ADC_CommonInitStruct.ADC_Mode = ADC_Mode_Independent;
    ADC_CommonInitStruct.ADC_Prescaler = ADC_Prescaler_Div4;
    ADC_CommonInitStruct.ADC_DMAAccessMode = ADC_DMAAccessMode_Disabled;
    ADC_CommonInitStruct.ADC_TwoSamplingDelay = ADC_TwoSamplingDelay_5Cycles;
    ADC_CommonInit(&ADC_CommonInitStruct);

    /* 5. ADC 核心配置 */
    ADC_InitTypeDef ADC_InitStruct;
    ADC_InitStruct.ADC_Resolution = ADC_Resolution_12b;
    ADC_InitStruct.ADC_ScanConvMode = DISABLE;               // 只有 1 个通道，关闭扫描模式
    ADC_InitStruct.ADC_ContinuousConvMode = ENABLE;
    ADC_InitStruct.ADC_ExternalTrigConvEdge = ADC_ExternalTrigConvEdge_None;
    ADC_InitStruct.ADC_ExternalTrigConv = ADC_ExternalTrigConv_T1_CC1;
    ADC_InitStruct.ADC_DataAlign = ADC_DataAlign_Right;
    ADC_InitStruct.ADC_NbrOfConversion = 1;                  // 只有 1 个转换
    ADC_Init(ADC1, &ADC_InitStruct);

    /* 6. 安排扫描顺序 (Rank) 和采样时间 */
    // Rank 1: 采集 PC0 (Channel 10)
    ADC_RegularChannelConfig(ADC1, ADC_Channel_10, 1, ADC_SampleTime_480Cycles);

    ADC_DMARequestAfterLastTransferCmd(ADC1, ENABLE);
    ADC_DMACmd(ADC1, ENABLE);

    ADC_Cmd(ADC1, ENABLE);
    ADC_SoftwareStartConv(ADC1);
}

/* ============================================================================
// 提取数据的 API 函数
// ============================================================================ */

/* 获取光照传感器的 ADC 原始值 */
uint16_t LightSensor_GetRawADC(void)
{
    return Light_ADC_Value;
}

/* 获取光照百分比 */
float LightSensor_GetPercent(void)
{
    return (Light_ADC_Value / 4095.0f) * 100.0f;
}

const LIGHT_TypeDef LIGHT_Struct = {
    .Init = LightSensor_ADC_DMA_Init,
    .GetRaw = LightSensor_GetRawADC,
    .GetPercent = LightSensor_GetPercent
};
