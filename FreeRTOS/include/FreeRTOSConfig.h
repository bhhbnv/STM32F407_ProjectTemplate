/*
    FreeRTOS V9.0.0 - 版权所有 (C) 2016 Real Time Engineers Ltd.
    保留所有权利

    访问 http://www.FreeRTOS.org 以确保您使用的是最新版本。

    本文件是 FreeRTOS 发行版的一部分。

    FreeRTOS 是自由软件；您可以根据 GNU 通用公共许可证（版本 2）的条款重新分发和/或修改它，
    该许可证由自由软件基金会发布，并由 FreeRTOS 例外条款修改。

    ***************************************************************************
    >>!   注意：对 GPL 的修改旨在允许您分发包含 FreeRTOS 的组合作品，
         而无需为 FreeRTOS 内核之外的专有组件提供源代码。   !<<
    ***************************************************************************

    FreeRTOS 的分发希望它能有用，但不提供任何保证；甚至没有暗示的适销性或特定用途适用性的保证。
    完整的许可文本可在以下链接获取：http://www.freertos.org/a00114.html

    ***************************************************************************
     *                                                                       *
     *    FreeRTOS 提供完全免费但专业开发的、稳健的、严格质量控制的、
         受支持的跨平台软件，它不仅是市场领导者，更是行业事实上的标准。  *
     *                                                                       *
     *    通过购买 FreeRTOS 教程书籍、参考手册或两者，帮助自己快速入门，
         同时帮助支持 FreeRTOS 项目：                                   *
     *    http://www.FreeRTOS.org/Documentation                              *
     *                                                                       *
    ***************************************************************************

    http://www.FreeRTOS.org/FAQHelp.html - 遇到问题？首先阅读 FAQ 页面
    "我的应用程序无法运行，可能是什么问题？"。您是否定义了 configASSERT()？

    http://www.FreeRTOS.org/support - 为了回报您免费获得这种高质量的嵌入式软件，
    我们请求您通过参与支持论坛来协助我们的全球社区。

    http://www.FreeRTOS.org/training - 投资培训可以让您的团队尽早达到最高生产力。
    现在您可以直接从 Real Time Engineers Ltd 的 CEO 以及全球领先 RTOS 的世界权威 Richard Barry 那里获得 FreeRTOS 培训。

    http://www.FreeRTOS.org/plus - 一系列 FreeRTOS 生态系统产品，包括 FreeRTOS+Trace（一个不可或缺的生产力工具）、
    与 DOS 兼容的 FAT 文件系统以及我们的微型线程感知 UDP/IP 协议栈。

    http://www.FreeRTOS.org/labs - 新的 FreeRTOS 产品在此孵化。来尝试 FreeRTOS+TCP，
    我们新的 FreeRTOS 开源 TCP/IP 协议栈。

    http://www.OpenRTOS.com - Real Time Engineers Ltd 授权 High Integrity Systems Ltd 以 OpenRTOS 品牌销售 FreeRTOS。
    低成本的 OpenRTOS 许可证提供有票支持、赔偿和商业中间件。

    http://www.SafeRTOS.com - High Integrity Systems 还提供经安全工程设计并独立获得 SIL3 认证的版本，
    用于需要可证明可靠性的安全和任务关键型应用。

    1 个制表符 == 4 个空格！
*/


#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/*-----------------------------------------------------------
 * 应用程序特定定义。
 *
 * 这些定义应根据您特定的硬件和应用需求进行调整。
 *
 * 这些参数在 FreeRTOS API 文档的“配置”部分中有描述，可在 FreeRTOS.org 网站上获取。
 *
 * 参见 http://www.freertos.org/a00110.html。
 *----------------------------------------------------------*/

/* 确保 stdint 仅被编译器使用，而不被汇编器使用。 */
#if defined(__ICCARM__) || defined(__CC_ARM) || defined(__GNUC__)
	#include <stdint.h>
	extern uint32_t SystemCoreClock;
#endif

#define configUSE_PREEMPTION			1                   // 启用抢占式调度
#define configUSE_IDLE_HOOK				0                   // 禁用空闲任务钩子函数
#define configUSE_TICK_HOOK				0                   // 禁用滴答定时器钩子函数
#define configCPU_CLOCK_HZ				( SystemCoreClock ) // CPU 时钟频率（使用 SystemCoreClock 变量）
#define configTICK_RATE_HZ				( ( TickType_t ) 1000 ) // 滴答定时器频率（1000Hz，即 1ms 一次滴答）
#define configMAX_PRIORITIES			( 5 )               // 最大任务优先级数量（5 个优先级）
#define configMINIMAL_STACK_SIZE		( ( unsigned short ) 130 ) // 最小任务栈大小（130 字）
#define configTOTAL_HEAP_SIZE			( ( size_t ) ( 20 * 1024 ) ) // 堆总大小（75KB）
#define configMAX_TASK_NAME_LEN			( 10 )              // 任务名称的最大长度（10 个字符）
#define configUSE_TRACE_FACILITY		1                   // 启用跟踪功能
#define configUSE_16_BIT_TICKS			0                   // 使用 32 位滴答计数器（禁用 16 位）
#define configIDLE_SHOULD_YIELD			1                   // 空闲任务应让出 CPU 给同优先级的其他任务
#define configUSE_MUTEXES				1                   // 启用互斥锁
#define configQUEUE_REGISTRY_SIZE		8                   // 队列注册表大小（可注册 8 个队列）
#define configCHECK_FOR_STACK_OVERFLOW	0                   // 禁用栈溢出检查
#define configUSE_RECURSIVE_MUTEXES		1                   // 启用递归互斥锁
#define configUSE_MALLOC_FAILED_HOOK	0                   // 禁用内存分配失败钩子函数
#define configUSE_APPLICATION_TASK_TAG	0                   // 禁用应用任务标签
#define configUSE_COUNTING_SEMAPHORES	1                   // 启用计数信号量
#define configGENERATE_RUN_TIME_STATS	0                   // 禁用运行时间统计

/* 协程定义。 */
#define configUSE_CO_ROUTINES 		0                   // 禁用协程
#define configMAX_CO_ROUTINE_PRIORITIES ( 2 )               // 协程的最大优先级数量（2 个）

/* 软件定时器定义。 */
#define configUSE_TIMERS				1                   // 启用软件定时器
#define configTIMER_TASK_PRIORITY		( 2 )               // 定时器任务的优先级（优先级 2）
#define configTIMER_QUEUE_LENGTH		10                  // 定时器队列长度（10 个项）
#define configTIMER_TASK_STACK_DEPTH	( configMINIMAL_STACK_SIZE * 2 ) // 定时器任务的栈深度（最小栈大小的 2 倍）

/* 将以下定义设置为 1 以包含 API 函数，设置为 0 以排除 API 函数。 */
#define INCLUDE_vTaskPrioritySet		1                   // 包含 vTaskPrioritySet 函数
#define INCLUDE_uxTaskPriorityGet		1                   // 包含 uxTaskPriorityGet 函数
#define INCLUDE_vTaskDelete				1                   // 包含 vTaskDelete 函数
#define INCLUDE_vTaskCleanUpResources	1                   // 包含 vTaskCleanUpResources 函数
#define INCLUDE_vTaskSuspend			1                   // 包含 vTaskSuspend 函数
#define INCLUDE_vTaskDelayUntil			1                   // 包含 vTaskDelayUntil 函数
#define INCLUDE_vTaskDelay				1                   // 包含 vTaskDelay 函数

/* Cortex-M 特定定义。 */
#ifdef __NVIC_PRIO_BITS
	/* 使用 CMSIS 时会指定 __NVIC_PRIO_BITS。 */
	#define configPRIO_BITS       		__NVIC_PRIO_BITS
#else
	#define configPRIO_BITS       		4        /* 15 个优先级级别 */
#endif

/* 可在“设置优先级”函数调用中使用的最低中断优先级。 */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY			0xf

/* 任何调用中断安全的 FreeRTOS API 函数的中断服务程序可使用的最高中断优先级。
   不要从任何优先级高于此的中断中调用中断安全的 FreeRTOS API 函数！
   （数值越小，优先级越高。）*/
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY	5

/* 内核端口层本身使用的中断优先级。这些是所有 Cortex-M 端口通用的，
   不依赖于任何特定的库函数。 */
#define configKERNEL_INTERRUPT_PRIORITY 		( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS) )
/* !!!! 切勿将 configMAX_SYSCALL_INTERRUPT_PRIORITY 设置为 0 !!!!
参见 http://www.FreeRTOS.org/RTOS-Cortex-M3-M4.html。 */
#define configMAX_SYSCALL_INTERRUPT_PRIORITY 	( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS) )
	
/* 正常的 assert() 语义，不依赖于 assert.h 头文件的提供。 */
#define configASSERT( x ) if( ( x ) == 0 ) { taskDISABLE_INTERRUPTS(); for( ;; ); }	
	
/* 将 FreeRTOS 端口中断处理程序映射到其 CMSIS 标准名称的定义。 */
#define vPortSVCHandler SVC_Handler                // 将 FreeRTOS 的 SVC 处理程序映射到 CMSIS 的 SVC_Handler
#define xPortPendSVHandler PendSV_Handler          // 将 FreeRTOS 的 PendSV 处理程序映射到 CMSIS 的 PendSV_Handler
#define xPortSysTickHandler SysTick_Handler        // 将 FreeRTOS 的 SysTick 处理程序映射到 CMSIS 的 SysTick_Handler

#endif /* FREERTOS_CONFIG_H */
