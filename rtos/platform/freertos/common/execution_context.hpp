#pragma once

#include "NomadOS/rtos/interface/types.hpp"
#include "FreeRTOS.h"
#include "task.h"

namespace os::rtos::platform::freertos::common {
inline bool inInterrupt() noexcept { return xPortIsInsideInterrupt() != pdFALSE; }
bool inRunningTask() noexcept;
// Precondition for task* helpers: caller has already verified !inInterrupt().
bool taskCanBlock() noexcept;
bool taskCanWait(Timeout timeout) noexcept;
bool canBlock() noexcept;
bool schedulerStarted() noexcept;
bool canWait(Timeout timeout) noexcept;
TickType_t nativeTicks(Timeout timeout) noexcept;
// Implemented by the selected CPU/toolchain port, or a host test adapter.
bool interruptsMasked() noexcept;

template<class F> bool fromIsr(F&& call) noexcept {
    BaseType_t wake = pdFALSE;
    const bool result = call(&wake);
    if (wake != pdFALSE) portYIELD_FROM_ISR(wake);
    return result;
}
}
