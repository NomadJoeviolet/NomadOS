#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/common/duration_conversion.hpp"
#include "NomadOS/rtos/interface/clock/backend_concept.hpp"
#include <rtos_platform.hpp>
#include <clock/clock_backend.hpp>

namespace os::rtos {
class Clock final {
    using Implementation = interface::Backend<platform::Active, interface::Resource::clock>;
    static_assert(interface::ClockBackend<Implementation>);
public:
    static Tick nowTicks() noexcept {
        return Implementation::nowTicks();
    }
    static constexpr std::uint32_t tickFrequencyHz() noexcept {
        return Implementation::tickRateHz;
    }
    static Tick ticksFromMsCeil(std::uint32_t ms) noexcept {
        return *detail::toTicks(ms, Implementation::tickRateHz, Implementation::maxFiniteWait, detail::Overflow::saturate);
    }
    static std::uint32_t nowMs() noexcept {
        return Implementation::nowMs();
    }
    static bool hasHighResolutionCounter() noexcept {
        return Implementation::hasHighResolutionCounter();
    }
    static std::uint32_t highResolutionCount() noexcept {
        return Implementation::highResolutionCount();
    }
    static std::uint32_t highResolutionFrequencyHz() noexcept {
        return Implementation::highResolutionFrequencyHz();
    }
};
}
