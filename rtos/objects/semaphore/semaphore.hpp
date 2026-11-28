#pragma once

#include "NomadOS/rtos/interface/semaphore/backend_concept.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/common/duration_conversion.hpp"
#include <rtos_platform.hpp>
#include <semaphore/semaphore_backend.hpp>

namespace os::rtos {
// System-lifetime binary (maxCount == 1) or counting semaphore.
// Initialize serially outside interrupts after the scheduler has started and retain storage until the kernel stops.
// acquire() waits forever in a task and polls in an ISR; explicit ISR waits must be zero.
class Semaphore {
    using Implementation = interface::Backend<platform::Active, interface::Resource::semaphore>;
    static_assert(interface::SemaphoreBackend<Implementation>);
public:
    Semaphore() noexcept = default;
    Semaphore(const Semaphore&) = delete;
    Semaphore& operator=(const Semaphore&) = delete;
    Semaphore(Semaphore&&) = delete;
    Semaphore& operator=(Semaphore&&) = delete;
    [[nodiscard]] bool init(std::uint32_t maxCount, std::uint32_t initialCount = 0) noexcept {
        return Implementation::init(storage_, maxCount, initialCount);
    }
    [[nodiscard]] bool acquire() noexcept {
        return Implementation::acquire(storage_);
    }
    template<std::integral Rep>
    [[nodiscard]] bool acquire(::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::acquire(storage_, detail::toTimeout(timeout));
    }
    [[nodiscard]] bool acquire(Tick timeoutTicks) noexcept { return Implementation::acquire(storage_, detail::toTimeout(timeoutTicks)); }
    [[nodiscard]] bool acquire(WaitForeverTag) noexcept { return Implementation::acquire(storage_, detail::toTimeout(waitForever)); }
    template<std::integral Rep>
    [[nodiscard]] bool acquireFromThread(::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::acquireFromThread(storage_, detail::toTimeout(timeout));
    }
    [[nodiscard]] bool acquireFromThread(Tick timeoutTicks) noexcept { return Implementation::acquireFromThread(storage_, detail::toTimeout(timeoutTicks)); }
    [[nodiscard]] bool acquireFromThread(WaitForeverTag = waitForever) noexcept { return Implementation::acquireFromThread(storage_, detail::toTimeout(waitForever)); }
    [[nodiscard]] bool acquireFromISR() noexcept {
        return Implementation::acquireFromISR(storage_);
    }
    [[nodiscard]] bool release() noexcept {
        return Implementation::release(storage_);
    }
    [[nodiscard]] bool releaseFromThread() noexcept {
        return Implementation::releaseFromThread(storage_);
    }
    [[nodiscard]] bool releaseFromISR() noexcept {
        return Implementation::releaseFromISR(storage_);
    }
    [[nodiscard]] std::uint32_t count() const noexcept {
        return Implementation::count(storage_);
    }
private:
    Implementation::Storage storage_{};
};
}
