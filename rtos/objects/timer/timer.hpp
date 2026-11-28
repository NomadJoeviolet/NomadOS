#pragma once

#include "NomadOS/rtos/objects/timer/types.hpp"
#include "NomadOS/rtos/interface/timer/backend_concept.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/common/duration_conversion.hpp"
#include <rtos_platform.hpp>
#include <timer/timer_backend.hpp>

namespace os::rtos {
// Initialize serially outside interrupts after the scheduler has started.
// System-lifetime timer; callback, argument and name are borrowed. Commands are
// nonblocking daemon requests; stop is not a barrier against an in-flight callback.
// Start/stop select the calling context; explicit entries reject a wrong context.
class Timer {
    using Implementation = interface::Backend<platform::Active, interface::Resource::timer>;
    static_assert(interface::TimerBackend<Implementation>);
public:
    Timer() noexcept = default;
    using Mode = timer::Mode;
    using Callback = timer::Callback;
    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;
    Timer(Timer&&) = delete;
    Timer& operator=(Timer&&) = delete;
    [[nodiscard]] bool init(timer::Callback callback, void* argument = nullptr, timer::Mode mode = timer::Mode::once, const char* name = nullptr) noexcept {
        return Implementation::init(storage_, callback, argument, mode, name);
    }
    template<std::integral Rep>
    [[nodiscard]] bool start(::units::time::milliseconds<Rep> period) noexcept {
        const auto ticks = detail::toTicks(period, detail::ClockLimits::tickRateHz,
                                           detail::ClockLimits::maxPeriod, detail::Overflow::reject);
        return ticks && Implementation::start(storage_, *ticks);
    }
    [[nodiscard]] bool start(Tick periodTicks) noexcept { return Implementation::start(storage_, periodTicks); }
    [[nodiscard]] bool stop() noexcept {
        return Implementation::stop(storage_);
    }
    template<std::integral Rep>
    [[nodiscard]] bool startFromThread(::units::time::milliseconds<Rep> period) noexcept {
        const auto ticks = detail::toTicks(period, detail::ClockLimits::tickRateHz,
                                           detail::ClockLimits::maxPeriod, detail::Overflow::reject);
        return ticks && Implementation::startFromThread(storage_, *ticks);
    }
    [[nodiscard]] bool startFromThread(Tick periodTicks) noexcept { return Implementation::startFromThread(storage_, periodTicks); }
    [[nodiscard]] bool stopFromThread() noexcept {
        return Implementation::stopFromThread(storage_);
    }
    template<std::integral Rep>
    [[nodiscard]] bool startFromISR(::units::time::milliseconds<Rep> period) noexcept {
        const auto ticks = detail::toTicks(period, detail::ClockLimits::tickRateHz,
                                           detail::ClockLimits::maxPeriod, detail::Overflow::reject);
        return ticks && Implementation::startFromISR(storage_, *ticks);
    }
    [[nodiscard]] bool startFromISR(Tick periodTicks) noexcept { return Implementation::startFromISR(storage_, periodTicks); }
    [[nodiscard]] bool stopFromISR() noexcept {
        return Implementation::stopFromISR(storage_);
    }
private:
    Implementation::Storage storage_{};
};
}
