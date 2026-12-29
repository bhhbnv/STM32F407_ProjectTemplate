#include "bsp_soilHumidity.h"
#include "app_soilHumidity.h"

/* ============================================================================
// 土壤湿度驱动 (三路: PA1/IN1, PC0/IN10, PC3/IN13)
// 探头: 电容式土壤湿度传感器 v2.0 (TELESKY MK011169 / HW-390)
//       三线 GND/VCC/AOUT，VCC 3.3V 供电（本板除继电器外传感器统一 3.3V），AOUT 0~3.0V，越湿输出越低
// ADC1 扫描模式 + 连续转换 + DMA2_Stream0 循环搬运，DMA 缓冲区固定保存三路最新值
// ============================================================================ */

/* 全局变量，DMA 会把三路 ADC 转换结果持续搬运到这里：下标 0/1/2 对应三路土壤湿度 */
static volatile uint16_t Soil_ADC_Value[SOIL_CHANNEL_NUM] = {0, 0, 0};

/* 每路两点标定参数：干点(0%) / 湿点(100%) 的 ADC 原始值，改 BSP_SoilHumidity.h 里的宏 */
static const uint16_t soil_cal_dry[SOIL_CHANNEL_NUM] = {SOIL_CAL_DRY_1, SOIL_CAL_DRY_2, SOIL_CAL_DRY_3};
static const uint16_t soil_cal_wet[SOIL_CHANNEL_NUM] = {SOIL_CAL_WET_1, SOIL_CAL_WET_2, SOIL_CAL_WET_3};

/**
 * @brief 初始化 ADC1 扫描 + DMA（三路土壤湿度）
 */
static void ADC_SOILHUMIDITY_Init(void)
{
    /* 1. 使能 GPIO、ADC1 和 DMA2 时钟 */
    RCC_AHB1PeriphClockCmd(RCC_SOILHUMIDITY_GPIO_1 | RCC_SOILHUMIDITY_GPIO_2, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_SOILHUMIDITY_ADC, ENABLE);
    RCC_AHB1PeriphClockCmd(RCC_SOILHUMIDITY_DMA, ENABLE);

    /* 2. GPIO 初始化：三路都配置为模拟模式 (AN) */
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AN;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;

    GPIO_InitStructure.GPIO_Pin = GPIO_SOILHUMIDITY_1;
    GPIO_Init(PORT_SOILHUMIDITY_1, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = GPIO_SOILHUMIDITY_2 | GPIO_SOILHUMIDITY_3;
    GPIO_Init(PORT_SOILHUMIDITY_2, &GPIO_InitStructure);

    /* 3. DMA 配置：ADC1 -> 三路结果数组，循环模式 */
    DMA_DeInit(SOIL_DMA_STREAM);
    DMA_InitTypeDef DMA_InitStruct;
    DMA_InitStruct.DMA_Channel = SOIL_DMA_CHANNEL;
    DMA_InitStruct.DMA_PeripheralBaseAddr = (uint32_t)&ADC1->DR;
    DMA_InitStruct.DMA_Memory0BaseAddr = (uint32_t)Soil_ADC_Value;
    DMA_InitStruct.DMA_DIR = DMA_DIR_PeripheralToMemory;
    DMA_InitStruct.DMA_BufferSize = SOIL_CHANNEL_NUM;
    DMA_InitStruct.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    DMA_InitStruct.DMA_MemoryInc = DMA_MemoryInc_Enable;
    DMA_InitStruct.DMA_PeripheralDataSize = DMA_PeripheralDataSize_HalfWord;
    DMA_InitStruct.DMA_MemoryDataSize = DMA_MemoryDataSize_HalfWord;
    DMA_InitStruct.DMA_Mode = DMA_Mode_Circular;
    DMA_InitStruct.DMA_Priority = DMA_Priority_High;
    DMA_InitStruct.DMA_FIFOMode = DMA_FIFOMode_Disable;
    DMA_InitStruct.DMA_FIFOThreshold = DMA_FIFOThreshold_HalfFull;
    DMA_InitStruct.DMA_MemoryBurst = DMA_MemoryBurst_Single;
    DMA_InitStruct.DMA_PeripheralBurst = DMA_PeripheralBurst_Single;
    DMA_Init(SOIL_DMA_STREAM, &DMA_InitStruct);

    DMA_Cmd(SOIL_DMA_STREAM, ENABLE);

    /* 4. ADC 公共配置 */
    ADC_CommonInitTypeDef ADC_CommonInitStruct;
    ADC_CommonInitStruct.ADC_Mode = ADC_Mode_Independent;
    ADC_CommonInitStruct.ADC_Prescaler = ADC_Prescaler_Div4;
    ADC_CommonInitStruct.ADC_DMAAccessMode = ADC_DMAAccessMode_Disabled;
    ADC_CommonInitStruct.ADC_TwoSamplingDelay = ADC_TwoSamplingDelay_5Cycles;
    ADC_CommonInit(&ADC_CommonInitStruct);

    /* 5. ADC 核心配置：扫描 + 连续转换，3 个转换 */
    ADC_InitTypeDef ADC_InitStruct;
    ADC_InitStruct.ADC_Resolution = ADC_Resolution_12b;
    ADC_InitStruct.ADC_ScanConvMode = ENABLE;
    ADC_InitStruct.ADC_ContinuousConvMode = ENABLE;
    ADC_InitStruct.ADC_ExternalTrigConvEdge = ADC_ExternalTrigConvEdge_None;
    ADC_InitStruct.ADC_ExternalTrigConv = ADC_ExternalTrigConv_T1_CC1;
    ADC_InitStruct.ADC_DataAlign = ADC_DataAlign_Right;
    ADC_InitStruct.ADC_NbrOfConversion = SOIL_CHANNEL_NUM;
    ADC_Init(PORT_ADC, &ADC_InitStruct);

    /* 6. 安排扫描顺序 (Rank) 和采样时间：IN1 -> IN10 -> IN13 */
    ADC_RegularChannelConfig(PORT_ADC, CHANNEL_SOILHUMIDITY_1, 1, ADC_SampleTime_480Cycles);
    ADC_RegularChannelConfig(PORT_ADC, CHANNEL_SOILHUMIDITY_2, 2, ADC_SampleTime_480Cycles);
    ADC_RegularChannelConfig(PORT_ADC, CHANNEL_SOILHUMIDITY_3, 3, ADC_SampleTime_480Cycles);

    ADC_DMARequestAfterLastTransferCmd(PORT_ADC, ENABLE);
    ADC_DMACmd(PORT_ADC, ENABLE);

    ADC_Cmd(PORT_ADC, ENABLE);
    ADC_SoftwareStartConv(PORT_ADC);
}

/**
 * @brief 获取指定通道土壤湿度 ADC 原始值（0~4095，标定用）
 * @param channel 0 = 土壤湿度1(PA1)，1 = 土壤湿度2(PC0)，2 = 土壤湿度3(PC3)
 */
static unsigned int Get_SH_Raw_value_Impl(uint8_t channel)
{
    if(channel >= SOIL_CHANNEL_NUM)
        return 0;

    return (unsigned int)Soil_ADC_Value[channel];
}

/**
 * @brief 获取指定通道土壤湿度百分比（两点线性标定）
 * @param channel 0 = 土壤湿度1(PA1)，1 = 土壤湿度2(PC0)，2 = 土壤湿度3(PC3)
 * @retval 0~100 (%)
 */
static unsigned int Get_SH_Percentage_value_Impl(uint8_t channel)
{
    if(channel >= SOIL_CHANNEL_NUM)
        return 0;

    int32_t raw = (int32_t)Soil_ADC_Value[channel];
    int32_t dry = (int32_t)soil_cal_dry[channel];
    int32_t wet = (int32_t)soil_cal_wet[channel];

    if(wet == dry)
        return 0;

    /* 线性换算：raw == dry → 0%，raw == wet → 100%；干/湿点对调时方向自动反转 */
    int32_t percent = ((raw - dry) * 100) / (wet - dry);

    if(percent < 0) percent = 0;
    if(percent > 100) percent = 100;

    return (unsigned int)percent;
}

/* ========================================================================= */
/* 对象实例化：唯一暴露给 APP 层的结构体 */
/* ========================================================================= */
const SOIL_TypeDef SOIL_Struct = {
    .Init = ADC_SOILHUMIDITY_Init,
    .GetPercent = Get_SH_Percentage_value_Impl,
    .GetRaw = Get_SH_Raw_value_Impl
};
