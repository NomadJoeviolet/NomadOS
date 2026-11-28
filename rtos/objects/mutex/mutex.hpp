#pragma once

#include "NomadOS/rtos/interface/mutex/backend_concept.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/common/duration_conversion.hpp"
#include "NomadOS/core/diagnostics/panic.hpp"
#include <rtos_platform.hpp>
#include <mutex/mutex_backend.hpp>

namespace os::rtos {
// Initialize serially outside interrupts after the scheduler has started.
// Scoped or static nonrecursive mutex. Serialize init and destroy and withdraw
// all borrowers before destroy or scope exit. Destroy fails while locked.
class Mutex {
    using Implementation = interface::Backend<platform::Active, interface::Resource::mutex>;
    static_assert(interface::MutexBackend<Implementation>);
public:
    Mutex() noexcept = default;
    ~Mutex() noexcept { if (!destroy()) os::panic("Mutex destruction requires an unlocked mutex outside ISR context"); }
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;
    Mutex(Mutex&&) = delete;
    Mutex& operator=(Mutex&&) = delete;
    [[nodiscard]] bool init() noexcept {
        return Implementation::init(storage_);
    }
    [[nodiscard]] bool destroy() noexcept {
        return Implementation::destroy(storage_);
    }
    void lock() noexcept {
        return Implementation::lock(storage_);
    }
    [[nodiscard]] bool try_lock() noexcept {
        return Implementation::try_lock(storage_);
    }
    template<std::integral Rep>
    [[nodiscard]] bool try_lock_for(::units::time::milliseconds<Rep> timeout) noexcept {
        return Implementation::try_lock_for(storage_, detail::toTimeout(timeout));
    }
    [[nodiscard]] bool try_lock_for(Tick timeoutTicks) noexcept {
        return Implementation::try_lock_for(storage_, detail::toTimeout(timeoutTicks));
    }
    [[nodiscard]] bool try_lock_for(WaitForeverTag) noexcept {
        return Implementation::try_lock_for(storage_, detail::toTimeout(waitForever));
    }
    void unlock() noexcept {
        return Implementation::unlock(storage_);
    }
private:
    Implementation::Storage storage_{};
};
}
