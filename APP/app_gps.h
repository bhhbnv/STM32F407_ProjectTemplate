#ifndef __APP_GPS_H
#define __APP_GPS_H

#include <stdint.h>
#include <stdbool.h>

/* ========================================================= */
/* 领域数据模型：人类可读的 GPS 数据                          */
/* ========================================================= */
typedef struct {
    uint8_t  hour, minute, second; // UTC 时间
    uint8_t  day, month, year;     // 日期
    double   latitude;             // 纬度 (十进制角度，如 30.487009)
    double   longitude;            // 经度 (十进制角度，如 114.410375)
    float    speed_kmh;            // 对地速度 (公里/小时)
    float    course;               // 对地航向 (度)
    bool     is_valid;             // 数据是否有效 (搜到星)
    
    /* 各卫星系统的连接数量 */
    uint8_t  sats_gps;             // 美国 GPS
    uint8_t  sats_bds;             // 中国 北斗
    uint8_t  sats_glo;             // 俄罗斯 GLONASS
    uint8_t  sats_gal;             // 欧盟 伽利略 (Galileo)
    
    uint8_t  satellites;           // 总卫星数
    
} GPS_Data_t;

/* ========================================================= */
/* OOP 接口对象：GPS 设备类                                   */
/* ========================================================= */
typedef struct {
    /**
     * @brief 初始化硬件外设、DMA 以及 RTOS 资源
     * @param baudrate 波特率 (DX-GP22 默认 9600)
     */
    void (*Init)(uint32_t baudrate);
    
    /**
     * @brief 阻塞等待并解析最新的定位数据 (带超时功能)
     * @param out_data 接收数据的容器
     * @param timeout_ms 最大阻塞时间 (超时让出CPU)
     * @return true: 获取成功; false: 超时未获得新数据或未定位
     */
    bool (*WaitForNewData)(GPS_Data_t *out_data, uint32_t timeout_ms);
    
    /**
     * @brief 非阻塞获取系统当前缓存的最新数据 (互斥锁保护)
     * @param out_data 接收数据的容器
     */
    void (*GetLatest)(GPS_Data_t *out_data);
    
} GPS_Device_t;

/* 暴露给业务层的唯一实例对象 */
extern const GPS_Device_t GPS_Dev;

#endif /* __APP_GPS_H */
