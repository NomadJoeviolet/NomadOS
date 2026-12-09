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

// 队列线程版：每端口独立静态 RX/TX 队列，由共享通信任务分发 onReceive 与补投 TX；onError 在 ISR 同步执行。
template<std::size_t LogicalId>
class Fdcan {
    using Backend = typename bsp::FdcanPortTraits<LogicalId>::Backend;
    static_assert(bsp::fdcan::FdcanConfigurationBackend<Backend>, "Fdcan requires an FDCAN backend");
    using Owner = peripheral::common::ResourceOwner<Backend::physical_resource>;
    static_assert((NOMADOS_FDCAN_RUNTIME_MASK & ~0xEu) == 0u,
                  "NOMADOS_FDCAN_RUNTIME_MASK selects logical FDCAN ports 1..3");
    static constexpr bool runtimeEnabled = LogicalId >= 1 && LogicalId <= 3 &&
        ((NOMADOS_FDCAN_RUNTIME_MASK >> LogicalId) & 1u) != 0u;

public:
    using Status = fdcan::Status;
    using Configuration = fdcan::Config;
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
        if (const auto st = Backend::bindTxEventHandler(&onTxComplete); st != Status::ok) return st;
        if (const auto st = Backend::bindErrorHandler(&onHardwareError); st != Status::ok) return st;
        Owner::claimed = ready_ = true;
        return Status::ok;
    }

    [[nodiscard]] static Status readConfig(Configuration& config) noexcept { return Backend::readConfig(config); }
    [[nodiscard]] static Status writeConfig(const Configuration& config) noexcept { return Backend::writeConfig(config); }

    [[nodiscard]] static Status start() noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        if (!ready_) return Status::error;
        active_.store(false, std::memory_order_release);
        rx_dropped_.store(0u, std::memory_order_relaxed);
        if (!rx_queue_.init() || !tx_queue_.init() || !rx_queue_.reset() || !tx_queue_.reset()) return Status::error;
        if (const auto st = Backend::start(); st != Status::ok) return st;
        active_.store(true, std::memory_order_release);
        fdcan::detail::notifyThread();
        return Status::ok;
    }

    [[nodiscard]] static Status stop() noexcept {
        if (!ready_) return Status::error;
        const bool was_active = active_.load(std::memory_order_acquire);
        active_.store(false, std::memory_order_release);
        const auto st = Backend::stop();
        if (st == Status::ok) {
            (void)rx_queue_.reset();
        } else {
            active_.store(was_active, std::memory_order_release);
            fdcan::detail::notifyThread();
        }
        return st;
    }

    [[nodiscard]] static std::uint32_t rxDropped() noexcept { return rx_dropped_.load(std::memory_order_relaxed); }

    // 优先补投旧帧，不能直发时入队；队列满时淘汰最旧帧并保留最新帧。
    [[nodiscard]] static Status transmit(const TxHeader& header, const std::uint8_t* data) noexcept {
        const bool has_data = (header.frame_type == fdcan::FrameType::data && header.length > 0U);
        if (!fdcan::isValidFdcanFrame(header) || (has_data && data == nullptr)) return Status::error;
        TxFrame frame{header, {}};
        if (has_data) std::copy_n(data, header.length, frame.data.begin());

        const rtos::CriticalSection guard;
        drainTx();
        const bool was_empty = tx_queue_.empty();
        if (was_empty && txFree() > 0U &&
            Backend::transmit(frame.header, frame.data.data()) == Status::ok) return Status::ok;
        if (tx_queue_.full()) {
            TxFrame discarded{};
            if (!tx_queue_.receive(discarded, 0U)) return Status::error;
        }
        const bool queued = tx_queue_.send(frame, 0U);
        if (queued && was_empty && active_.load(std::memory_order_relaxed)) fdcan::detail::notifyThread();
        return queued ? Status::ok : Status::error;
    }

    [[nodiscard]] static Status receive(fdcan::RxLocation location, RxHeader& header, std::uint8_t* data) noexcept {
        return Backend::receive(location, header, data);
    }

    [[nodiscard]] static Status releaseTxEvents() noexcept { return Backend::releaseTxEvents(); }
    [[nodiscard]] static std::uint32_t txFree() noexcept { return Backend::txFree(); }
    [[nodiscard]] static std::uint32_t rxPending(fdcan::RxLocation loc) noexcept { return Backend::rxPending(loc); }
    [[nodiscard]] static std::uint32_t rxFree(fdcan::RxLocation loc) noexcept { return Backend::rxFree(loc); }
    [[nodiscard]] static fdcan::ErrorFlags getError() noexcept { return Backend::getError(); }

private:
    struct TxFrame {
        TxHeader header{};
        std::array<std::uint8_t, max_payload_size> data{};
    };

    inline static rtos::MessageQueue<RxFrame, 12> rx_queue_{};
    inline static rtos::MessageQueue<TxFrame, 12> tx_queue_{};
    inline static bool ready_{false};
    inline static std::atomic<bool> active_{false};
    inline static std::atomic<std::uint32_t> rx_dropped_{0u};

    [[nodiscard]] static bool process() {
        if (!active_.load(std::memory_order_acquire)) return false;
        const auto pending = std::min(rx_queue_.size(), std::size_t{8});
        for (std::size_t i = 0; i < pending; ++i) {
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
        TxFrame frame{};
        while (txFree() > 0U && tx_queue_.receive(frame, 0U)) {
            if (Backend::transmit(frame.header, frame.data.data()) != Status::ok) return;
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
                rx_dropped_.store(rx_dropped_.load(std::memory_order_relaxed) + 1u, std::memory_order_relaxed);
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
        if (releaseTxEvents() == Status::ok && active_.load(std::memory_order_acquire) && !tx_queue_.empty()) {
            fdcan::detail::notifyThread();
        }
    }
};

} // namespace os

#endif // NOMADOS_FDCAN_QUEUE_VERSION
