#pragma once

#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/platform/platform.hpp"

namespace os::rtos::platform::freertos::clock {
struct MillisecondSnapshot {
    Tick ticks;
    std::uint32_t milliseconds;
    // Fractional milliseconds, in units of 1/configTICK_RATE_HZ ms.
    std::uint32_t remainder;
};

Tick nowTicks() noexcept;
MillisecondSnapshot sampleMilliseconds() noexcept;
std::uint32_t nowMs() noexcept;
bool hasHighResolutionCounter() noexcept;
std::uint32_t highResolutionCount() noexcept;
std::uint32_t highResolutionFrequencyHz() noexcept;
} // namespace os::rtos::platform::freertos::clock

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::clock> {
    static constexpr std::uint32_t tickRateHz = platform::freertos::layout::tickRateHz;
    static constexpr Tick maxFiniteWait = platform::freertos::layout::maxFiniteWait;
    static constexpr Tick maxPeriod = platform::freertos::layout::maxPeriod;
    static Tick nowTicks() noexcept { return platform::freertos::clock::nowTicks(); }
    static std::uint32_t nowMs() noexcept { return platform::freertos::clock::nowMs(); }
    static bool hasHighResolutionCounter() noexcept {
        return platform::freertos::clock::hasHighResolutionCounter();
    }
    static std::uint32_t highResolutionCount() noexcept {
        return platform::freertos::clock::highResolutionCount();
    }
    static std::uint32_t highResolutionFrequencyHz() noexcept {
        return platform::freertos::clock::highResolutionFrequencyHz();
    }
};
} // namespace os::rtos::interface
