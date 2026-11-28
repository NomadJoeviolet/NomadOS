#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/thread/action_concept.hpp"
#include "NomadOS/rtos/common/duration_conversion.hpp"
#include <rtos_platform.hpp>
#include <thread/thread_action_backend.hpp>

namespace os::rtos::detail {
using ThreadActionBackend = interface::Backend<platform::Active, interface::Resource::threadAction>;
static_assert(interface::ThreadActionBackend<ThreadActionBackend>);

template<std::integral Rep>
constexpr bool validTickCount(Rep ticks) noexcept {
    if constexpr (std::is_signed_v<Rep>) {
        if (ticks < 0) return false;
    }
    if constexpr (std::numeric_limits<Rep>::digits > 32) {
        if (ticks > static_cast<Rep>(UINT32_MAX)) return false;
    }
    return true;
}
} // namespace os::rtos::detail

namespace os {
// Integer counts are native ticks; units::time::milliseconds selects milliseconds.
template<std::integral Rep>
inline bool delay(::units::time::milliseconds<Rep> timeout) noexcept {
    const auto ticks = rtos::detail::toTicks(timeout, rtos::detail::ClockLimits::tickRateHz,
        rtos::detail::ClockLimits::maxFiniteWait, rtos::detail::Overflow::reject);
    return ticks && rtos::detail::ThreadActionBackend::delay_ticks(*ticks);
}
template<std::integral Rep>
inline bool delay(Rep ticks) noexcept {
    return rtos::detail::validTickCount(ticks) &&
        rtos::detail::ThreadActionBackend::delay_ticks(static_cast<rtos::Tick>(ticks));
}

// Absolute deadlines use the matching Clock::nowMs() or Clock::nowTicks() epoch.
template<std::integral Rep>
inline bool delay_until(::units::time::milliseconds<Rep> absoluteMilliseconds) noexcept {
    const auto deadline = absoluteMilliseconds.raw();
    if (!rtos::detail::validTickCount(deadline)) return false;
    return rtos::detail::ThreadActionBackend::delay_until_ms(static_cast<std::uint32_t>(deadline));
}
template<std::integral Rep>
inline bool delay_until(Rep absoluteTick) noexcept {
    return rtos::detail::validTickCount(absoluteTick) &&
        rtos::detail::ThreadActionBackend::delay_until_ticks(static_cast<rtos::Tick>(absoluteTick));
}
inline void yield() noexcept { rtos::detail::ThreadActionBackend::yield(); }
} // namespace os
