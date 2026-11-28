#pragma once

#include <algorithm>
#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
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
#include "NomadOS/rtos/objects/message_queue/message_queue.hpp"
#include "NomadOS/rtos/objects/mutex/mutex.hpp"
#include "NomadOS/rtos/services/clock.hpp"

namespace os::uart::detail {
struct Worker;
using StepFn = std::uint32_t (*)();
[[nodiscard]] Status initThread(std::size_t id, StepFn step) noexcept;
void notifyThread() noexcept;
} // namespace os::uart::detail

namespace os {

// 读写分离锁：rx_mutex_ 保护接收生命周期与后台拼帧；
// tx_channel_ 串行化阻塞/IT/DMA 发送，保证获锁即空闲可发。
// 无需帧服务的裸手动收发直接使用 bsp::UartPortTraits<Id>::Backend，不在本层重复包装。
template<std::size_t LogicalId>
class Uart {
    friend struct uart::detail::Worker;

    using Backend = typename bsp::UartPortTraits<LogicalId>::Backend;
    static_assert(bsp::uart::UartConfigurationBackend<Backend>, "Uart requires a UART backend");
    using Owner = peripheral::common::ResourceOwner<Backend::physical_resource>;
    static_assert((NOMADOS_UART_RUNTIME_MASK & ~0x1FFEu) == 0u,
                  "NOMADOS_UART_RUNTIME_MASK selects logical UART ports 1..12");
    static constexpr bool runtimeEnabled = LogicalId >= 1 && LogicalId <= 12 &&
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
        static_assert(bsp::uart::UartInterruptBackend<Backend>,
                      "Managed Uart requires USE_HAL_UART_REGISTER_CALLBACKS=1");
        if (!Owner::canClaim(bsp::Peripheral::Uart, LogicalId)) return Status::error;
        if (Owner::owns(bsp::Peripheral::Uart, LogicalId)) return Status::ok;
        if (!rx_mutex_.init() || !tx_channel_.init(true) || !rx_queue_.init()) return Status::error;
        auto status = uart::detail::initThread(LogicalId, &process);
        if (status != Status::ok) return status;
        status = Backend::bindRxCompleteHandler(&handleReceive);
        if (status != Status::ok) return status;
        status = Backend::bindRxHalfCompleteHandler(&handleReceive);
        if (status != Status::ok) return status;
        status = Backend::bindRxIdleHandler(&handleReceive);
        if (status != Status::ok) return status;
        status = Backend::bindTxCompleteHandler(&onTxComplete);
        if (status != Status::ok) return status;
        status = Backend::bindErrorHandler(&onHardwareError);
        if (status == Status::ok) Owner::claim(bsp::Peripheral::Uart, LogicalId);
        return status;
    }

    [[nodiscard]] static Status readConfig(Configuration& config) noexcept {
        return Backend::readConfig(config);
    }

    template<TransferMode Mode = TransferMode::dma>
        requires (Mode == TransferMode::dma || Mode == TransferMode::interrupt)
    [[nodiscard]] static Status start(const uart::ReceiveConfig& config) noexcept {
        static_assert(runtimeEnabled, "Uart runtime is disabled for this logical port");
        checkAsync<Mode>();
        if (!Owner::owns(bsp::Peripheral::Uart, LogicalId)) return Status::error;
        if (!uart::detail::validReceiveConfig(Mode, config)) return Status::error;
        peripheral::common::LockGuard lock{rx_mutex_};
        if (Backend::rxBusy() || !rx_buffer_.empty()) return Status::busy;

        ++rx_epoch_;
        frame_processor_.reset(config);
        (void)rx_queue_.reset();
        clearReceiveProgress();
        rx_dropped_.store(0u, std::memory_order_relaxed);
        rx_buffer_ = config.rx_buffer;
        rx_mode_ = Mode;
        restart_it_ = (Mode == TransferMode::interrupt);

        const auto size = static_cast<std::uint16_t>(rx_buffer_.size());
        Status status = Status::error;
        if constexpr (Mode == TransferMode::dma) {
            status = frame_processor_.mode() == uart::Mode::flow_frame
                ? Backend::receiveDMA(rx_buffer_.data(), size)
                : Backend::receiveToIdleDMA(rx_buffer_.data(), size);
        } else {
            status = startReceiveIT();
        }
        if (status != Status::ok) {
            rx_buffer_ = {};
            (void)rx_queue_.reset();
            clearReceiveProgress();
            restart_it_ = false;
            frame_processor_.reset();
            return status;
        }
        lock.unlock();
        uart::detail::notifyThread();
        return Status::ok;
    }

    [[nodiscard]] static Status stop() noexcept {
        if (!Owner::owns(bsp::Peripheral::Uart, LogicalId)) return Status::error;
        peripheral::common::LockGuard lock{rx_mutex_};
        {
            const rtos::CriticalSection guard;
            restart_it_ = false;
        }
        const auto status = Backend::abortReceive();
        if (status == Status::ok) {
            ++rx_epoch_;
            rx_buffer_ = {};
            (void)rx_queue_.reset();
            clearReceiveProgress();
            frame_processor_.reset();
        } else {
            const rtos::CriticalSection guard;
            restart_it_ = !rx_buffer_.empty() && (rx_mode_ == TransferMode::interrupt);
        }
        lock.unlock();
        uart::detail::notifyThread();
        return status;
    }

    [[nodiscard]] static std::uint32_t rxDropped() noexcept {
        return rx_dropped_.load(std::memory_order_relaxed);
    }

    template<TransferMode Mode = TransferMode::blocking, std::integral Rep>
        requires (Mode == TransferMode::blocking || Mode == TransferMode::interrupt || Mode == TransferMode::dma)
    [[nodiscard]] static Status transmit(std::span<const std::uint8_t> data,
                                         units::time::milliseconds<Rep> timeout) noexcept {
        static_assert(runtimeEnabled, "Uart runtime is disabled for this logical port");
        const auto n = static_cast<std::uint16_t>(data.size());
        const bool ok = Owner::owns(bsp::Peripheral::Uart, LogicalId) && validBuffer(data);
        if constexpr (Mode == TransferMode::blocking) {
            return tx_channel_.runBlocking(
                ok, timeout, &Backend::txBusy,
                [&](std::uint32_t ms) noexcept { return Backend::transmitBlocking(data.data(), n, ms); });
        } else {
            checkAsync<Mode>();
            return tx_channel_.runAsync(
                ok, timeout, &Backend::txBusy, &Backend::abortTransmit,
                [&]() noexcept {
                    if constexpr (Mode == TransferMode::interrupt) return Backend::transmitIT(data.data(), n);
                    else return Backend::transmitDMA(data.data(), n);
                }, txAsyncScope());
        }
    }

    [[nodiscard]] static bool txBusy() noexcept { return Backend::txBusy(); }
    [[nodiscard]] static bool rxBusy() noexcept { return Backend::rxBusy(); }
    [[nodiscard]] static uart::ErrorFlags getError() noexcept { return tx_channel_.getError(&Backend::getError); }

private:
    inline static rtos::MessageQueue<uart::detail::RxBlock, 4> rx_queue_{};
    inline static rtos::Mutex rx_mutex_{};
    inline static std::uint32_t rx_epoch_{};
    inline static peripheral::common::SyncChannel<uart::ErrorFlags> tx_channel_{};
    inline static std::atomic<bool> tx_async_{false};
    inline static uart::FrameProcessor frame_processor_{};
    inline static std::span<std::uint8_t> rx_buffer_{};
    inline static TransferMode rx_mode_{TransferMode::dma};
    inline static bool restart_it_{};
    inline static std::size_t consumed_{};
    inline static bool after_complete_{};
    inline static bool gap_pending_{};
    inline static bool overflow_pending_{};
    inline static std::atomic<std::uint32_t> rx_dropped_{0u};
    inline static uart::ErrorFlags pending_errors_{};

    [[nodiscard]] static bool emitError(peripheral::common::TryLockGuard& lock, uart::Error err) {
        const auto epoch = rx_epoch_;
        lock.unlock();
        onError.emit(err);
        return lock.tryLock() && rx_epoch_ == epoch;
    }

    [[nodiscard]] static std::uint32_t process() {
        if (!Owner::owns(bsp::Peripheral::Uart, LogicalId)) return uart::waitForever;
        peripheral::common::TryLockGuard lock{rx_mutex_};
        if (!lock.ownsLock()) return uart::waitForever;
        const auto exitPass = [&]() noexcept { return lock.ownsLock() ? 0u : uart::waitForever; };
        if (!dispatchNotifications(lock)) return exitPass();

        auto onFrameError = [&](uart::ErrorKind kind) {
            const auto status = kind == uart::ErrorKind::frame_timeout ? Status::timeout : Status::error;
            return emitError(lock, {kind, status, uart::ErrorFlags::none});
        };
        if (!rx_buffer_.empty()) {
            uart::detail::RxBlock block;
            for (std::size_t i = 0; i < 4 && rx_queue_.receive(block, 0U); ++i)
                if (!frame_processor_.process(block, onReceive, onFrameError)) return exitPass();
        }

        bool gap;
        std::uint32_t now{};
        {
            const rtos::CriticalSection guard;
            if (pending_errors_ != uart::ErrorFlags::none || overflow_pending_) return 0;
            if (rx_buffer_.empty()) return uart::waitForever;
            if (!rx_queue_.empty()) return 0;

            gap = gap_pending_;
            gap_pending_ = false;
            if (!gap) {
                if (!frame_processor_.hasCandidate()) return uart::waitForever;
                now = rtos::Clock::nowMs();
            }
        }
        if (gap) {
            frame_processor_.breakCandidate();
            return uart::waitForever;
        }
        if (!frame_processor_.expire(now, onReceive, onFrameError)) return exitPass();
        return frame_processor_.waitTime(rtos::Clock::nowMs());
    }

    template<TransferMode Mode>
    static consteval void checkAsync() noexcept {
        if constexpr (Mode == TransferMode::dma) {
            static_assert(bsp::uart::UartDmaBackend<Backend>,
                          "UART DMA mode requires HAL DMA and USE_HAL_UART_REGISTER_CALLBACKS=1");
        } else {
            static_assert(bsp::uart::UartInterruptBackend<Backend>,
                          "UART interrupt mode requires USE_HAL_UART_REGISTER_CALLBACKS=1");
        }
    }

    static bool validBuffer(std::span<const std::uint8_t> b) noexcept {
        return b.data() != nullptr && !b.empty() && b.size() <= max_transfer_size;
    }

    static auto txAsyncScope() noexcept {
        return []<class Step>(Step&& step) noexcept -> Status {
            struct Guard {
                Guard() noexcept { tx_async_.store(true, std::memory_order_relaxed); }
                ~Guard() noexcept { tx_async_.store(false, std::memory_order_relaxed); }
            } guard{};
            return step();
        };
    }

    static Status startReceiveIT() noexcept {
        if constexpr (bsp::uart::UartInterruptBackend<Backend>) {
            const auto size = static_cast<std::uint16_t>(rx_buffer_.size());
            return frame_processor_.mode() == uart::Mode::flow_frame
                ? Backend::receiveIT(rx_buffer_.data(), static_cast<std::uint16_t>(size / 2u))
                : Backend::receiveToIdleIT(rx_buffer_.data(), size);
        } else {
            return Status::error;
        }
    }

    static void clearReceiveProgress() noexcept {
        consumed_ = 0;
        after_complete_ = false;
        gap_pending_ = false;
        overflow_pending_ = false;
    }

    [[nodiscard]] static bool dispatchNotifications(peripheral::common::TryLockGuard& lock) {
        uart::ErrorFlags errors;
        bool overflow;
        {
            const rtos::CriticalSection guard;
            errors = std::exchange(pending_errors_, uart::ErrorFlags::none);
            overflow = std::exchange(overflow_pending_, false);
        }
        if (errors != uart::ErrorFlags::none &&
            !emitError(lock, {uart::ErrorKind::hardware, Status::error, errors})) return false;
        return !overflow || emitError(lock, {uart::ErrorKind::overflow, Status::error, uart::ErrorFlags::none});
    }

    static void enqueue(std::span<const std::uint8_t> bytes, bool idle, std::uint32_t now) {
        uart::detail::RxBlock block;
        block.received_at_ms = now;
        block.size = static_cast<std::uint16_t>(bytes.size());
        block.idle_end = idle;
        block.gap_before = gap_pending_;
        if (!bytes.empty()) std::memcpy(block.data.data(), bytes.data(), bytes.size());
        if (rx_queue_.sendFromISR(block)) gap_pending_ = false;
        else {
            rx_dropped_.fetch_add(1u, std::memory_order_relaxed);
            gap_pending_ = true;
            overflow_pending_ = true;
        }
    }

    static void enqueueChunks(std::size_t begin, std::size_t end, bool wrap, bool idle, std::uint32_t now) {
        const auto cap = rx_buffer_.size();
        while (begin < end) {
            const auto offset = wrap ? (begin & (cap - 1u)) : begin;
            const auto limit = wrap ? (cap - offset) : (end - begin);
            const auto count = std::min(std::min(end - begin, limit), uart::max_rx_buffer_size / 2u);
            enqueue(rx_buffer_.subspan(offset, count), idle && (begin + count == end), now);
            begin += count;
        }
    }

    static bool collectDmaUntil(std::size_t position, bool idle) {
        if (position <= consumed_) {
            if (!idle || frame_processor_.mode() != uart::Mode::single_frame) return false;
            enqueue({}, true, 0);
            return true;
        }
        const auto now = frame_processor_.mode() == uart::Mode::typed_frame ? rtos::Clock::nowMs() : 0u;
        const auto begin = std::exchange(consumed_, position);
        enqueueChunks(begin, position, true, idle, now);
        return true;
    }

    static void handleReceive(uart::RxEvent event) {
        if (rx_buffer_.empty() || event.position > rx_buffer_.size()) return;
        if (rx_mode_ == TransferMode::interrupt) {
            if (event.type == uart::RxEventType::half) return;
            bool work = false;
            if (event.position > 0) {
                const auto now = frame_processor_.mode() == uart::Mode::typed_frame ? rtos::Clock::nowMs() : 0u;
                enqueueChunks(0, event.position, false, event.type == uart::RxEventType::idle, now);
                work = true;
            }
            if (restart_it_) {
                if (startReceiveIT() != Status::ok) {
                    restart_it_ = false;
                    pending_errors_ |= uart::ErrorFlags::other;
                    gap_pending_ = true;
                    work = true;
                }
            }
            if (work) uart::detail::notifyThread();
            return;
        }

        const auto capacity = rx_buffer_.size();
        bool work = false;
        if (frame_processor_.mode() == uart::Mode::flow_frame) {
            const auto half = capacity / 2u;
            if (event.type == uart::RxEventType::half) { enqueue(rx_buffer_.first(half), false, 0); work = true; }
            else if (event.type == uart::RxEventType::complete) { enqueue(rx_buffer_.subspan(half), false, 0); work = true; }
        } else {
            switch (event.type) {
            case uart::RxEventType::half:
                after_complete_ = false;
                work = collectDmaUntil(event.position, false);
                break;
            case uart::RxEventType::complete:
                work = collectDmaUntil(capacity, false);
                consumed_ -= capacity;
                after_complete_ = true;
                break;
            case uart::RxEventType::idle: {
                auto pos = consumed_;
                if (!(after_complete_ && consumed_ == 0 && event.position == capacity)) {
                    pos = event.position;
                    if (pos < consumed_) pos += capacity;
                }
                work = collectDmaUntil(pos, true);
                break;
            }
            }
        }
        if (work) uart::detail::notifyThread();
    }

    static void onTxComplete() noexcept { tx_channel_.onComplete(); }
    static void onHardwareError(uart::ErrorFlags errors) noexcept {
        if (tx_async_.load(std::memory_order_relaxed) && !Backend::txBusy()) {
            tx_channel_.onHardwareError(errors);
        }
        pending_errors_ |= errors;
        if (!rx_buffer_.empty()) gap_pending_ = true;
        uart::detail::notifyThread();
    }
};

namespace uart::detail {
struct Worker {
    template<std::size_t Id>
    [[nodiscard]] static std::uint32_t step() { return Uart<Id>::process(); }
};
} // namespace uart::detail

} // namespace os
