#include "BSP_ft6336.h"
#include "APP.h"
/* ================= 硬件引脚配置 (依据原理图真实连线) ================= */
/* I2C 引脚：SCL -> PD10, SDA -> PE13 */
#define IIC_SCL(x) (x ? GPIO_SetBits(GPIOD, GPIO_Pin_10) : GPIO_ResetBits(GPIOD, GPIO_Pin_10))
#define IIC_SDA(x) (x ? GPIO_SetBits(GPIOE, GPIO_Pin_13) : GPIO_ResetBits(GPIOE, GPIO_Pin_13))
#define IIC_SDA_READ() (GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_13))

/* 触摸中断 EXTI 引脚配置 (PE2) */
#define TOUCH_INT_PORT       GPIOE
#define TOUCH_INT_PIN        GPIO_Pin_2
#define TOUCH_INT_RCC        RCC_AHB1Periph_GPIOE
#define TOUCH_INT_EXTI_PORT  EXTI_PortSourceGPIOE
#define TOUCH_INT_EXTI_PIN   EXTI_PinSource2
#define TOUCH_INT_EXTI_LINE  EXTI_Line2
#define TOUCH_INT_IRQn       EXTI2_IRQn

#define FT6336_ADDR 0x70

/* ================= 弱函数机制 ================= */
/* 裸机默认空回调。移植 RTOS 后，在外部重写此函数，释放二值信号量，并带回唤醒标志 */
__weak void FT6336_EXTI_Callback(BaseType_t *pxHigherPriorityTaskWoken)
{
}
/* ============================================== */

static void IIC_Delay(void)
{
    uint32_t i = 100; 
    while(i--);
}

static void IIC_SDA_Mode(uint8_t is_out)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    /* 注意：SDA 现在连接在 GPIOE 的 Pin_13 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13;
    GPIO_InitStructure.GPIO_Mode = is_out ? GPIO_Mode_OUT : GPIO_Mode_IN;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOE, &GPIO_InitStructure);
}

static void IIC_Start(void)
{
    IIC_SDA_Mode(1);
    IIC_SDA(1); IIC_SCL(1); IIC_Delay();
    IIC_SDA(0); IIC_Delay();
    IIC_SCL(0);
}

static void IIC_Stop(void)
{
    IIC_SDA_Mode(1);
    IIC_SCL(0); IIC_SDA(0); IIC_Delay();
    IIC_SCL(1); IIC_SDA(1); IIC_Delay();
}

static uint8_t IIC_WaitAck(void)
{
    uint8_t errTime = 0;
    IIC_SDA_Mode(0);
    IIC_SDA(1); IIC_Delay();
    IIC_SCL(1); IIC_Delay();
    while(IIC_SDA_READ()) {
        errTime++;
        if(errTime > 250) { IIC_Stop(); return 1; }
    }
    IIC_SCL(0);
    return 0;
}

static void IIC_Ack(void)
{
    IIC_SCL(0); IIC_SDA_Mode(1);
    IIC_SDA(0); IIC_Delay();
    IIC_SCL(1); IIC_Delay();
    IIC_SCL(0);
}

static void IIC_NAck(void)
{
    IIC_SCL(0); IIC_SDA_Mode(1);
    IIC_SDA(1); IIC_Delay();
    IIC_SCL(1); IIC_Delay();
    IIC_SCL(0);
}

static void IIC_SendByte(uint8_t txd)
{
    uint8_t t;
    IIC_SDA_Mode(1);
    IIC_SCL(0);
    for(t=0; t<8; t++) {
        IIC_SDA((txd & 0x80) >> 7);
        txd <<= 1;
        IIC_Delay();
        IIC_SCL(1); IIC_Delay();
        IIC_SCL(0); IIC_Delay();
    }
}

static uint8_t IIC_ReadByte(uint8_t ack)
{
    uint8_t i, receive = 0;
    IIC_SDA_Mode(0);
    for(i=0; i<8; i++ ) {
        IIC_SCL(0); IIC_Delay();
        IIC_SCL(1); IIC_Delay();
        receive <<= 1;
        if(IIC_SDA_READ()) receive++;
    }
    if(ack) IIC_Ack();
    else IIC_NAck();
    return receive;
}

static void FT6336_WriteReg(uint8_t reg, uint8_t val)
{
    IIC_Start();
    IIC_SendByte(FT6336_ADDR); IIC_WaitAck();
    IIC_SendByte(reg);         IIC_WaitAck();
    IIC_SendByte(val);         IIC_WaitAck();
    IIC_Stop();
}

static uint8_t FT6336_ReadReg(uint8_t reg)
{
    uint8_t val;
    IIC_Start();
    IIC_SendByte(FT6336_ADDR); IIC_WaitAck();
    IIC_SendByte(reg);         IIC_WaitAck();
    
    IIC_Start();
    IIC_SendByte(FT6336_ADDR | 0x01); 
    IIC_WaitAck();
    val = IIC_ReadByte(0); 
    IIC_Stop();
    return val;
}

void FT6336_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 1. 开启 GPIOD (SCL) 和 GPIOE (SDA, INT) 的时钟 */
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOD | RCC_AHB1Periph_GPIOE, ENABLE);
    
    /* 2. 初始化 SCL -> PD10 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOD, &GPIO_InitStructure);

    /* 3. 初始化 SDA -> PE13 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13;
    GPIO_Init(GPIOE, &GPIO_InitStructure);

    /* 4. 开启 SYSCFG 时钟用于外部中断 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);

    /* 5. 初始化 INT -> PE2 */
    GPIO_InitStructure.GPIO_Pin = TOUCH_INT_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(TOUCH_INT_PORT, &GPIO_InitStructure);

    SYSCFG_EXTILineConfig(TOUCH_INT_EXTI_PORT, TOUCH_INT_EXTI_PIN);
    EXTI_InitStructure.EXTI_Line = TOUCH_INT_EXTI_LINE;
    EXTI_InitStructure.EXTI_Mode = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Falling;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init(&EXTI_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = TOUCH_INT_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 6; 
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    FT6336_WriteReg(0x00, 0x00);
}

void FT6336_ReadTouch(uint16_t *x, uint16_t *y, uint8_t *press)
{
    uint8_t status = FT6336_ReadReg(0x02); 

    if (status > 0 && status <= 2) {
        uint8_t xh = FT6336_ReadReg(0x03);
        uint8_t xl = FT6336_ReadReg(0x04);
        uint8_t yh = FT6336_ReadReg(0x05);
        uint8_t yl = FT6336_ReadReg(0x06);

        *x = ((xh & 0x0F) << 8) | xl;
        *y = ((yh & 0x0F) << 8) | yl;
        *press = 1;
    } else {
        *press = 0;
    }
}

/* ========================================================= */
/* 触摸屏低功耗管理接口                                      */
/* ========================================================= */

/**
 * @brief  关闭触摸屏并进入极致低功耗模式
 * @note   在 LCD 息屏时调用
 */
void FT6336_Close(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 1. 通过 I2C 给 FT6336 下发深度休眠指令 (PMODE寄存器:0xA5, 休眠值:0x03) */
    FT6336_WriteReg(0xA5, 0x03); 
    
    /* 稍微延时，确保 I2C 总线上的 Stop 信号完全发送完毕 */
    uint32_t i = 500; 
    while(i--);

    /* 2. 关闭 EXTI 外部中断，防止休眠期间的引脚毛刺唤醒单片机 */
    EXTI_InitStructure.EXTI_Line = TOUCH_INT_EXTI_LINE;
    EXTI_InitStructure.EXTI_LineCmd = DISABLE;
    EXTI_Init(&EXTI_InitStructure);

    /* 3. 关闭 NVIC 中断通道 */
    NVIC_InitStructure.NVIC_IRQChannel = TOUCH_INT_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelCmd = DISABLE;
    NVIC_Init(&NVIC_InitStructure);

    /* 4. 将 I2C 和 INT 引脚全部配置为“模拟输入 (Analog)”以彻底切断内部漏电流 */
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AN; // 🌟 核心：模拟模式
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;

    /* SCL -> PD10 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_Init(GPIOD, &GPIO_InitStructure);

    /* SDA -> PE13, INT -> PE2 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13 | TOUCH_INT_PIN;
    GPIO_Init(GPIOE, &GPIO_InitStructure);
}

/**
 * @brief  唤醒触摸屏并恢复工作
 * @note   在 LCD 亮屏时调用
 */
void FT6336_WakeUp(void)
{
    /* * 唤醒的逻辑其实非常简单：
     * 因为我们之前把引脚变成了模拟输入，所以现在只需要把引脚重新配置回来。
     * 而你的 FT6336_Init() 函数正好包含了：
     * 1. 重新配置 SCL, SDA, INT 引脚
     * 2. 重新配置并打开 EXTI 中断
     * 3. 往 0x00 寄存器写 0x00（这相当于唤醒 FT6336 并让它进入正常工作模式）
     * 所以直接调用初始化函数就是最安全、最完美的唤醒方式！
     */
    FT6336_Init();
}

/* 注意：PE2 对应的是 EXTI2，必须改名，否则进不去中断！ */
void EXTI2_IRQHandler(void)
{
    if (EXTI_GetITStatus(TOUCH_INT_EXTI_LINE) != RESET)
    {
        /* 传递 RTOS 上下文切换标志位 */
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        
        FT6336_EXTI_Callback(&xHigherPriorityTaskWoken);
        
        EXTI_ClearITPendingBit(TOUCH_INT_EXTI_LINE);
        
        /* 瞬间切换到被唤醒的高优先级触摸处理任务 */
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}
