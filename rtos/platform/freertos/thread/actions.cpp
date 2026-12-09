#include "NomadOS/rtos/platform/freertos/thread/thread_action_backend.hpp"
#include "NomadOS/rtos/platform/freertos/clock/clock_backend.hpp"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include "NomadOS/rtos/platform/freertos/common/critical_guard.hpp"
#include "task.h"

namespace os::rtos::platform::freertos::thread {
bool delay_ticks(Tick ticks) noexcept {
    if (ticks >= portMAX_DELAY || !common::inRunningTask())
        return false;
    vTaskDelay(ticks);
    return true;
}

bool delay_until_ticks(Tick absoluteTick) noexcept {
    if (!common::inRunningTask())
        return false;
    auto sampled = xTaskGetTickCount();
    const auto distance = static_cast<Tick>(absoluteTick - sampled);
    if (!distance || distance >= 0x80000000U)
        return false;
    return xTaskDelayUntil(&sampled, distance) != pdFALSE;
}

bool delay_until_ms(std::uint32_t absoluteMilliseconds) noexcept {
    if constexpr (configTICK_RATE_HZ == 1000U) {
        return delay_until_ticks(absoluteMilliseconds);
    } else {
        if (!common::inRunningTask())
            return false;
        TickType_t sampled{}, distance{};
        {
            const common::CriticalGuard guard;
            const auto snapshot = clock::sampleMilliseconds();
            const auto milliseconds =
                static_cast<std::uint32_t>(absoluteMilliseconds - snapshot.milliseconds);
            if (!milliseconds || milliseconds >= 0x80000000U)
                return false;
            const auto scaled =
                std::uint64_t(milliseconds) * configTICK_RATE_HZ - snapshot.remainder;
            const auto ticks = (scaled + 999U) / 1000U;
            if (!ticks || ticks >= portMAX_DELAY)
                return false;
            distance = static_cast<TickType_t>(ticks);
            sampled = snapshot.ticks;
        }
        return xTaskDelayUntil(&sampled, distance) != pdFALSE;
    }
}

void yield() noexcept {
    if (common::inRunningTask())
        taskYIELD();
}
} // namespace os::rtos::platform::freertos::thread
