#ifndef __APP_SOILHUMIDITY_H_
#define __APP_SOILHUMIDITY_H_

#include <stdint.h>
#include <stdbool.h>

/* 土壤湿度对象结构体定义 (OOP 封装) */
typedef struct {
    /**
     * @brief 初始化土壤湿度传感器底层硬件与 RTOS 资源
     */
    void (*Init)(void);
    
    /**
     * @brief 获取指定通道土壤湿度百分比（两点线性标定）
     * @param channel 0 = 土壤湿度1(PA1)，1 = 土壤湿度2(PC0)，2 = 土壤湿度3(PC3)
     * @retval 0~100 (%)
     */
    unsigned int (*GetPercent)(uint8_t channel);

    /**
     * @brief 获取指定通道 ADC 原始值（0~4095，标定用）
     * @param channel 0/1/2
     */
    unsigned int (*GetRaw)(uint8_t channel);

} SOIL_TypeDef;

/* 暴露给外部应用层的唯一对象实例 */
extern const SOIL_TypeDef SOIL_Struct;

#endif /* __APP_SOILHUMIDITY_H_ */
