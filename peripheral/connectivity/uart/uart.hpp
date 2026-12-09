#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include "BSP/interface/peripheral/uart/backend_concept.hpp"
#include "BSP/interface/peripheral/uart/uart_traits.hpp"
#include "NomadOS/config.hpp"
#include "NomadOS/core/signal/signal.hpp"
#include "NomadOS/peripheral/common/mutex_guard.hpp"
#include "NomadOS/peripheral/common/resource_owner.hpp"
#include "NomadOS/peripheral/common/sync_channel.hpp"
#include "NomadOS/peripheral/connectivity/uart/frame_processor.hpp"
#include "NomadOS/rtos/objects/critical_section/critical_section.hpp"
#include "NomadOS/rtos/objects/mutex/mutex.hpp"
#include "NomadOS/rtos/services/clock.hpp"

namespace os::uart::detail {
using StepFn = std::uint32_t (*)();
[[nodiscard]] Status initThread(std::size_t id, StepFn step) noexcept;
void notifyThread() noexcept;
} // namespace os::uart::detail

namespace os {

// 读写分离锁：rx_mutex_ 保护接收生命周期与后台拼帧；tx_channel_ 串行化发送（可在接收回调内调用 transmit）。
template<std::size_t LogicalId>
class Uart {
    using Backend = typename bsp::UartPortTraits<LogicalId>::Backend;
    static_assert(bsp::uart::UartBlockingBackend<Backend>, "Uart requires a UART blocking backend");
    using Owner = peripheral::common::ResourceOwner<Backend::physical_resource>;
    static_assert((NOMADOS_UART_RUNTIME_MASK & ~0x1FFFu) == 0u,
                  "NOMADOS_UART_RUNTIME_MASK selects logical UART ports 0..12");
    static constexpr bool runtimeEnabled = LogicalId <= 12 &&
        ((NOMADOS_UART_RUNTIME_MASK >> LogicalId) & 1u) != 0u;

public:
    using Status = uart::Status;
    using Configuration = uart::Config;
    using TransferMode = uart::TransferMode;
    static constexpr std::size_t max_transfer_size = Backend::max_transfer_size;

    inline static Signal<std::span<const std::uint8_t>> onReceive{};
    inline static Signal<uart::Error> onError{};

    Uart() = delete;

    [[nodiscard]] static Status init() noexcept {
        static_assert(runtimeEnabled, "Uart runtime is disabled for this logical port");
        if (ready_) return Status::ok;
        if (Owner::claimed || !rx_mutex_.init() ||
            !tx_channel_.init(bsp::uart::UartInterruptBackend<Backend>)) return Status::error;
        if constexpr (bsp::uart::UartInterruptBackend<Backend>) {
            if (Backend::bindTxCompleteHandler(&onTxComplete) != Status::ok ||
                Backend::bindRxCompleteHandler(&handleReceive) != Status::ok ||
                Backend::bindRxHalfCompleteHandler(&handleReceive) != Status::ok ||
                Backend::bindRxIdleHandler(&handleReceive) != Status::ok ||
                Backend::bindErrorHandler(&onHardwareError) != Status::ok) return Status::error;
        }
        Owner::claimed = ready_ = true;
        return Status::ok;
    }

    [[nodiscard]] static Status readConfig(Configuration& config) noexcept {
        static_assert(runtimeEnabled, "Uart runtime is disabled for this logical port");
        if (!ready_) return Status::error;
        peripheral::common::TryLockGuard rx_lock{rx_mutex_};
        if (!rx_lock.ownsLock()) return Status::busy;
        return Backend::readConfig(config);
    }

    [[nodiscard]] static Status writeConfig(const Configuration& config) noexcept {
        static_assert(runtimeEnabled, "Uart runtime is disabled for this logical port");
        if (!ready_) return Status::error;
        peripheral::common::TryLockGuard rx_lock{rx_mutex_};
        if (!rx_lock.ownsLock()) return Status::busy;
        peripheral::common::TryLockGuard tx_lock{tx_channel_.mutex};
        if (!tx_lock.ownsLock()) return Status::busy;
        if (!rx_buffer_.empty() || Backend::rxBusy() || Backend::txBusy()) return Status::busy;
        return Backend::writeConfig(config);
    }

    template<TransferMode Mode = TransferMode::dma>
        requires (Mode == TransferMode::dma || Mode == TransferMode::interrupt)
    [[nodiscard]] static Status start(const uart::ReceiveConfig& config) noexcept {
        static_assert(runtimeEnabled, "Uart runtime is disabled for this logical port");
        checkAsync<Mode>();
        if (!ready_ || !uart::detail::validReceiveConfig(config)) return Status::error;
        if constexpr (Mode == TransferMode::interrupt &&
                      requires { { Backend::rx_it_single_frame_supported } -> std::convertible_to<bool>; }) {
            if (!Backend::rx_it_single_frame_supported && config.mode == uart::Mode::single_frame)
                return Status::error;
        }
        if constexpr (Mode == TransferMode::dma && requires { { Backend::rxCircular() } -> std::same_as<bool>; }) {
            if (!Backend::rxCircular()) return Status::error;
        }
        peripheral::common::LockGuard lock{rx_mutex_};
        if (Backend::rxBusy() || !rx_buffer_.empty()) return Status::busy;
        if (!rx_registered_) {
            if (uart::detail::initThread(LogicalId, &process) != Status::ok) return Status::error;
            rx_registered_ = true;
        }

        frame_processor_.reset(config);
        isr_dropped_.store(0u, std::memory_order_relaxed);
        task_dropped_.store(0u, std::memory_order_relaxed);
        {
            const rtos::CriticalSection guard;
            pending_errors_ = uart::ErrorFlags::none;
            resetSession(config.rx_buffer, Mode, config.auto_recover);
        }
        if (const auto st = startHardwareRx(); st != Status::ok) {
            stopSession();
            return st;
        }
        lock.unlock();
        uart::detail::notifyThread();
        return Status::ok;
    }

    [[nodiscard]] static Status stop() noexcept {
        if (!ready_) return Status::error;
        if (!rx_registered_) return Status::ok;
        peripheral::common::LockGuard lock{rx_mutex_};
        { const rtos::CriticalSection guard; restart_it_ = false; }
        const auto st = Backend::abortReceive();
        stopSession();
        lock.unlock();
        uart::detail::notifyThread();
        return st;
    }

    [[nodiscard]] static std::uint32_t rxDropped() noexcept {
        return isr_dropped_.load(std::memory_order_relaxed) + task_dropped_.load(std::memory_order_relaxed);
    }

    template<TransferMode Mode = TransferMode::blocking, std::integral Rep>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status transmit(std::span<const std::uint8_t> data,
                                         units::time::milliseconds<Rep> timeout) noexcept {
        static_assert(runtimeEnabled, "Uart runtime is disabled for this logical port");
        const auto n = static_cast<std::uint16_t>(data.size());
        const bool ok = ready_ && !data.empty() && data.size() <= max_transfer_size;
        if constexpr (Mode == TransferMode::blocking) {
            return tx_channel_.runBlocking(ok, timeout,
                [&](std::uint32_t ms) noexcept { return Backend::transmitBlocking(data.data(), n, ms); });
        } else {
            checkAsync<Mode>();
            return tx_channel_.runAsync(ok, timeout, &Backend::abortTransmit,
                [&]() noexcept {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::transmitIT(data.data(), n);
                    const rtos::CriticalSection guard;
                    const auto st = Backend::transmitDMA(data.data(), n);
                    if (st == Status::ok) tx_waiting_.store(true, std::memory_order_release);
                    return st;
                },
                []<class Step>(Step&& step) noexcept {
                    const auto st = step();
                    if constexpr (Mode == TransferMode::dma) tx_waiting_.store(false, std::memory_order_relaxed);
                    return st;
                });
        }
    }

    [[nodiscard]] static bool txBusy() noexcept { return Backend::txBusy(); }
    [[nodiscard]] static bool rxBusy() noexcept { return Backend::rxBusy(); }
    [[nodiscard]] static uart::ErrorFlags getError() noexcept { return tx_channel_.getError(&Backend::getError); }

private:
    struct RxSlice {
        std::uint32_t epoch{};
        std::uint32_t received_at_ms{};
        std::uint16_t offset{};
        std::uint16_t length{};
        std::uint8_t flags{};
    };

    static constexpr std::uint32_t kRxRingSlots = 8u;
    static constexpr std::uint32_t kRxRingMask = kRxRingSlots - 1u;
    static constexpr std::uint8_t kFlagIdleEnd = 0x01u;
    static constexpr std::uint8_t kFlagGapBefore = 0x02u;

    inline static std::array<RxSlice, kRxRingSlots> rx_ring_{};
    inline static std::atomic<std::uint32_t> rx_write_{0u}, rx_read_{0u}, active_epoch_{0u};
    inline static std::atomic<std::uint32_t> isr_dropped_{0u}, task_dropped_{0u};
    inline static std::atomic<bool> tx_waiting_{false};
    inline static rtos::Mutex rx_mutex_{};
    inline static peripheral::common::SyncChannel<uart::ErrorFlags> tx_channel_{};
    inline static uart::FrameProcessor frame_processor_{};
    inline static std::span<std::uint8_t> rx_buffer_{};
    inline static std::size_t consumed_{};
    inline static std::uint32_t isr_epoch_{};
    inline static uart::ErrorFlags pending_errors_{};
    inline static TransferMode rx_mode_{TransferMode::dma};
    inline static bool ready_{}, rx_registered_{}, auto_recover_{true};
    inline static bool restart_it_{}, after_complete_{}, gap_pending_{}, overflow_pending_{};

    template<TransferMode Mode>
    static consteval void checkAsync() noexcept {
        if constexpr (Mode == TransferMode::dma)
            static_assert(bsp::uart::UartDmaBackend<Backend>,
                          "UART DMA mode requires HAL DMA and USE_HAL_UART_REGISTER_CALLBACKS=1");
        else
            static_assert(bsp::uart::UartInterruptBackend<Backend>,
                          "UART interrupt mode requires USE_HAL_UART_REGISTER_CALLBACKS=1");
    }

    static void emitFrameError(uart::ErrorKind kind) {
        onError.emit({kind, kind == uart::ErrorKind::frame_timeout ? Status::timeout : Status::error,
                      uart::ErrorFlags::none});
    }

    static void resetSession(std::span<std::uint8_t> buf, TransferMode mode, bool auto_recover) noexcept {
        rx_read_.store(0u, std::memory_order_relaxed);
        rx_write_.store(0u, std::memory_order_relaxed);
        active_epoch_.store(0u, std::memory_order_relaxed);
        consumed_ = isr_epoch_ = 0u;
        after_complete_ = gap_pending_ = overflow_pending_ = false;
        rx_buffer_ = buf;
        rx_mode_ = mode;
        auto_recover_ = auto_recover;
        restart_it_ = !buf.empty() && (mode == TransferMode::interrupt);
    }

    static void stopSession() noexcept {
        {
            const rtos::CriticalSection guard;
            pending_errors_ = uart::ErrorFlags::none;
            resetSession({}, rx_mode_, false);
        }
        frame_processor_.reset();
    }

    [[nodiscard]] static bool popSlice(RxSlice& out) noexcept {
        const auto r = rx_read_.load(std::memory_order_relaxed);
        if (r == rx_write_.load(std::memory_order_acquire)) return false;
        out = rx_ring_[r & kRxRingMask];
        rx_read_.store(r + 1u, std::memory_order_release);
        return true;
    }

    static Status startReceiveIT(std::uint32_t target_epoch) noexcept {
        if constexpr (bsp::uart::UartInterruptBackend<Backend>) {
            const auto half = rx_buffer_.size() / 2u;
            auto* const ptr = rx_buffer_.data() + ((target_epoch & 1u) != 0u ? half : 0u);
            const auto len = static_cast<std::uint16_t>(half);
            return frame_processor_.mode() == uart::Mode::flow_frame
                ? Backend::receiveIT(ptr, len) : Backend::receiveToIdleIT(ptr, len);
        }
        return Status::error;
    }

    static Status startHardwareRx() noexcept {
        if (rx_mode_ != TransferMode::dma) return startReceiveIT(isr_epoch_);
        if constexpr (bsp::uart::UartDmaBackend<Backend>) {
            const auto len = static_cast<std::uint16_t>(rx_buffer_.size());
            return frame_processor_.mode() == uart::Mode::flow_frame
                ? Backend::receiveDMA(rx_buffer_.data(), len) : Backend::receiveToIdleDMA(rx_buffer_.data(), len);
        }
        return Status::error;
    }

    static void dispatchNotifications() {
        uart::ErrorFlags errors;
        bool overflow;
        {
            const rtos::CriticalSection guard;
            errors = std::exchange(pending_errors_, uart::ErrorFlags::none);
            overflow = std::exchange(overflow_pending_, false);
        }
        if (errors != uart::ErrorFlags::none) {
            frame_processor_.breakCandidate();
            if (auto_recover_ && !rx_buffer_.empty() && !Backend::rxBusy()) {
                { const rtos::CriticalSection guard; resetSession(rx_buffer_, rx_mode_, auto_recover_); }
                if (startHardwareRx() != Status::ok) {
                    const rtos::CriticalSection guard;
                    restart_it_ = auto_recover_ = false;
                    errors |= uart::ErrorFlags::other;
                }
            }
            onError.emit({uart::ErrorKind::hardware, Status::error, errors});
        }
        if (overflow) onError.emit({uart::ErrorKind::overflow, Status::error, uart::ErrorFlags::none});
    }

    [[nodiscard]] static std::uint32_t process() {
        if (!ready_) return uart::waitForever;
        peripheral::common::TryLockGuard lock{rx_mutex_};
        if (!lock.ownsLock()) return uart::waitForever;
        dispatchNotifications();

        RxSlice slice{};
        for (std::size_t i = 0; !rx_buffer_.empty() && i < kRxRingSlots && popSlice(slice); ++i) {
            if (!frame_processor_.process(
                    rx_buffer_.subspan(slice.offset, slice.length), slice.received_at_ms,
                    (slice.flags & kFlagIdleEnd) != 0u, (slice.flags & kFlagGapBefore) != 0u,
                    active_epoch_, slice.epoch, onReceive, &emitFrameError)) {
                task_dropped_.store(task_dropped_.load(std::memory_order_relaxed) + 1u, std::memory_order_relaxed);
            }
        }

        bool gap;
        std::uint32_t now{};
        {
            const rtos::CriticalSection guard;
            if (pending_errors_ != uart::ErrorFlags::none || overflow_pending_) return 0u;
            if (rx_buffer_.empty()) return uart::waitForever;
            if (rx_read_.load(std::memory_order_relaxed) != rx_write_.load(std::memory_order_relaxed)) return 0u;
            gap = std::exchange(gap_pending_, false);
            if (!gap) {
                if (!frame_processor_.hasCandidate()) return uart::waitForever;
                now = rtos::Clock::nowMs();
            }
        }
        if (gap) {
            frame_processor_.breakCandidate();
            return uart::waitForever;
        }
        frame_processor_.expire(now, onReceive, &emitFrameError);
        return frame_processor_.waitTime(rtos::Clock::nowMs());
    }

    static void pushSlice(std::uint16_t offset, std::uint16_t length, std::uint32_t epoch,
                          bool idle, std::uint32_t now) noexcept {
        const auto w = rx_write_.load(std::memory_order_relaxed);
        if (w - rx_read_.load(std::memory_order_acquire) >= kRxRingSlots) {
            isr_dropped_.store(isr_dropped_.load(std::memory_order_relaxed) + 1u, std::memory_order_relaxed);
            gap_pending_ = overflow_pending_ = true;
            return;
        }
        const auto flags = static_cast<std::uint8_t>((idle ? kFlagIdleEnd : 0u) |
                                                     (std::exchange(gap_pending_, false) ? kFlagGapBefore : 0u));
        rx_ring_[w & kRxRingMask] = RxSlice{epoch, now, offset, length, flags};
        rx_write_.store(w + 1u, std::memory_order_release);
    }

    static bool collectDmaUntil(std::size_t position, bool idle) noexcept {
        if (position <= consumed_) {
            if (!idle || frame_processor_.mode() != uart::Mode::single_frame) return false;
            after_complete_ = false;
            pushSlice(0u, 0u, active_epoch_.load(std::memory_order_relaxed), true, 0u);
            return true;
        }
        after_complete_ = false;
        const auto cap = rx_buffer_.size();
        const auto half = cap / 2u;
        active_epoch_.store(isr_epoch_ + static_cast<std::uint32_t>(position / half), std::memory_order_release);
        const auto now = frame_processor_.mode() == uart::Mode::typed_frame ? rtos::Clock::nowMs() : 0u;
        for (auto begin = std::exchange(consumed_, position); begin < position;) {
            const auto half_idx = begin / half;
            const auto step_end = std::min(position, (half_idx + 1u) * half);
            pushSlice(static_cast<std::uint16_t>(begin % cap), static_cast<std::uint16_t>(step_end - begin),
                      isr_epoch_ + static_cast<std::uint32_t>(half_idx), idle && (step_end == position), now);
            begin = step_end;
        }
        return true;
    }

    static void handleReceive(uart::RxEvent event) noexcept {
        if (rx_buffer_.empty() || event.position > rx_buffer_.size()) return;
        if (rx_mode_ == TransferMode::interrupt) {
            const auto half = rx_buffer_.size() / 2u;
            if (event.type == uart::RxEventType::half || event.position > half) return;
            const auto done_epoch = isr_epoch_;
            bool work = false;
            if (restart_it_) {
                if (const auto next = done_epoch + 1u; startReceiveIT(next) == Status::ok) {
                    isr_epoch_ = next;
                    active_epoch_.store(next, std::memory_order_release);
                } else {
                    restart_it_ = false;
                    pending_errors_ |= uart::ErrorFlags::other;
                    gap_pending_ = work = true;
                }
            }
            if (event.position > 0u) {
                const auto offset = static_cast<std::uint16_t>((done_epoch & 1u) != 0u ? half : 0u);
                const auto now = frame_processor_.mode() == uart::Mode::typed_frame ? rtos::Clock::nowMs() : 0u;
                pushSlice(offset, event.position, done_epoch, event.type == uart::RxEventType::idle, now);
                work = true;
            }
            if (work) uart::detail::notifyThread();
            return;
        }

        const auto cap = rx_buffer_.size();
        bool work = false;
        if (event.type == uart::RxEventType::half) {
            after_complete_ = false;
            work = collectDmaUntil(event.position, false);
        } else if (event.type == uart::RxEventType::complete) {
            work = collectDmaUntil(cap, false);
            consumed_ -= cap;
            isr_epoch_ += 2u;
            after_complete_ = (consumed_ == 0u);
        } else if (frame_processor_.mode() != uart::Mode::flow_frame) {
            auto pos = consumed_;
            if (!(after_complete_ && consumed_ == 0u && event.position == cap))
                pos = event.position < consumed_ ? event.position + cap : event.position;
            work = collectDmaUntil(pos, true);
        }
        if (work) uart::detail::notifyThread();
    }

    static void onTxComplete() noexcept {
        tx_waiting_.store(false, std::memory_order_relaxed);
        tx_channel_.onComplete();
    }

    static void onHardwareError(uart::ErrorFlags errors) noexcept {
        if (tx_waiting_.load(std::memory_order_acquire) &&
            (errors & uart::ErrorFlags::dma) != uart::ErrorFlags::none && !Backend::txBusy()) {
            tx_waiting_.store(false, std::memory_order_relaxed);
            tx_channel_.onHardwareError(errors);
            if (Backend::rxBusy() || rx_buffer_.empty()) return;
        }
        if (rx_registered_ && !rx_buffer_.empty()) {
            pending_errors_ |= errors;
            gap_pending_ = true;
            uart::detail::notifyThread();
        }
    }
};

} // namespace os
