#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "detail/event_group.hpp"

namespace os::rtos::interface {
template<> struct Backend<platform::FreeRtos, Resource::eventGroup> {
    static constexpr std::uint32_t usableBits = platform::freertos::event_group::detail::usableBits;
    using Storage = platform::freertos::event_group::detail::Storage;
    static bool init(Storage& storage) noexcept {
        return platform::freertos::event_group::detail::init(storage);
    }
    static bool set(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::detail::set(storage, bits);
    }
    static bool clear(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::detail::clear(storage, bits);
    }
    static bool setFromThread(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::detail::setFromThread(storage, bits);
    }
    static bool clearFromThread(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::detail::clearFromThread(storage, bits);
    }
    static std::uint32_t get(const Storage& storage) noexcept {
        return platform::freertos::event_group::detail::get(storage);
    }
    static std::uint32_t wait(Storage& storage, std::uint32_t mask, event_group::WaitMode mode, bool clearOnExit, Timeout timeout) noexcept {
        return platform::freertos::event_group::detail::wait(storage, mask, mode, clearOnExit, timeout);
    }
    static bool setFromISR(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::detail::setFromISR(storage, bits);
    }
    static bool clearFromISR(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::detail::clearFromISR(storage, bits);
    }
};
}
