#include "FreeRTOS.h"
#include "timers.h"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include "timer.hpp"
#include "task.h"

namespace os::rtos::platform::freertos::timer::detail {
static_assert(sizeof(StaticTimer_t) == layout::timerBytes && alignof(StaticTimer_t) <= layout::timerAlign);
static_assert(sizeof(TimerHandle_t) == sizeof(void*) && alignof(TimerHandle_t) <= alignof(void*));

namespace {
void invoke(TimerHandle_t handle) noexcept {
    auto* storage = static_cast<Storage*>(pvTimerGetTimerID(handle));
    storage->callback(storage->argument);
}
bool periodValid(Tick period) noexcept {
    return period != 0 && period <= static_cast<Tick>(portMAX_DELAY);
}
bool startTask(Storage& storage, Tick period) noexcept {
    return storage.handle != nullptr && periodValid(period) &&
        xTimerChangePeriod(static_cast<TimerHandle_t>(storage.handle), static_cast<TickType_t>(period), 0) == pdPASS;
}
bool stopTask(Storage& storage) noexcept {
    return storage.handle != nullptr && xTimerStop(static_cast<TimerHandle_t>(storage.handle), 0) == pdPASS;
}
bool startIsr(Storage& storage, Tick period) noexcept {
    if (storage.handle == nullptr || !periodValid(period)) return false;
    return common::fromIsr([&](BaseType_t* wake) {
        return xTimerChangePeriodFromISR(static_cast<TimerHandle_t>(storage.handle), static_cast<TickType_t>(period), wake) == pdPASS;
    });
}
bool stopIsr(Storage& storage) noexcept {
    if (storage.handle == nullptr) return false;
    return common::fromIsr([&](BaseType_t* wake) {
        return xTimerStopFromISR(static_cast<TimerHandle_t>(storage.handle), wake) == pdPASS;
    });
}
} // namespace

bool init(Storage& storage, Callback callback, void* argument,
          Mode mode, const char* name) noexcept {
    if (common::inInterrupt() || !common::schedulerStarted()) return false;
    if (storage.handle != nullptr) return true;
    if (callback == nullptr) return false;
    storage.callback = callback;
    storage.argument = argument;
    storage.handle = xTimerCreateStatic(name != nullptr ? name : "os::Timer", 1,
                                        mode == Mode::periodic ? pdTRUE : pdFALSE,
                                        &storage, &invoke, reinterpret_cast<StaticTimer_t*>(storage.control));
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
}
