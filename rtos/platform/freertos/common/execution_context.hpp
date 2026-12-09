#pragma once

#include "NomadOS/rtos/interface/types.hpp"
#include "FreeRTOS.h"
#include "task.h"

namespace os::rtos::platform::freertos::common {
inline bool inInterrupt() noexcept { return xPortIsInsideInterrupt() != pdFALSE; }
inline bool schedulerStarted() noexcept { return xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED; }
inline bool inRunningTask() noexcept {
    return !inInterrupt() && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
}
inline TickType_t nativeTicks(Timeout timeout) noexcept {
    return timeout.forever ? portMAX_DELAY : static_cast<TickType_t>(timeout.ticks);
}

template <class F> inline bool fromIsr(F&& call) noexcept {
    BaseType_t wake = pdFALSE;
    const bool result = call(&wake);
    if (wake != pdFALSE)
        portYIELD_FROM_ISR(wake);
    return result;
}
} // namespace os::rtos::platform::freertos::common
