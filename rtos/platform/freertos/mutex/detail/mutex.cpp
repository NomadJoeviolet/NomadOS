#include "FreeRTOS.h"
#include "semphr.h"
#include "mutex.hpp"
#include "task.h"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include "NomadOS/core/diagnostics/panic.hpp"

namespace os::rtos::platform::freertos::mutex::detail {
static_assert(sizeof(StaticSemaphore_t) == layout::semaphoreBytes && alignof(StaticSemaphore_t) <= layout::semaphoreAlign);
static_assert(sizeof(SemaphoreHandle_t) == sizeof(void*) && alignof(SemaphoreHandle_t) <= alignof(void*));

bool init(Storage& storage) noexcept {
    if (common::inInterrupt() || !common::schedulerStarted()) return false;
    if (storage.handle != nullptr) return true;
    storage.handle = xSemaphoreCreateMutexStatic(reinterpret_cast<StaticSemaphore_t*>(storage.control));
    return storage.handle != nullptr;
}
bool destroy(Storage& storage) noexcept {
    if (storage.handle == nullptr) return true;
    if (common::inInterrupt()) return false;
    if (xSemaphoreGetMutexHolder(static_cast<SemaphoreHandle_t>(storage.handle)) != nullptr) return false;
    const auto handle = static_cast<SemaphoreHandle_t>(storage.handle);
    storage.handle = nullptr;
    vSemaphoreDelete(handle);
    return true;
}
void lock(Storage& storage) noexcept {
    if (!common::canBlock()) os::panic("Mutex::lock requires a running task");
    if (storage.handle == nullptr) os::panic("Mutex::lock requires initialization");
    if (xSemaphoreTake(static_cast<SemaphoreHandle_t>(storage.handle), portMAX_DELAY) != pdTRUE)
        os::panic("Mutex::lock failed");
}
bool tryLock(Storage& storage) noexcept {
    return storage.handle != nullptr && !common::inInterrupt() && common::inRunningTask() &&
        xSemaphoreTake(static_cast<SemaphoreHandle_t>(storage.handle), 0) == pdTRUE;
}
bool tryLockFor(Storage& storage, Timeout timeout) noexcept {
    return storage.handle != nullptr && !common::inInterrupt() && common::inRunningTask() &&
        common::taskCanWait(timeout) &&
        xSemaphoreTake(static_cast<SemaphoreHandle_t>(storage.handle), common::nativeTicks(timeout)) == pdTRUE;
}
void unlock(Storage& storage) noexcept {
    if (common::inInterrupt()) os::panic("Mutex::unlock requires its task owner");
    const auto current = xTaskGetCurrentTaskHandle();
    if (storage.handle == nullptr || current == nullptr ||
        xSemaphoreGetMutexHolder(static_cast<SemaphoreHandle_t>(storage.handle)) != current)
        os::panic("Mutex::unlock requires its task owner");
    if (xSemaphoreGive(static_cast<SemaphoreHandle_t>(storage.handle)) != pdTRUE)
        os::panic("Mutex::unlock failed");
}
}
