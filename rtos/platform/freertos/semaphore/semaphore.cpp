#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"
#include "NomadOS/rtos/platform/freertos/semaphore/semaphore_backend.hpp"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"

namespace os::rtos::platform::freertos::semaphore {
static_assert(sizeof(StaticSemaphore_t) == layout::semaphoreBytes && alignof(StaticSemaphore_t) <= layout::semaphoreAlign);
static_assert(sizeof(SemaphoreHandle_t) == sizeof(void*) && alignof(SemaphoreHandle_t) <= alignof(void*));

namespace {
bool acquireTask(Storage& storage, Timeout timeout) noexcept {
    return storage.handle != nullptr && timeout.valid &&
           xSemaphoreTake(static_cast<SemaphoreHandle_t>(storage.handle), common::nativeTicks(timeout)) == pdTRUE;
}
bool acquireIsr(Storage& storage) noexcept {
    if (storage.handle == nullptr)
        return false;
    return common::fromIsr([&](BaseType_t* wake) {
        return xSemaphoreTakeFromISR(static_cast<SemaphoreHandle_t>(storage.handle), wake) == pdTRUE;
    });
}
bool releaseTask(Storage& storage) noexcept {
    return storage.handle != nullptr && xSemaphoreGive(static_cast<SemaphoreHandle_t>(storage.handle)) == pdTRUE;
}
bool releaseIsr(Storage& storage) noexcept {
    if (storage.handle == nullptr)
        return false;
    return common::fromIsr([&](BaseType_t* wake) {
        return xSemaphoreGiveFromISR(static_cast<SemaphoreHandle_t>(storage.handle), wake) == pdTRUE;
    });
}
} // namespace

bool init(Storage& storage, std::uint32_t maxCount, std::uint32_t initialCount) noexcept {
    if (common::inInterrupt() || !common::schedulerStarted() || storage.handle != nullptr)
        return false;
    if (maxCount == 0 || initialCount > maxCount)
        return false;
    if (maxCount == 1) {
        storage.handle = xSemaphoreCreateBinaryStatic(reinterpret_cast<StaticSemaphore_t*>(storage.control));
        if (storage.handle != nullptr && initialCount == 1)
            (void)xSemaphoreGive(static_cast<SemaphoreHandle_t>(storage.handle));
    } else {
        storage.handle = xSemaphoreCreateCountingStatic(
            maxCount, initialCount, reinterpret_cast<StaticSemaphore_t*>(storage.control)
        );
    }
    return storage.handle != nullptr;
}

bool acquire(Storage& storage) noexcept {
    return common::inInterrupt() ? acquireIsr(storage) : acquireTask(storage, Timeout::infinite());
}

bool acquire(Storage& storage, Timeout timeout) noexcept {
    return common::inInterrupt() ? (timeout.isZero() && acquireIsr(storage)) : acquireTask(storage, timeout);
}

bool acquireFromThread(Storage& storage, Timeout timeout) noexcept {
    return !common::inInterrupt() && acquireTask(storage, timeout);
}

bool acquireFromISR(Storage& storage) noexcept {
    return common::inInterrupt() && acquireIsr(storage);
}

bool release(Storage& storage) noexcept {
    return common::inInterrupt() ? releaseIsr(storage) : releaseTask(storage);
}

bool releaseFromThread(Storage& storage) noexcept {
    return !common::inInterrupt() && releaseTask(storage);
}

bool releaseFromISR(Storage& storage) noexcept {
    return common::inInterrupt() && releaseIsr(storage);
}

std::uint32_t count(const Storage& storage) noexcept {
    if (storage.handle == nullptr)
        return 0;
    return common::inInterrupt()
        ? uxSemaphoreGetCountFromISR(static_cast<SemaphoreHandle_t>(storage.handle))
        : uxSemaphoreGetCount(static_cast<SemaphoreHandle_t>(storage.handle));
}
} // namespace os::rtos::platform::freertos::semaphore
