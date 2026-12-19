/*
 * 立创开发板软硬件资料与相关扩展板软硬件资料官网全部开源
 * 开发板官网：www.lckfb.com
 * 技术支持常驻论坛，任何技术问题欢迎随时交流学习
 * 立创论坛：https://oshwhub.com/forum
 * 关注bilibili账号：【立创开发板】，掌握我们的最新动态！
 * 不靠卖板赚钱，以培养中国工程师为己任
 *
 Change Logs:
 * Date           Author       Notes
 * 2024-03-20     LCKFB-LP    first version
 */
#ifndef _BSP_HUMANIR_H_
#define _BSP_HUMANIR_H_

#include "stm32f4xx.h"


#define RCC_HUMANIR     RCC_AHB1Periph_GPIOC
#define PORT_HUMANIR    GPIOC
#define GPIO_HUMANIR1   GPIO_Pin_1   /* SR501-1: PC1 */
#define GPIO_HUMANIR2   GPIO_Pin_2   /* SR501-2: PC2 */

#endif
