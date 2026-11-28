#pragma once

#include "NomadOS/rtos/interface/types.hpp"

namespace os::rtos::platform::freertos::clock::detail {
Tick nowTicks() noexcept;
struct MillisecondSnapshot {
    Tick ticks;
    std::uint32_t milliseconds;
    // Fractional milliseconds, in units of 1/configTICK_RATE_HZ ms.
    std::uint32_t remainder;
};
MillisecondSnapshot sampleMilliseconds() noexcept;
std::uint32_t nowMs() noexcept;
bool hasHighResolutionCounter() noexcept;
std::uint32_t highResolutionCount() noexcept;
std::uint32_t highResolutionFrequencyHz() noexcept;
}
