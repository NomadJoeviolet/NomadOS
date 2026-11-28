#pragma once

#include "NomadOS/rtos/interface/message_queue/backend_concept.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/core/diagnostics/panic.hpp"
#include "NomadOS/rtos/common/duration_conversion.hpp"
#include <type_traits>
#include <rtos_platform.hpp>
#include <message_queue/message_queue_backend.hpp>

namespace os::rtos {
// Initialize serially outside interrupts after the scheduler has started.
// Byte-copy queue. Pending trivial messages may be discarded; pointees are borrowed.
// Serialize init and destroy and withdraw all task and ISR borrowers before
// destroy or scope exit.
template<class T, std::size_t Capacity> class MessageQueue {
    static_assert(Capacity > 0, "MessageQueue capacity must be greater than zero");
    static_assert(std::is_trivially_copyable_v<T>, "MessageQueue requires a trivially copyable value type");
    using Implementation = interface::Backend<platform::Active, interface::Resource::messageQueue>;
    static_assert(interface::MessageQueueBackend<Implementation,T,Capacity>);
public:
    MessageQueue() noexcept = default;
    ~MessageQueue() noexcept { if (!destroy()) os::panic("MessageQueue destruction requires non-ISR context"); }
    MessageQueue(const MessageQueue&) = delete;
    MessageQueue& operator=(const MessageQueue&) = delete;
    MessageQueue(MessageQueue&&) = delete;
    MessageQueue& operator=(MessageQueue&&) = delete;
    [[nodiscard]] bool init() noexcept {
        return Implementation::init(storage_);
    }
    [[nodiscard]] bool destroy() noexcept {
        return Implementation::destroy(storage_);
    }
    // Select the caller's context; ISR calls accept only an exact zero timeout.
    template<std::integral Rep>
    [[nodiscard]] bool send(const T& value, ::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::send(storage_, value, detail::toTimeout(timeout));
    }
    [[nodiscard]] bool send(const T& value, Tick timeoutTicks = 0) noexcept { return Implementation::send(storage_, value, detail::toTimeout(timeoutTicks)); }
    [[nodiscard]] bool send(const T& value, WaitForeverTag) noexcept { return Implementation::send(storage_, value, detail::toTimeout(waitForever)); }
    // Omitted timeout: wait forever in a thread, poll in an ISR.
    [[nodiscard]] bool receive(T& value) noexcept { return Implementation::receive(storage_, value); }
    template<std::integral Rep>
    [[nodiscard]] bool receive(T& value, ::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::receive(storage_, value, detail::toTimeout(timeout));
    }
    [[nodiscard]] bool receive(T& value, Tick timeoutTicks) noexcept { return Implementation::receive(storage_, value, detail::toTimeout(timeoutTicks)); }
    [[nodiscard]] bool receive(T& value, WaitForeverTag) noexcept { return Implementation::receive(storage_, value, detail::toTimeout(waitForever)); }
    // Inspect without consuming; an empty queue fails immediately unless a wait is requested.
    template<std::integral Rep>
    [[nodiscard]] bool peek(T& value, ::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::peek(storage_, value, detail::toTimeout(timeout));
    }
    [[nodiscard]] bool peek(T& value, Tick timeoutTicks = 0) noexcept { return Implementation::peek(storage_, value, detail::toTimeout(timeoutTicks)); }
    [[nodiscard]] bool peek(T& value, WaitForeverTag) noexcept { return Implementation::peek(storage_, value, detail::toTimeout(waitForever)); }
    // Non-ISR path after the scheduler has started.
    template<std::integral Rep>
    [[nodiscard]] bool sendFromThread(const T& value, ::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::sendFromThread(storage_, value, detail::toTimeout(timeout));
    }
    [[nodiscard]] bool sendFromThread(const T& value, Tick timeoutTicks = 0) noexcept { return Implementation::sendFromThread(storage_, value, detail::toTimeout(timeoutTicks)); }
    [[nodiscard]] bool sendFromThread(const T& value, WaitForeverTag) noexcept { return Implementation::sendFromThread(storage_, value, detail::toTimeout(waitForever)); }
    template<std::integral Rep>
    [[nodiscard]] bool receiveFromThread(T& value, ::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::receiveFromThread(storage_, value, detail::toTimeout(timeout));
    }
    [[nodiscard]] bool receiveFromThread(T& value, Tick timeoutTicks) noexcept { return Implementation::receiveFromThread(storage_, value, detail::toTimeout(timeoutTicks)); }
    [[nodiscard]] bool receiveFromThread(T& value, WaitForeverTag = waitForever) noexcept { return Implementation::receiveFromThread(storage_, value, detail::toTimeout(waitForever)); }
    template<std::integral Rep>
    [[nodiscard]] bool peekFromThread(T& value, ::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::peekFromThread(storage_, value, detail::toTimeout(timeout));
    }
    [[nodiscard]] bool peekFromThread(T& value, Tick timeoutTicks = 0) noexcept { return Implementation::peekFromThread(storage_, value, detail::toTimeout(timeoutTicks)); }
    [[nodiscard]] bool peekFromThread(T& value, WaitForeverTag) noexcept { return Implementation::peekFromThread(storage_, value, detail::toTimeout(waitForever)); }
    // Explicit ISR path; calls from a non-ISR context fail without side effects.
    [[nodiscard]] bool sendFromISR(const T& value) noexcept {
        return Implementation::sendFromISR(storage_, value);
    }
    [[nodiscard]] bool receiveFromISR(T& value) noexcept {
        return Implementation::receiveFromISR(storage_, value);
    }
    [[nodiscard]] bool peekFromISR(T& value) noexcept {
        return Implementation::peekFromISR(storage_, value);
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return Implementation::size(storage_);
    }
    [[nodiscard]] bool reset() noexcept {
        return Implementation::reset(storage_);
    }
    [[nodiscard]] bool empty() const noexcept {
        return size() == 0;
    }
    [[nodiscard]] bool full() const noexcept {
        return size() == Capacity;
    }
private:
    typename Implementation::template Storage<T,Capacity> storage_{};
};
}
