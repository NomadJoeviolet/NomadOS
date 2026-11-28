#pragma once

#include "NomadOS/rtos/objects/event_group/types.hpp"
#include "NomadOS/rtos/interface/event_group/backend_concept.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/common/duration_conversion.hpp"
#include <rtos_platform.hpp>
#include <event_group/event_group_backend.hpp>

namespace os::rtos {
// Initialize serially outside interrupts after the scheduler has started.
// System-lifetime event bits (0..23). Deferred ISR commands borrow this object.
// All-mode timeouts preserve partial bits; negative waits fail, zero polls.
// Set/clear select the calling context; waits require thread context.
class EventGroup {
    using Implementation = interface::Backend<platform::Active, interface::Resource::eventGroup>;
    static_assert(interface::EventGroupBackend<Implementation>);
public:
    EventGroup() noexcept = default;
    using WaitMode = event_group::WaitMode;
    static constexpr std::uint32_t usableBits = Implementation::usableBits;
    EventGroup(const EventGroup&) = delete;
    EventGroup& operator=(const EventGroup&) = delete;
    EventGroup(EventGroup&&) = delete;
    EventGroup& operator=(EventGroup&&) = delete;
    [[nodiscard]] bool init() noexcept {
        return Implementation::init(storage_);
    }
    [[nodiscard]] bool set(std::uint32_t bits) noexcept {
        return Implementation::set(storage_, bits);
    }
    [[nodiscard]] bool clear(std::uint32_t bits) noexcept {
        return Implementation::clear(storage_, bits);
    }
    [[nodiscard]] bool setFromThread(std::uint32_t bits) noexcept {
        return Implementation::setFromThread(storage_, bits);
    }
    [[nodiscard]] bool clearFromThread(std::uint32_t bits) noexcept {
        return Implementation::clearFromThread(storage_, bits);
    }
    [[nodiscard]] std::uint32_t get() const noexcept {
        return Implementation::get(storage_);
    }
    template<std::integral Rep>
    [[nodiscard]] std::uint32_t wait(std::uint32_t mask, event_group::WaitMode mode, bool clearOnExit, ::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::wait(storage_, mask, mode, clearOnExit, detail::toTimeout(timeout));
    }
    [[nodiscard]] std::uint32_t wait(std::uint32_t mask, event_group::WaitMode mode, bool clearOnExit, Tick timeoutTicks) noexcept {
        return Implementation::wait(storage_, mask, mode, clearOnExit, detail::toTimeout(timeoutTicks));
    }
    [[nodiscard]] std::uint32_t wait(std::uint32_t mask, event_group::WaitMode mode = event_group::WaitMode::any, bool clearOnExit = true, WaitForeverTag = waitForever) noexcept {
        return Implementation::wait(storage_, mask, mode, clearOnExit, detail::toTimeout(waitForever));
    }
    template<std::integral Rep>
    [[nodiscard]] std::uint32_t waitFromThread(std::uint32_t mask, event_group::WaitMode mode, bool clearOnExit, ::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::wait(storage_, mask, mode, clearOnExit, detail::toTimeout(timeout));
    }
    [[nodiscard]] std::uint32_t waitFromThread(std::uint32_t mask, event_group::WaitMode mode, bool clearOnExit, Tick timeoutTicks) noexcept {
        return Implementation::wait(storage_, mask, mode, clearOnExit, detail::toTimeout(timeoutTicks));
    }
    [[nodiscard]] std::uint32_t waitFromThread(std::uint32_t mask, event_group::WaitMode mode = event_group::WaitMode::any, bool clearOnExit = true, WaitForeverTag = waitForever) noexcept {
        return Implementation::wait(storage_, mask, mode, clearOnExit, detail::toTimeout(waitForever));
    }
    [[nodiscard]] bool setFromISR(std::uint32_t bits) noexcept {
        return Implementation::setFromISR(storage_, bits);
    }
    [[nodiscard]] bool clearFromISR(std::uint32_t bits) noexcept {
        return Implementation::clearFromISR(storage_, bits);
    }
private:
    Implementation::Storage storage_{};
};
}
