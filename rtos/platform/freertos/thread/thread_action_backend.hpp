#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "NomadOS/rtos/platform/freertos/thread/detail/actions.hpp"

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::threadAction> {
    static bool delay_until_ms(std::uint32_t ms) noexcept { return platform::freertos::thread::detail::delay_until_ms(ms); }
    static bool delay_ticks(Tick ticks) noexcept { return platform::freertos::thread::detail::delay_ticks(ticks); }
    static bool delay_until_ticks(Tick ticks) noexcept { return platform::freertos::thread::detail::delay_until_ticks(ticks); }
    static void yield() noexcept { return platform::freertos::thread::detail::yield(); }
};
} // namespace os::rtos::interface
