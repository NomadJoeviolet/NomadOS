#include "NomadOS/rtos/platform/freertos/thread/detail/actions.hpp"
#include "NomadOS/rtos/platform/freertos/clock/detail/clock.hpp"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include "NomadOS/rtos/platform/freertos/common/critical_guard.hpp"
#include "task.h"

namespace os::rtos::platform::freertos::thread::detail {
bool delay_ticks(Tick ticks) noexcept {
    if (!ticks)
        return true;
    if (ticks >= portMAX_DELAY || !common::canBlock())
        return false;
    vTaskDelay(ticks);
    return true;
}

bool delay_until_ticks(Tick absoluteTick) noexcept {
    if (!common::canBlock())
        return false;
    auto sampled = xTaskGetTickCount();
    const auto distance = static_cast<Tick>(absoluteTick - sampled);
    if (!distance || distance >= 0x80000000U)
        return false;
    return xTaskDelayUntil(&sampled, distance) != pdFALSE;
}

bool delay_until_ms(std::uint32_t absoluteMilliseconds) noexcept {
    if (!common::canBlock())
        return false;
    TickType_t sampled{}, distance{};
    {
        // Clock's epoch and fractional phase must belong to this same native
        // tick. Native absolute blocking occurs only after releasing the guard.
        const common::CriticalGuard guard;
        const auto snapshot = clock::detail::sampleMilliseconds();
        const auto milliseconds = static_cast<std::uint32_t>(absoluteMilliseconds - snapshot.milliseconds);
        if (!milliseconds || milliseconds >= 0x80000000U)
            return false;
        if constexpr (configTICK_RATE_HZ == 1000U) {
            // At 1 kHz the clock snapshot has zero fractional remainder.
            if (milliseconds >= portMAX_DELAY)
                return false;
            distance = static_cast<TickType_t>(milliseconds);
        } else {
            const auto scaled = std::uint64_t(milliseconds) * configTICK_RATE_HZ - snapshot.remainder;
            const auto ticks = (scaled + 999U) / 1000U;
            // Millisecond ordering is unambiguous within its half-range. Native
            // delay-until handles the full finite tick interval, including wrap.
            if (!ticks || ticks >= portMAX_DELAY)
                return false;
            distance = static_cast<TickType_t>(ticks);
        }
        sampled = snapshot.ticks;
    }
    return xTaskDelayUntil(&sampled, distance) != pdFALSE;
}

void yield() noexcept {
    if (common::canBlock())
        taskYIELD();
}

} // namespace os::rtos::platform::freertos::thread::detail
