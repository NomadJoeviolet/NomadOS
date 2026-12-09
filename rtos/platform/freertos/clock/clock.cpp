#include "NomadOS/rtos/platform/freertos/clock/clock_backend.hpp"
#include "NomadOS/rtos/platform/freertos/common/critical_guard.hpp"
#include "BSP/interface/core/cpu.hpp"
#include "FreeRTOS.h"
#include "task.h"

static_assert(sizeof(TickType_t) == sizeof(os::rtos::Tick));
static_assert(portTICK_TYPE_IS_ATOMIC == 1, "Clock::nowTicks assumes atomic 32-bit TickType_t read");
static_assert(configTICK_RATE_HZ > 0);

namespace os::rtos::platform::freertos::clock {
static_assert(layout::tickRateHz == configTICK_RATE_HZ);
static_assert(layout::maxFiniteWait == static_cast<Tick>(portMAX_DELAY - 1U));
static_assert(layout::maxPeriod == static_cast<Tick>(portMAX_DELAY));

Tick nowTicks() noexcept {
    // Atomic 32-bit read on Cortex-M; safe in tasks and all ISRs (including zero-jitter ISRs).
    return xTaskGetTickCount();
}

MillisecondSnapshot sampleMilliseconds() noexcept {
    if constexpr (configTICK_RATE_HZ == 1000U) {
        const auto ticks = nowTicks();
        return {ticks, ticks, 0};
    } else {
        if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) {
            const auto ticks = nowTicks();
            const auto scaled = std::uint64_t(ticks) * 1000U;
            return {ticks, static_cast<std::uint32_t>(scaled / configTICK_RATE_HZ),
                    static_cast<std::uint32_t>(scaled % configTICK_RATE_HZ)};
        }
        static Tick lastTicks{};
        static std::uint32_t milliseconds{};
        static std::uint32_t remainder{};
        const common::CriticalGuard guard;
        const auto ticks = nowTicks();
        const auto elapsed = static_cast<Tick>(ticks - lastTicks);
        lastTicks = ticks;
        const auto scaled = std::uint64_t(elapsed) * 1000U + remainder;
        milliseconds += static_cast<std::uint32_t>(scaled / configTICK_RATE_HZ);
        remainder = static_cast<std::uint32_t>(scaled % configTICK_RATE_HZ);
        return {ticks, milliseconds, remainder};
    }
}

std::uint32_t nowMs() noexcept {
    return sampleMilliseconds().milliseconds;
}

bool hasHighResolutionCounter() noexcept {
    return bsp::Cpu::hasHighResolutionCounter();
}

// 有硬件周期计数器时直通读取；无硬件计数器（如 M0/M0+）平滑回退至单调系统 Tick，保证频率恒 > 0。
std::uint32_t highResolutionCount() noexcept {
    return bsp::Cpu::hasHighResolutionCounter()
        ? bsp::Cpu::highResolutionCount()
        : static_cast<std::uint32_t>(nowTicks());
}

std::uint32_t highResolutionFrequencyHz() noexcept {
    const auto hz = bsp::Cpu::highResolutionFrequencyHz();
    return hz != 0U ? hz : static_cast<std::uint32_t>(configTICK_RATE_HZ);
}
} // namespace os::rtos::platform::freertos::clock
