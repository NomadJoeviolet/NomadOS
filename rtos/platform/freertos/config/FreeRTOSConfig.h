#ifndef NOMADOS_FREERTOS_CONFIG_H
#define NOMADOS_FREERTOS_CONFIG_H

#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
uint32_t nomadosRtosCpuClockHz(void);
void nomadosRtosAssert(const char *file, int line);
#ifdef __cplusplus
}
#endif

/* Shared usage requirements come from the selected backend target. */
#ifndef NOMADOS_RTOS_DYNAMIC_THREADS
#error "Selected RTOS configuration must define NOMADOS_RTOS_DYNAMIC_THREADS"
#endif
#if NOMADOS_RTOS_DYNAMIC_THREADS != 0 && NOMADOS_RTOS_DYNAMIC_THREADS != 1
#error "NOMADOS_RTOS_DYNAMIC_THREADS must be numeric 0 or 1"
#endif
#ifndef NOMADOS_RTOS_ENABLE_FPU
#define NOMADOS_RTOS_ENABLE_FPU                   0
#endif
#ifndef NOMADOS_RTOS_HAS_BASEPRI
#define NOMADOS_RTOS_HAS_BASEPRI                  1
#endif
#ifndef NOMADOS_RTOS_V2_HANDLERS
#define NOMADOS_RTOS_V2_HANDLERS                  0
#endif

#define configNUMBER_OF_CORES                     NOMADOS_RTOS_CPU_CORES
#define configENABLE_FPU                          NOMADOS_RTOS_ENABLE_FPU
#define configENABLE_MPU                          0
#define configENABLE_TRUSTZONE                    0
#define configRUN_FREERTOS_SECURE_ONLY            1
#define configUSE_PREEMPTION                      1
#define configUSE_TIME_SLICING                    1
#define configUSE_TICKLESS_IDLE                   0
#define configCPU_CLOCK_HZ                       (nomadosRtosCpuClockHz())
#define configTICK_RATE_HZ                        1000U
#define configTICK_TYPE_WIDTH_IN_BITS             TICK_TYPE_WIDTH_32_BITS
#define configMAX_PRIORITIES                      16
#define configUSE_PORT_OPTIMISED_TASK_SELECTION   NOMADOS_RTOS_HAS_BASEPRI
#define configMINIMAL_STACK_SIZE                  128U
#define configMAX_TASK_NAME_LEN                   24
#define configSUPPORT_STATIC_ALLOCATION           1
#define configSUPPORT_DYNAMIC_ALLOCATION          NOMADOS_RTOS_DYNAMIC_THREADS
#define configKERNEL_PROVIDED_STATIC_MEMORY       1
#if NOMADOS_RTOS_DYNAMIC_THREADS
#define configTOTAL_HEAP_SIZE                     NOMADOS_RTOS_HEAP_BYTES
#endif
#define configUSE_IDLE_HOOK                       0
#define configUSE_TICK_HOOK                       0
#define configUSE_TRACE_FACILITY                  1
#define configQUEUE_REGISTRY_SIZE                 0
#define configUSE_MUTEXES                         1
#define configUSE_RECURSIVE_MUTEXES               0
#define configUSE_COUNTING_SEMAPHORES             1
#define configUSE_TASK_NOTIFICATIONS              0
#define configUSE_STREAM_BUFFERS                  0
#define configUSE_CO_ROUTINES                     0
#define configUSE_TIMERS                          1
#define configTIMER_TASK_PRIORITY                 (configMAX_PRIORITIES - 2)
#define configTIMER_QUEUE_LENGTH                  10
#define configTIMER_TASK_STACK_DEPTH              192U

#define INCLUDE_vTaskPrioritySet                  1
#define INCLUDE_uxTaskPriorityGet                 1
#define INCLUDE_vTaskDelete                       1
#define INCLUDE_vTaskSuspend                      1
#define INCLUDE_xTaskDelayUntil                   1
#define INCLUDE_vTaskDelay                        1
#define INCLUDE_xTaskGetSchedulerState            1
#define INCLUDE_xTimerPendFunctionCall            1
#define INCLUDE_xQueueGetMutexHolder              1
#define INCLUDE_uxTaskGetStackHighWaterMark        1
#define INCLUDE_uxTaskGetStackHighWaterMark2       1
#define INCLUDE_xTaskGetCurrentTaskHandle         1
#define INCLUDE_eTaskGetState                     1

/* Numerically smaller NVIC values mean more urgent interrupts. On BASEPRI cores,
 * only IRQs at logical priorities 5..lowest may call the OS ISR APIs. */
#define configPRIO_BITS                           NOMADOS_RTOS_NVIC_PRIORITY_BITS
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY   ((1U << configPRIO_BITS) - 1U)
#define configKERNEL_INTERRUPT_PRIORITY \
    (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#if NOMADOS_RTOS_HAS_BASEPRI
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#endif
#define configASSERT(expression) do { if (!(expression)) nomadosRtosAssert(__FILE__, __LINE__); } while (0)
#define configCHECK_HANDLER_INSTALLATION         1

/* BSP owns the vector table. V1 ports (CM3/CM4F) remap vPort/xPort names here;
 * V2 ports (CM0/CM23/CM33) define SVC/PendSV/SysTick directly, with shared SysTick
 * renamed privately on freertos_kernel_port when BSP_HAL_TIMEBASE_SYSTICK=1. */
#if !NOMADOS_RTOS_V2_HANDLERS
#define vPortSVCHandler                           SVC_Handler
#define xPortPendSVHandler                        PendSV_Handler
#if BSP_HAL_TIMEBASE_SYSTICK
#define xPortSysTickHandler                       nomadosRtosSysTickHandler
#else
#define xPortSysTickHandler                       SysTick_Handler
#endif
#endif

#endif
