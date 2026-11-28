#include "FreeRTOS.h"
#include "queue.h"
#include "message_queue.hpp"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include "task.h"
#include <limits>

namespace os::rtos::platform::freertos::message_queue::detail {
static_assert(sizeof(StaticQueue_t) == layout::queueBytes && alignof(StaticQueue_t) <= layout::queueAlign);
static_assert(sizeof(QueueHandle_t) == sizeof(void*) && alignof(QueueHandle_t) <= alignof(void*));
static_assert(portBYTE_ALIGNMENT == layout::byteAlignment);

namespace {
bool sendTask(State& storage, const void* value, Timeout timeout) noexcept {
    return storage.handle != nullptr && common::taskCanWait(timeout) &&
        xQueueSend(static_cast<QueueHandle_t>(storage.handle), value, common::nativeTicks(timeout)) == pdPASS;
}
bool receiveTask(State& storage, void* value, Timeout timeout) noexcept {
    return storage.handle != nullptr && common::taskCanWait(timeout) &&
        xQueueReceive(static_cast<QueueHandle_t>(storage.handle), value, common::nativeTicks(timeout)) == pdPASS;
}
bool peekTask(State& storage, void* value, Timeout timeout) noexcept {
    return storage.handle != nullptr && common::taskCanWait(timeout) &&
        xQueuePeek(static_cast<QueueHandle_t>(storage.handle), value, common::nativeTicks(timeout)) == pdPASS;
}
bool sendIsr(State& storage, const void* value) noexcept {
    if (storage.handle == nullptr) return false;
    return common::fromIsr([&](BaseType_t* wake) {
        return xQueueSendFromISR(static_cast<QueueHandle_t>(storage.handle), value, wake) == pdPASS;
    });
}
bool receiveIsr(State& storage, void* value) noexcept {
    if (storage.handle == nullptr) return false;
    return common::fromIsr([&](BaseType_t* wake) {
        return xQueueReceiveFromISR(static_cast<QueueHandle_t>(storage.handle), value, wake) == pdPASS;
    });
}
bool peekIsr(State& storage, void* value) noexcept {
    return storage.handle != nullptr &&
        xQueuePeekFromISR(static_cast<QueueHandle_t>(storage.handle), value) == pdPASS;
}
} // namespace

bool init(State& storage, void* bytes, std::size_t capacity, std::size_t itemSize) noexcept {
    if (common::inInterrupt() || !common::schedulerStarted()) return false;
    if (storage.handle != nullptr) return true;
    if (capacity > std::numeric_limits<UBaseType_t>::max() ||
        itemSize > std::numeric_limits<UBaseType_t>::max()) return false;
    storage.handle = xQueueCreateStatic(static_cast<UBaseType_t>(capacity), static_cast<UBaseType_t>(itemSize),
                                       static_cast<std::uint8_t*>(bytes), reinterpret_cast<StaticQueue_t*>(storage.control));
    return storage.handle != nullptr;
}
bool destroy(State& storage) noexcept {
    if (storage.handle == nullptr) return true;
    if (common::inInterrupt()) return false;
    const auto handle = static_cast<QueueHandle_t>(storage.handle);
    storage.handle = nullptr;
    vQueueDelete(handle);
    return true;
}
bool send(State& storage, const void* value, Timeout timeout) noexcept {
    return common::inInterrupt() ? (timeout.isZero() && sendIsr(storage, value)) : sendTask(storage, value, timeout);
}
bool receive(State& storage, void* value) noexcept {
    return common::inInterrupt() ? receiveIsr(storage, value) : receiveTask(storage, value, Timeout::infinite());
}
bool receive(State& storage, void* value, Timeout timeout) noexcept {
    return common::inInterrupt() ? (timeout.isZero() && receiveIsr(storage, value)) : receiveTask(storage, value, timeout);
}
bool peek(State& storage, void* value, Timeout timeout) noexcept {
    return common::inInterrupt() ? (timeout.isZero() && peekIsr(storage, value)) : peekTask(storage, value, timeout);
}
bool sendFromThread(State& storage, const void* value, Timeout timeout) noexcept {
    return !common::inInterrupt() && sendTask(storage, value, timeout);
}
bool receiveFromThread(State& storage, void* value, Timeout timeout) noexcept {
    return !common::inInterrupt() && receiveTask(storage, value, timeout);
}
bool peekFromThread(State& storage, void* value, Timeout timeout) noexcept {
    return !common::inInterrupt() && peekTask(storage, value, timeout);
}
bool sendFromISR(State& storage, const void* value) noexcept {
    return common::inInterrupt() && sendIsr(storage, value);
}
bool receiveFromISR(State& storage, void* value) noexcept {
    return common::inInterrupt() && receiveIsr(storage, value);
}
bool peekFromISR(State& storage, void* value) noexcept {
    return common::inInterrupt() && peekIsr(storage, value);
}
std::size_t size(const State& storage) noexcept {
    if (storage.handle == nullptr) return 0;
    return common::inInterrupt()
        ? uxQueueMessagesWaitingFromISR(static_cast<QueueHandle_t>(storage.handle))
        : uxQueueMessagesWaiting(static_cast<QueueHandle_t>(storage.handle));
}
bool reset(State& storage) noexcept {
    if (common::inInterrupt() || storage.handle == nullptr) return false;
    return xQueueReset(static_cast<QueueHandle_t>(storage.handle)) == pdPASS;
}
}
