#ifndef _BSP_RELAY_H_
#define _BSP_RELAY_H_

#include "stm32f4xx.h"

/* ================= 硬件物理层映射 ================= */
/* 5 路继电器：推挽输出，低电平触发
 * 继电器1 PD0, 继电器2 PD1, 继电器3 PD3, 继电器4 PD4, 继电器5 PD5
 * 上电默认输出高电平，防止复位期间误吸合
 */
#define RELAY_PORT          GPIOD
#define RELAY_PORT_CLK      RCC_AHB1Periph_GPIOD
#define RELAY_COUNT         5

void Relay_Init(void);
void Relay_On(uint8_t index);
void Relay_Off(uint8_t index);
void Relay_Toggle(uint8_t index);
uint8_t Relay_Get(uint8_t index);

#endif /* _BSP_RELAY_H_ */
