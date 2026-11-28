#pragma once

#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <units/time.h>
#include "BSP/interface/types.hpp"
#include "NomadOS/rtos/objects/mutex/mutex.hpp"
#include "NomadOS/rtos/services/clock.hpp"

namespace os::peripheral::common {

class LockGuard {
public:
    explicit LockGuard(rtos::Mutex& mutex) noexcept : mutex_(&mutex) { mutex_->lock(); }
    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;
    ~LockGuard() noexcept { unlock(); }

    void unlock() noexcept {
        if (mutex_ != nullptr) {
            mutex_->unlock();
            mutex_ = nullptr;
        }
    }

private:
    rtos::Mutex* mutex_;
};

class TryLockGuard {
public:
    explicit TryLockGuard(rtos::Mutex& mutex) noexcept
        : mutex_(mutex), owns_(mutex.try_lock()) {}
    TryLockGuard(const TryLockGuard&) = delete;
    TryLockGuard& operator=(const TryLockGuard&) = delete;
    ~TryLockGuard() noexcept { unlock(); }

    [[nodiscard]] bool ownsLock() const noexcept { return owns_; }
    [[nodiscard]] bool tryLock() noexcept { return owns_ || (owns_ = mutex_.try_lock()); }
    void unlock() noexcept {
        if (owns_) {
            mutex_.unlock();
            owns_ = false;
        }
    }

private:
    rtos::Mutex& mutex_;
    bool owns_;
};

// 拒绝负数或超出 UINT32_MAX 的毫秒值，全外设行为一致。
template<std::integral Rep>
[[nodiscard]] constexpr bool toTimeoutMs(units::time::milliseconds<Rep> timeout,
                                         std::uint32_t& out) noexcept {
    const auto raw = timeout.raw();
    if constexpr (std::is_signed_v<Rep>) {
        if (raw < 0) return false;
    }
    if constexpr (std::numeric_limits<Rep>::digits > std::numeric_limits<std::uint32_t>::digits) {
        if (raw > static_cast<Rep>(UINT32_MAX)) return false;
    }
    out = static_cast<std::uint32_t>(raw);
    return true;
}

// 校验请求，锁等待与硬件传输共享同一超时预算。
template<std::integral Rep, class Fn>
[[nodiscard]] bsp::Status withTimedLock(bool ready_and_valid, rtos::Mutex& mutex,
                                        units::time::milliseconds<Rep> timeout, Fn&& fn) noexcept {
    std::uint32_t budget_ms{};
    if (!ready_and_valid || !toTimeoutMs(timeout, budget_ms)) return bsp::Status::error;
    if (budget_ms == 0u) {
        TryLockGuard lock{mutex};
        return lock.ownsLock() ? bsp::Status::timeout : bsp::Status::busy;
    }
    const auto started_ms = rtos::Clock::nowMs();
    if (!mutex.try_lock_for(units::time::milliseconds<std::uint32_t>{budget_ms}))
        return bsp::Status::timeout;
    struct Unlock {
        rtos::Mutex& m;
        ~Unlock() noexcept { m.unlock(); }
    } unlock{mutex};
    const auto elapsed_ms = rtos::Clock::nowMs() - started_ms;
    if (elapsed_ms >= budget_ms) return bsp::Status::timeout;
    return fn(budget_ms - elapsed_ms);
}

} // namespace os::peripheral::common
