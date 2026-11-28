#pragma once

#include <freertos_layout.hpp>

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "NomadOS/rtos/platform/freertos/clock/detail/clock.hpp"

namespace os::rtos::interface {
template<> struct Backend<platform::FreeRtos, Resource::clock> {
    static constexpr std::uint32_t tickRateHz = platform::freertos::layout::tickRateHz;
    static constexpr Tick maxFiniteWait = platform::freertos::layout::maxFiniteWait;
    static constexpr Tick maxPeriod = platform::freertos::layout::maxPeriod;
    static Tick nowTicks() noexcept {
        return platform::freertos::clock::detail::nowTicks();
    }
    static std::uint32_t nowMs() noexcept {
        return platform::freertos::clock::detail::nowMs();
    }
    static bool hasHighResolutionCounter() noexcept {
        return platform::freertos::clock::detail::hasHighResolutionCounter();
    }
    static std::uint32_t highResolutionCount() noexcept {
        return platform::freertos::clock::detail::highResolutionCount();
    }
    static std::uint32_t highResolutionFrequencyHz() noexcept {
        return platform::freertos::clock::detail::highResolutionFrequencyHz();
    }
};
}
