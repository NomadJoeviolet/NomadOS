#include "FreeRTOS.h"
#include "event_groups.h"
#include "task.h"
#include "NomadOS/rtos/platform/freertos/event_group/event_group_backend.hpp"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"

namespace os::rtos::platform::freertos::event_group {
static_assert(sizeof(StaticEventGroup_t) == layout::eventGroupBytes && alignof(StaticEventGroup_t) <= layout::eventGroupAlign);
static_assert(sizeof(EventGroupHandle_t) == sizeof(void*) && alignof(EventGroupHandle_t) <= alignof(void*));
static_assert(sizeof(EventBits_t) == sizeof(std::uint32_t), "EventGroup requires 32-bit FreeRTOS ticks/bits");

namespace {
bool maskValid(std::uint32_t bits) noexcept {
    return bits != 0 && (bits & ~usableBits) == 0;
}
bool setTask(Storage& storage, std::uint32_t bits) noexcept {
    if (storage.handle == nullptr || !maskValid(bits))
        return false;
    (void)xEventGroupSetBits(static_cast<EventGroupHandle_t>(storage.handle), bits);
    return true;
}
bool clearTask(Storage& storage, std::uint32_t bits) noexcept {
    if (storage.handle == nullptr || !maskValid(bits))
        return false;
    (void)xEventGroupClearBits(static_cast<EventGroupHandle_t>(storage.handle), bits);
    return true;
}
bool setIsr(Storage& storage, std::uint32_t bits) noexcept {
    if (storage.handle == nullptr || !maskValid(bits))
        return false;
    return common::fromIsr([&](BaseType_t* wake) {
        return xEventGroupSetBitsFromISR(static_cast<EventGroupHandle_t>(storage.handle), bits, wake) == pdPASS;
    });
}
bool clearIsr(Storage& storage, std::uint32_t bits) noexcept {
    return storage.handle != nullptr && maskValid(bits) &&
           xEventGroupClearBitsFromISR(static_cast<EventGroupHandle_t>(storage.handle), bits) == pdPASS;
}
} // namespace

bool init(Storage& storage) noexcept {
    if (common::inInterrupt() || !common::schedulerStarted())
        return false;
    if (storage.handle != nullptr)
        return true;
    storage.handle = xEventGroupCreateStatic(reinterpret_cast<StaticEventGroup_t*>(storage.control));
    return storage.handle != nullptr;
}

bool set(Storage& storage, std::uint32_t bits) noexcept {
    return common::inInterrupt() ? setIsr(storage, bits) : setTask(storage, bits);
}

bool clear(Storage& storage, std::uint32_t bits) noexcept {
    return common::inInterrupt() ? clearIsr(storage, bits) : clearTask(storage, bits);
}

bool setFromThread(Storage& storage, std::uint32_t bits) noexcept {
    return !common::inInterrupt() && setTask(storage, bits);
}

bool clearFromThread(Storage& storage, std::uint32_t bits) noexcept {
    return !common::inInterrupt() && clearTask(storage, bits);
}

std::uint32_t get(const Storage& storage) noexcept {
    if (storage.handle == nullptr)
        return 0;
    return common::inInterrupt()
        ? xEventGroupGetBitsFromISR(static_cast<EventGroupHandle_t>(storage.handle))
        : xEventGroupGetBits(static_cast<EventGroupHandle_t>(storage.handle));
}

bool setFromISR(Storage& storage, std::uint32_t bits) noexcept {
    return common::inInterrupt() && setIsr(storage, bits);
}

bool clearFromISR(Storage& storage, std::uint32_t bits) noexcept {
    return common::inInterrupt() && clearIsr(storage, bits);
}

std::uint32_t wait(Storage& storage, std::uint32_t mask, WaitMode mode, bool clearOnExit, Timeout timeout) noexcept {
    if (storage.handle == nullptr || !maskValid(mask) || common::inInterrupt() || !timeout.valid)
        return 0;
    const auto result = xEventGroupWaitBits(
        static_cast<EventGroupHandle_t>(storage.handle), mask,
        clearOnExit ? pdTRUE : pdFALSE,
        mode == WaitMode::all ? pdTRUE : pdFALSE,
        common::nativeTicks(timeout)
    ) & mask;
    return mode == WaitMode::all && result != mask ? 0 : result;
}
} // namespace os::rtos::platform::freertos::event_group
