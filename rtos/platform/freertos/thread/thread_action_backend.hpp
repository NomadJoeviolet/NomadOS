#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/platform/platform.hpp"

namespace os::rtos::platform::freertos::thread {
bool delay_until_ms(std::uint32_t) noexcept;
bool delay_ticks(Tick) noexcept;
bool delay_until_ticks(Tick) noexcept;
void yield() noexcept;
} // namespace os::rtos::platform::freertos::thread

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::threadAction> {
    static bool delay_until_ms(std::uint32_t ms) noexcept {
        return platform::freertos::thread::delay_until_ms(ms);
    }
    static bool delay_ticks(Tick ticks) noexcept {
        return platform::freertos::thread::delay_ticks(ticks);
    }
    static bool delay_until_ticks(Tick ticks) noexcept {
        return platform::freertos::thread::delay_until_ticks(ticks);
    }
    static void yield() noexcept { platform::freertos::thread::yield(); }
};
} // namespace os::rtos::interface
