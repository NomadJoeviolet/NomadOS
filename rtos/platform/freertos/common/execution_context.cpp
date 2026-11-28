#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include "FreeRTOS.h"
#include "task.h"

namespace os::rtos::platform::freertos::common {
bool inRunningTask() noexcept {
    return xTaskGetSchedulerState() == taskSCHEDULER_RUNNING &&
        xTaskGetCurrentTaskHandle() != nullptr;
}
bool taskCanBlock() noexcept {
    return !interruptsMasked() && inRunningTask();
}
bool taskCanWait(Timeout timeout) noexcept {
    return timeout.valid && (timeout.isZero() || taskCanBlock());
}
bool canBlock() noexcept {
    return !inInterrupt() && taskCanBlock();
}
bool schedulerStarted() noexcept {
    return xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED;
}
bool canWait(Timeout timeout) noexcept {
    return !inInterrupt() && taskCanWait(timeout);
}
TickType_t nativeTicks(Timeout timeout) noexcept {
    return timeout.forever ? portMAX_DELAY : static_cast<TickType_t>(timeout.ticks);
}
}
