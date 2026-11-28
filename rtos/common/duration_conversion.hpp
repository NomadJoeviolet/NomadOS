#pragma once

#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include <rtos_platform.hpp>
#include <clock/clock_backend.hpp>
#include <concepts>
#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>
#include <units/time.h>

namespace os::rtos::detail {
enum class Overflow { saturate, reject };

// The count is non-negative and already checked against INT64_MAX.
constexpr std::optional<Tick> toTicks(std::uint64_t ms, std::uint32_t hz,
                                      Tick max, Overflow overflow) noexcept {
    if (hz == 0) return std::nullopt;
    if (ms == 0) return Tick{0};
    const auto excess = overflow == Overflow::saturate
        ? std::optional<Tick>{max} : std::nullopt;
    if (hz == 1000) return ms > max ? excess : std::optional<Tick>{static_cast<Tick>(ms)};
    const auto seconds = ms / 1000U;
    if (seconds > max / hz) return excess;
    const auto whole = seconds * hz;
    const auto fraction = ((ms % 1000U) * hz + 999U) / 1000U;
    if (fraction > max - whole) return excess;
    return static_cast<Tick>(whole + fraction);
}

// Deducing the representation prevents cross-unit or floating conversion before validation.
template<std::integral Rep>
constexpr std::optional<Tick> toTicks(::units::time::milliseconds<Rep> duration,
                                      std::uint32_t hz, Tick max, Overflow overflow) noexcept {
    const auto count = duration.raw();
    if constexpr (std::is_signed_v<Rep>) {
        if (count < 0) return std::nullopt;
    }
    if constexpr (std::numeric_limits<Rep>::digits > 63) {
        if (count > static_cast<Rep>(std::numeric_limits<std::int64_t>::max())) return std::nullopt;
    }
    return toTicks(static_cast<std::uint64_t>(count), hz, max, overflow);
}

using ClockLimits = interface::Backend<platform::Active, interface::Resource::clock>;
constexpr Timeout toTimeout(Tick ticks) noexcept {
    return ticks <= ClockLimits::maxFiniteWait ? Timeout{ticks} : Timeout::invalid();
}
template<std::integral Rep>
constexpr Timeout toTimeout(::units::time::milliseconds<Rep> duration) noexcept {
    const auto ticks = toTicks(duration, ClockLimits::tickRateHz, ClockLimits::maxFiniteWait, Overflow::saturate);
    return ticks ? Timeout{*ticks} : Timeout::invalid();
}
constexpr Timeout toTimeout(WaitForeverTag) noexcept { return Timeout::infinite(); }
} // namespace os::rtos::detail
