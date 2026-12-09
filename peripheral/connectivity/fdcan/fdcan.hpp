#pragma once

#include "NomadOS/config.hpp"

#if NOMADOS_FDCAN_QUEUE_VERSION
#include "NomadOS/peripheral/connectivity/fdcan/queue_version/fdcan.hpp"
#else

#include <algorithm>
#include <array>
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

namespace os {

// 中断直驱版：只保留 TX 软件队列，不创建通信线程；RX 与错误 Signal 在 ISR 中同步分发。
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
        if (!ready_ || !tx_queue_.init() || !tx_queue_.reset()) return Status::error;
        return Backend::start();
    }

    [[nodiscard]] static Status stop() noexcept { return ready_ ? Backend::stop() : Status::error; }

    // 优先补投旧帧，不能直发时入队；满时淘汰最旧的软件待发帧。
    [[nodiscard]] static Status transmit(const TxHeader& header, const std::uint8_t* data) noexcept {
        const bool has_data = (header.frame_type == fdcan::FrameType::data && header.length > 0U);
        if (!fdcan::isValidFdcanFrame(header) || (has_data && data == nullptr)) return Status::error;
        TxFrame frame{header, {}};
        if (has_data) std::copy_n(data, header.length, frame.data.begin());

        const rtos::CriticalSection guard;
        drainTx();
        if (tx_queue_.empty() && txFree() > 0U &&
            Backend::transmit(frame.header, frame.data.data()) == Status::ok) return Status::ok;
        if (tx_queue_.full()) {
            TxFrame discarded{};
            if (!tx_queue_.receive(discarded, 0U)) return Status::error;
        }
        return tx_queue_.send(frame, 0U) ? Status::ok : Status::error;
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

    inline static rtos::MessageQueue<TxFrame, 12> tx_queue_{};
    inline static bool ready_{false};

    static void drainTx() noexcept {
        TxFrame frame{};
        while (txFree() > 0U && tx_queue_.receive(frame, 0U)) {
            if (Backend::transmit(frame.header, frame.data.data()) != Status::ok) return;
        }
    }

    static void drainRx(fdcan::RxLocation location) {
        while (rxPending(location) > 0U) {
            RxFrame frame{};
            if (receive(location, frame.header, frame.data.data()) != Status::ok) break;
            frame.received_at_ms = rtos::Clock::nowMs();
            onReceive.emit(frame);
        }
    }

    static void onHardwareError(fdcan::ErrorFlags flags) {
        if (flags != fdcan::ErrorFlags::none) onError.emit({Status::error, flags});
    }

    static void onRxFifo0() { drainRx(fdcan::RxLocation::FIFO0); }
    static void onRxFifo1() { drainRx(fdcan::RxLocation::FIFO1); }

    static void onTxComplete() noexcept {
        if (releaseTxEvents() == Status::ok) drainTx();
    }
};

} // namespace os

#endif // NOMADOS_FDCAN_QUEUE_VERSION
