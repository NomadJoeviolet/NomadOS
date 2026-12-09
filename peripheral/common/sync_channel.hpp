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
    [[nodiscard]] constexpr bsp::Status operator()(Step&& step) const noexcept { return step(); }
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

    void clearError() noexcept { last_error.store(0u, std::memory_order_relaxed); }

    void recordError(ErrorFlagsT flags) noexcept {
        last_error.store(last_error.load(std::memory_order_relaxed) | static_cast<std::uint32_t>(flags),
                         std::memory_order_relaxed);
    }

    [[nodiscard]] ErrorFlagsT readError() const noexcept {
        return static_cast<ErrorFlagsT>(last_error.load(std::memory_order_relaxed));
    }

    [[nodiscard]] ErrorFlagsT getError(ErrorFlagsT (*get_err)() noexcept) const noexcept {
        return readError() | get_err();
    }

    void onComplete() noexcept { (void)done.releaseFromISR(); }

    void onHardwareError(ErrorFlagsT flags) noexcept {
        recordError(flags);
        (void)done.releaseFromISR();
    }

    template<std::integral Rep, class TransferFn, class ScopeFn = IdentityScope>
    [[nodiscard]] bsp::Status runBlocking(bool ready_and_valid, units::time::milliseconds<Rep> timeout,
                                          TransferFn&& transfer_fn, ScopeFn&& scope = {}) noexcept {
        return withTimedLock(ready_and_valid, mutex, timeout, [&](std::uint32_t rem_ms) noexcept -> bsp::Status {
            return scope([&]() noexcept -> bsp::Status {
                clearError();
                return transfer_fn(rem_ms);
            });
        });
    }

    template<std::integral Rep, class StartFn, class ScopeFn = IdentityScope>
    [[nodiscard]] bsp::Status runAsync(bool ready_and_valid, units::time::milliseconds<Rep> timeout,
                                       bsp::Status (*abort_fn)() noexcept, StartFn&& start_fn,
                                       ScopeFn&& scope = {}) noexcept {
        return withTimedLock(ready_and_valid, mutex, timeout, [&](std::uint32_t rem_ms) noexcept -> bsp::Status {
            return scope([&]() noexcept -> bsp::Status {
                (void)done.acquireFromThread(rtos::Tick{0});
                clearError();
                if (const auto st = start_fn(); st != bsp::Status::ok) return st;
                if (done.acquireFromThread(units::time::milliseconds<std::uint32_t>{rem_ms}))
                    return readError() == ErrorFlagsT::none ? bsp::Status::ok : bsp::Status::error;
                (void)abort_fn();
                return bsp::Status::timeout;
            });
        });
    }
};

} // namespace os::peripheral::common
