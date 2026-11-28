#pragma once

#include <cstdint>

#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/objects/event_group/types.hpp"

namespace os::rtos::platform::freertos::event_group::detail {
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
}
