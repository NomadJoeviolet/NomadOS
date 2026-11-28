#include "FreeRTOS.h"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include "critical_guard.hpp"
#include "task.h"

namespace os::rtos::platform::freertos::common {
static_assert(sizeof(layout::CriticalMask) == sizeof(UBaseType_t));
static_assert(alignof(layout::CriticalMask) == alignof(UBaseType_t));

void enterCritical(CriticalState& state) noexcept {
    // Before scheduler start, the Cortex task critical nesting is a sentinel.
    // Use the native mask save/restore primitive without touching that nesting.
    state.useSavedMask = common::inInterrupt() ||
                         xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED;
    if (state.useSavedMask) state.savedMask = taskENTER_CRITICAL_FROM_ISR();
    else taskENTER_CRITICAL();
}
void exitCritical(CriticalState& state) noexcept {
    if (state.useSavedMask) taskEXIT_CRITICAL_FROM_ISR(state.savedMask);
    else taskEXIT_CRITICAL();
}
}
