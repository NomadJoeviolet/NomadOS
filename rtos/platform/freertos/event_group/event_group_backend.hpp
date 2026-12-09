#pragma once

#include <cstdint>
#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/objects/event_group/types.hpp"
#include "NomadOS/rtos/platform/platform.hpp"

namespace os::rtos::platform::freertos::event_group {
using WaitMode = os::rtos::event_group::WaitMode;
inline constexpr std::uint32_t usableBits = 0x00ffffffU;
struct Storage {
    alignas(layout::eventGroupAlign) std::byte control[layout::eventGroupBytes]{};
    void* handle{};
};
bool init(Storage&) noexcept;
bool set(Storage&, std::uint32_t bits) noexcept;
bool clear(Storage&, std::uint32_t bits) noexcept;
bool setFromThread(Storage&, std::uint32_t bits) noexcept;
bool clearFromThread(Storage&, std::uint32_t bits) noexcept;
std::uint32_t get(const Storage&) noexcept;
std::uint32_t wait(Storage&, std::uint32_t mask, WaitMode mode, bool clearOnExit, Timeout timeout) noexcept;
bool setFromISR(Storage&, std::uint32_t bits) noexcept;
bool clearFromISR(Storage&, std::uint32_t bits) noexcept;
} // namespace os::rtos::platform::freertos::event_group

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::eventGroup> {
    static constexpr std::uint32_t usableBits = platform::freertos::event_group::usableBits;
    using Storage = platform::freertos::event_group::Storage;
    static bool init(Storage& storage) noexcept {
        return platform::freertos::event_group::init(storage);
    }
    static bool set(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::set(storage, bits);
    }
    static bool clear(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::clear(storage, bits);
    }
    static bool setFromThread(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::setFromThread(storage, bits);
    }
    static bool clearFromThread(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::clearFromThread(storage, bits);
    }
    static std::uint32_t get(const Storage& storage) noexcept {
        return platform::freertos::event_group::get(storage);
    }
    static std::uint32_t wait(Storage& storage, std::uint32_t mask, event_group::WaitMode mode, bool clearOnExit, Timeout timeout) noexcept {
        return platform::freertos::event_group::wait(storage, mask, mode, clearOnExit, timeout);
    }
    static bool setFromISR(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::setFromISR(storage, bits);
    }
    static bool clearFromISR(Storage& storage, std::uint32_t bits) noexcept {
        return platform::freertos::event_group::clearFromISR(storage, bits);
    }
};
} // namespace os::rtos::interface
