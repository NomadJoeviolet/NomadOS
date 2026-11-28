#pragma once

#include "NomadOS/rtos/interface/types.hpp"

namespace os::rtos::platform::freertos::thread::detail {
bool delay_until_ms(std::uint32_t) noexcept;
bool delay_ticks(Tick) noexcept;
bool delay_until_ticks(Tick) noexcept;
void yield() noexcept;
} // namespace os::rtos::platform::freertos::thread::detail
