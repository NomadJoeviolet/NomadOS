#if BSP_HAL_TIMEBASE_SYSTICK

#include "BSP/interface/core/startup.hpp"
#include "FreeRTOS.h"
#include "task.h"

static_assert(configTICK_RATE_HZ == 1000U,
              "Shared HAL/FreeRTOS SysTick requires the current 1000 Hz tick contract");
static_assert(configUSE_TICKLESS_IDLE == 0,
              "Shared HAL/FreeRTOS SysTick does not support tickless idle");

extern "C" void nomadosRtosSysTickHandler(void);

extern "C" void SysTick_Handler(void) {
    BSP_HalSysTick();
    // HAL starts SysTick during core initialization, before kernel lists exist.
    // A suspended scheduler still needs pending ticks, so only exclude startup.
    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED)
        nomadosRtosSysTickHandler();
}

#endif
