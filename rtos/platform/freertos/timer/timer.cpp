#include "FreeRTOS.h"
#include "timers.h"
#include "task.h"
#include "NomadOS/rtos/platform/freertos/timer/timer_backend.hpp"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include <cstddef>

namespace os::rtos::platform::freertos::timer {
static_assert(sizeof(StaticTimer_t) == layout::timerBytes && alignof(StaticTimer_t) <= layout::timerAlign);
static_assert(sizeof(TimerHandle_t) == sizeof(void*) && alignof(TimerHandle_t) <= alignof(void*));
static_assert(offsetof(Storage, control) == 0, "Timer callback recovers Storage directly from StaticTimer_t address");

namespace {
void invoke(TimerHandle_t handle) noexcept {
    // xTimerCreateStatic returns the StaticTimer_t buffer pointer as TimerHandle_t,
    // avoiding pvTimerGetTimerID's critical section on every timer callback.
    auto* storage = reinterpret_cast<Storage*>(handle);
    storage->callback(storage->argument);
}
bool startTask(Storage& storage, Tick period) noexcept {
    return storage.handle != nullptr && period != 0 &&
           xTimerChangePeriod(static_cast<TimerHandle_t>(storage.handle), static_cast<TickType_t>(period), 0) == pdPASS;
}
bool stopTask(Storage& storage) noexcept {
    return storage.handle != nullptr && xTimerStop(static_cast<TimerHandle_t>(storage.handle), 0) == pdPASS;
}
bool startIsr(Storage& storage, Tick period) noexcept {
    if (storage.handle == nullptr || period == 0)
        return false;
    return common::fromIsr([&](BaseType_t* wake) {
        return xTimerChangePeriodFromISR(static_cast<TimerHandle_t>(storage.handle), static_cast<TickType_t>(period), wake) == pdPASS;
    });
}
bool stopIsr(Storage& storage) noexcept {
    if (storage.handle == nullptr)
        return false;
    return common::fromIsr([&](BaseType_t* wake) {
        return xTimerStopFromISR(static_cast<TimerHandle_t>(storage.handle), wake) == pdPASS;
    });
}
} // namespace

bool init(Storage& storage, Callback callback, void* argument, Mode mode, const char* name) noexcept {
    if (common::inInterrupt() || !common::schedulerStarted() || storage.handle != nullptr || callback == nullptr)
        return false;
    storage.callback = callback;
    storage.argument = argument;
    storage.handle = xTimerCreateStatic(
        name != nullptr ? name : "os::Timer", 1,
        mode == Mode::periodic ? pdTRUE : pdFALSE,
        &storage, &invoke, reinterpret_cast<StaticTimer_t*>(storage.control)
    );
    return storage.handle != nullptr;
}

bool start(Storage& storage, Tick period) noexcept {
    return common::inInterrupt() ? startIsr(storage, period) : startTask(storage, period);
}

bool stop(Storage& storage) noexcept {
    return common::inInterrupt() ? stopIsr(storage) : stopTask(storage);
}

bool startFromThread(Storage& storage, Tick period) noexcept {
    return !common::inInterrupt() && startTask(storage, period);
}

bool stopFromThread(Storage& storage) noexcept {
    return !common::inInterrupt() && stopTask(storage);
}

bool startFromISR(Storage& storage, Tick period) noexcept {
    return common::inInterrupt() && startIsr(storage, period);
}

bool stopFromISR(Storage& storage) noexcept {
    return common::inInterrupt() && stopIsr(storage);
}
} // namespace os::rtos::platform::freertos::timer
