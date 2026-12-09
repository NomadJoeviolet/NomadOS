#pragma once

#include "NomadOS/config.hpp"

#if NOMADOS_FDCAN_QUEUE_VERSION

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include "BSP/interface/peripheral/fdcan/backend_concept.hpp"
#include "BSP/interface/peripheral/fdcan/fdcan_traits.hpp"
#include "NomadOS/core/signal/signal.hpp"
#include "NomadOS/peripheral/common/resource_owner.hpp"
#include "NomadOS/peripheral/connectivity/fdcan/types.hpp"
#include "NomadOS/rtos/objects/critical_section/critical_section.hpp"
#include "NomadOS/rtos/objects/message_queue/message_queue.hpp"
#include "NomadOS/rtos/services/clock.hpp"

namespace os::fdcan::detail {
using StepFn = bool (*)();
[[nodiscard]] Status initThread(std::size_t id, StepFn step) noexcept;
void notifyThread() noexcept;
} // namespace os::fdcan::detail

namespace os {

// 队列线程版：每端口独立静态 RX 队列与 TX 环形缓冲，由共享通信任务分发 onReceive 与补投 TX；onError 在 ISR 同步执行。
template <std::size_t LogicalId>
class Fdcan {
    using Backend = typename bsp::FdcanPortTraits<LogicalId>::Backend;
    static_assert(bsp::fdcan::FdcanConfigurationBackend<Backend>, "Fdcan requires an FDCAN backend");
    using Owner = peripheral::common::ResourceOwner<Backend::physical_resource>;
    static_assert((NOMADOS_FDCAN_RUNTIME_MASK & ~0xFu) == 0u,
                  "NOMADOS_FDCAN_RUNTIME_MASK selects logical FDCAN ports 0..3");
    static constexpr bool runtimeEnabled = LogicalId <= 3 &&
        ((NOMADOS_FDCAN_RUNTIME_MASK >> LogicalId) & 1u) != 0u;

public:
    using Status = fdcan::Status;
    using Configuration = typename Backend::Configuration;
    using Filter = typename Backend::Filter;
    using TxHeader = typename Backend::TxHeader;
    using RxHeader = typename Backend::RxHeader;
    using RxFrame = fdcan::RxFrame;
    static constexpr std::size_t max_payload_size = Backend::max_payload_size;

    inline static Signal<const RxFrame&> onReceive{};
    inline static Signal<fdcan::Error> onError{};

    Fdcan() = delete;

    [[nodiscard]] static Status init() noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        if (ready_) return Status::ok;
        if (Owner::claimed) return Status::error;
        if (const auto st = fdcan::detail::initThread(LogicalId, &process); st != Status::ok) return st;
        if (const auto st = Backend::bindRxFifo0Handler(&onRxFifo0); st != Status::ok) return st;
        if (const auto st = Backend::bindRxFifo1Handler(&onRxFifo1); st != Status::ok) return st;
        if (const auto st = Backend::bindTxCompleteHandler(&onTxComplete); st != Status::ok) return st;
        if (const auto st = Backend::bindErrorHandler(&onHardwareError); st != Status::ok) return st;
        Owner::claimed = ready_ = true;
        return Status::ok;
    }

    [[nodiscard]] static Status readConfig(Configuration& config) noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        return ready_ ? Backend::readConfig(config) : Status::error;
    }

    [[nodiscard]] static Status writeConfig(const Configuration& config) noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        if (!ready_) return Status::error;
        if (active_.load(std::memory_order_acquire)) return Status::busy;
        return Backend::writeConfig(config);
    }

    [[nodiscard]] static Status setFilter(const Filter& filter) noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        if (!ready_) return Status::error;
        if (active_.load(std::memory_order_acquire)) return Status::busy;
        return Backend::setFilter(filter);
    }

    [[nodiscard]] static Status start() noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        if (!ready_) return Status::error;
        active_.store(false, std::memory_order_release);
        rx_dropped_.store(0u, std::memory_order_relaxed);
        if (!rx_queue_.init() || !rx_queue_.reset()) return Status::error;
        {
            const rtos::CriticalSection guard;
            tx_head_ = 0u;
            tx_count_ = 0u;
        }
        if (const auto st = Backend::start(); st != Status::ok) return st;
        active_.store(true, std::memory_order_release);
        fdcan::detail::notifyThread();
        return Status::ok;
    }

    [[nodiscard]] static Status stop() noexcept {
        if (!ready_) return Status::error;
        active_.store(false, std::memory_order_release);
        const auto st = Backend::stop();
        {
            const rtos::CriticalSection guard;
            tx_head_ = 0u;
            tx_count_ = 0u;
        }
        (void)rx_queue_.reset();
        return st;
    }

    [[nodiscard]] static std::uint32_t rxDropped() noexcept { return rx_dropped_.load(std::memory_order_relaxed); }

    // 优先补投旧帧，空缓冲且硬件有空位时零拷贝直发；否则入环形缓冲，满时覆盖最旧帧并保留最新帧。
    [[nodiscard]] static Status transmit(const TxHeader& header, const std::uint8_t* data) noexcept {
        const bool has_data = (header.frame_type == fdcan::FrameType::data && header.length > 0U);
        if (!fdcan::isValidFdcanFrame(header) || (has_data && data == nullptr)) return Status::error;

        bool notify = false;
        {
            const rtos::CriticalSection guard;
            if (!active_.load(std::memory_order_relaxed)) return Status::error;
            drainTx();
            const bool was_empty = (tx_count_ == 0u);
            if (was_empty && txFree() > 0U &&
                Backend::transmit(header, data) == Status::ok) {
                return Status::ok;
            }
            pushTx(header, data, has_data);
            notify = was_empty;
        }
        if (notify) fdcan::detail::notifyThread();
        return Status::ok;
    }

    [[nodiscard]] static Status receive(fdcan::RxLocation location, RxHeader& header, std::uint8_t* data) noexcept {
        return Backend::receive(location, header, data);
    }

    [[nodiscard]] static std::uint32_t txFree() noexcept { return Backend::txFree(); }
    [[nodiscard]] static std::uint32_t rxPending(fdcan::RxLocation loc) noexcept { return Backend::rxPending(loc); }
    [[nodiscard]] static std::uint32_t rxFree(fdcan::RxLocation loc) noexcept { return Backend::rxFree(loc); }
    [[nodiscard]] static fdcan::ErrorFlags getError() noexcept { return Backend::getError(); }

private:
    struct TxFrame {
        TxHeader header{};
        std::array<std::uint8_t, max_payload_size> data{};
    };

    static constexpr std::uint8_t kTxCapacity = 12u;
    inline static rtos::MessageQueue<RxFrame, 12> rx_queue_{};
    inline static std::array<TxFrame, kTxCapacity> tx_ring_{};
    inline static std::uint8_t tx_head_{0u};
    inline static std::uint8_t tx_count_{0u};
    inline static bool ready_{false};
    inline static std::atomic<bool> active_{false};
    inline static std::atomic<std::uint32_t> rx_dropped_{0u};

    static void pushTx(const TxHeader& header, const std::uint8_t* data, bool has_data) noexcept {
        std::uint8_t slot;
        if (tx_count_ == kTxCapacity) {
            slot = tx_head_;
            tx_head_ = static_cast<std::uint8_t>((tx_head_ + 1u) % kTxCapacity);
        } else {
            slot = static_cast<std::uint8_t>((tx_head_ + tx_count_) % kTxCapacity);
            ++tx_count_;
        }
        auto& dst = tx_ring_[slot];
        dst.header = header;
        if (has_data) std::copy_n(data, header.length, dst.data.begin());
    }

    [[nodiscard]] static bool process() {
        if (!active_.load(std::memory_order_acquire)) return false;
        for (std::size_t i = 0; i < 8u; ++i) {
            if (!active_.load(std::memory_order_acquire)) return false;
            RxFrame frame{};
            if (!rx_queue_.receiveFromThread(frame, 0U)) break;
            onReceive.emit(frame);
        }
        {
            const rtos::CriticalSection guard;
            if (!active_.load(std::memory_order_relaxed)) return false;
            drainTx();
        }
        return active_.load(std::memory_order_acquire) && !rx_queue_.empty();
    }

    static void drainTx() noexcept {
        while (tx_count_ != 0u && txFree() > 0U) {
            const auto& front = tx_ring_[tx_head_];
            if (Backend::transmit(front.header, front.data.data()) != Status::ok) return;
            tx_head_ = static_cast<std::uint8_t>((tx_head_ + 1u) % kTxCapacity);
            --tx_count_;
        }
    }

    static void drainRx(fdcan::RxLocation location) {
        const auto pending = rxPending(location);
        bool queued = false;
        for (std::uint32_t i = 0; i < pending; ++i) {
            RxFrame frame{};
            if (receive(location, frame.header, frame.data.data()) != Status::ok) break;
            frame.received_at_ms = rtos::Clock::nowMs();
            if (rx_queue_.sendFromISR(frame)) {
                queued = true;
            } else {
                rx_dropped_.fetch_add(1u, std::memory_order_relaxed);
            }
        }
        if (queued) fdcan::detail::notifyThread();
    }

    static void onHardwareError(fdcan::ErrorFlags flags) {
        if (flags != fdcan::ErrorFlags::none) onError.emit({Status::error, flags});
    }

    static void onRxFifo0() { drainRx(fdcan::RxLocation::FIFO0); }
    static void onRxFifo1() { drainRx(fdcan::RxLocation::FIFO1); }

    static void onTxComplete() noexcept {
        bool has_pending = false;
        {
            const rtos::CriticalSection guard;
            has_pending = active_.load(std::memory_order_relaxed) && (tx_count_ != 0u);
        }
        if (has_pending) fdcan::detail::notifyThread();
    }
};

} // namespace os

#endif // NOMADOS_FDCAN_QUEUE_VERSION
