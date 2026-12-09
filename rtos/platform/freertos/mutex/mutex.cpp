#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"
#include "NomadOS/rtos/platform/freertos/mutex/mutex_backend.hpp"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include "NomadOS/core/diagnostics/panic.hpp"

namespace os::rtos::platform::freertos::mutex {
static_assert(sizeof(StaticSemaphore_t) == layout::semaphoreBytes && alignof(StaticSemaphore_t) <= layout::semaphoreAlign);
static_assert(sizeof(SemaphoreHandle_t) == sizeof(void*) && alignof(SemaphoreHandle_t) <= alignof(void*));

bool init(Storage& storage) noexcept {
    // FreeRTOS queue creation enters a task critical section, which requires the scheduler to be started.
    if (common::inInterrupt() || !common::schedulerStarted())
        return false;
    if (storage.handle != nullptr)
        return true;
    storage.handle = xSemaphoreCreateMutexStatic(reinterpret_cast<StaticSemaphore_t*>(storage.control));
    return storage.handle != nullptr;
}

bool destroy(Storage& storage) noexcept {
    if (storage.handle == nullptr)
        return true;
    if (common::inInterrupt())
        return false;
    if (xSemaphoreGetMutexHolder(static_cast<SemaphoreHandle_t>(storage.handle)) != nullptr)
        return false;
    const auto handle = static_cast<SemaphoreHandle_t>(storage.handle);
    storage.handle = nullptr;
    vSemaphoreDelete(handle);
    return true;
}

void lock(Storage& storage) noexcept {
    if (storage.handle == nullptr || !common::inRunningTask())
        os::panic("Mutex::lock requires an initialized mutex in a running task");
    if (xSemaphoreTake(static_cast<SemaphoreHandle_t>(storage.handle), portMAX_DELAY) != pdTRUE)
        os::panic("Mutex::lock failed");
}

bool tryLock(Storage& storage) noexcept {
    return storage.handle != nullptr && common::inRunningTask() &&
           xSemaphoreTake(static_cast<SemaphoreHandle_t>(storage.handle), 0) == pdTRUE;
}

bool tryLockFor(Storage& storage, Timeout timeout) noexcept {
    return storage.handle != nullptr && timeout.valid && common::inRunningTask() &&
           xSemaphoreTake(static_cast<SemaphoreHandle_t>(storage.handle), common::nativeTicks(timeout)) == pdTRUE;
}

void unlock(Storage& storage) noexcept {
    // FreeRTOS xSemaphoreGive checks unlocked state and asserts pxTCB == pxCurrentTCB internally.
    if (common::inInterrupt() || storage.handle == nullptr ||
        xSemaphoreGive(static_cast<SemaphoreHandle_t>(storage.handle)) != pdTRUE)
        os::panic("Mutex::unlock failed");
}
} // namespace os::rtos::platform::freertos::mutex
