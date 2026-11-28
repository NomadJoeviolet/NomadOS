#pragma once

#include <atomic>
#include <concepts>
#include <cstdint>
#include <units/time.h>
#include "BSP/interface/types.hpp"
#include "NomadOS/peripheral/common/mutex_guard.hpp"
#include "NomadOS/rtos/objects/mutex/mutex.hpp"
#include "NomadOS/rtos/objects/semaphore/semaphore.hpp"

namespace os::peripheral::common {

struct IdentityScope {
    template<class Step>
    [[nodiscard]] constexpr bsp::Status operator()(Step&& step) const noexcept {
        return step();
    }
};

// 共用通道锁、完成信号量与硬件错误快照，统一同步等待流程。
template<class ErrorFlagsT>
struct SyncChannel {
    rtos::Mutex mutex{};
    rtos::Semaphore done{};
    std::atomic<std::uint32_t> last_error{0u};

    [[nodiscard]] bool init(bool init_async) noexcept {
        return mutex.init() && (!init_async || done.init(1, 0));
    }

    void clearError() noexcept {
        last_error.store(0u, std::memory_order_relaxed);
    }

    void recordError(ErrorFlagsT flags) noexcept {
        last_error.fetch_or(static_cast<std::uint32_t>(flags), std::memory_order_relaxed);
    }

    [[nodiscard]] ErrorFlagsT readError() const noexcept {
        return static_cast<ErrorFlagsT>(last_error.load(std::memory_order_relaxed));
    }

    [[nodiscard]] ErrorFlagsT getError(ErrorFlagsT (*get_err)() noexcept) const noexcept {
        return readError() | get_err();
    }

    void onComplete() noexcept { (void)done.release(); }

    void onHardwareError(ErrorFlagsT flags) noexcept {
        recordError(flags);
        (void)done.release();
    }

    template<std::integral Rep, class TransferFn, class ScopeFn = IdentityScope>
    [[nodiscard]] bsp::Status runBlocking(bool ready_and_valid,
                                          units::time::milliseconds<Rep> timeout,
                                          bool (*is_busy)() noexcept,
                                          TransferFn&& transfer_fn,
                                          ScopeFn&& scope = {}) noexcept {
        return withTimedLock(ready_and_valid, mutex, timeout, [&](std::uint32_t rem_ms) noexcept -> bsp::Status {
            if (is_busy()) return bsp::Status::busy;
            return scope([&]() noexcept -> bsp::Status {
                clearError();
                return transfer_fn(rem_ms);
            });
        });
    }

    template<std::integral Rep, class StartFn, class ScopeFn = IdentityScope>
    [[nodiscard]] bsp::Status runAsync(bool ready_and_valid,
                                       units::time::milliseconds<Rep> timeout,
                                       bool (*is_busy)() noexcept,
                                       bsp::Status (*abort_fn)() noexcept,
                                       StartFn&& start_fn,
                                       ScopeFn&& scope = {}) noexcept {
        return withTimedLock(ready_and_valid, mutex, timeout, [&](std::uint32_t rem_ms) noexcept -> bsp::Status {
            if (is_busy()) return bsp::Status::busy;
            return scope([&]() noexcept -> bsp::Status {
                return wait(rem_ms, start_fn, abort_fn);
            });
        });
    }

private:
    template<class StartFn>
    [[nodiscard]] bsp::Status wait(std::uint32_t rem_ms, StartFn&& start_fn,
                                   bsp::Status (*abort_fn)() noexcept) noexcept {
        (void)done.acquireFromThread(rtos::Tick{0});
        clearError();
        const auto st = start_fn();
        if (st != bsp::Status::ok) return st;
        if (done.acquireFromThread(units::time::milliseconds<std::uint32_t>{rem_ms})) {
            if (readError() == ErrorFlagsT::none) return bsp::Status::ok;
            (void)abort_fn();
            (void)done.acquireFromThread(rtos::Tick{0});
            return bsp::Status::error;
        }
        (void)abort_fn();
        (void)done.acquireFromThread(rtos::Tick{0});
        return bsp::Status::timeout;
    }
};

} // namespace os::peripheral::common
