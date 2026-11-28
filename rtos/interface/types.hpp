#pragma once

#include <cstdint>

namespace os::rtos {

using Tick = std::uint32_t;
struct WaitForeverTag {};
inline constexpr WaitForeverTag waitForever{};
struct Timeout {
    Tick ticks{};
    bool forever{};
    bool valid{true};
    static constexpr Timeout zero() noexcept { return {}; }
    static constexpr Timeout infinite() noexcept { return {0, true}; }
    static constexpr Timeout invalid() noexcept { return {0, false, false}; }
    constexpr bool isZero() const noexcept { return valid && !forever && ticks == 0; }
};

} // namespace os::rtos
