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

// 中断版沿用加入线程前的收发流程：只保留 TX 软件队列，不创建通信线程。
// HAL/RTOS 初始化后，在任务中串行调用 init/start/stop；订阅须在启动前建立。
// RX 与错误 Signal 在 ISR 同步执行，订阅者须非阻塞，不修改订阅或重入生命周期。
// 同端口 ISR 不嵌套；访问发送和共享反馈的 ISR 须符合 FreeRTOS 优先级约束。
template<std::size_t LogicalId>
class Fdcan {
    using Backend = typename bsp::FdcanPortTraits<LogicalId>::Backend;
    static_assert(bsp::fdcan::FdcanConfigurationBackend<Backend>,
                  "Fdcan requires an FDCAN backend");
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

    // 帧引用只在本次同步分发期间有效，需要长期保存时由订阅者复制。
    inline static Signal<const RxFrame&> onReceive{};
    inline static Signal<fdcan::Error> onError{};

    Fdcan() = delete;

    // 只绑定已有 HAL 回调；不创建线程、队列或开启硬件通知。
    [[nodiscard]] static Status init() noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        if (!Owner::canClaim(bsp::Peripheral::Fdcan, LogicalId)) return Status::error;
        if (Owner::owns(bsp::Peripheral::Fdcan, LogicalId)) return Status::ok;
        auto status = Backend::bindRxFifo0Handler(&onRxFifo0);
        if (status != Status::ok) return status;

        status = Backend::bindRxFifo1Handler(&onRxFifo1);
        if (status != Status::ok) return status;

        status = Backend::bindTxEventHandler(&onTxComplete);
        if (status != Status::ok) return status;

        status = Backend::bindErrorHandler(&onHardwareError);
        if (status == Status::ok) Owner::claim(bsp::Peripheral::Fdcan, LogicalId);
        return status;
    }

    [[nodiscard]] static Status readConfig(Configuration& config) noexcept {
        return Backend::readConfig(config);
    }

    [[nodiscard]] static Status writeConfig(const Configuration& config) noexcept {
        return Backend::writeConfig(config);
    }

    // 每次启动先丢弃软件发送缓存，再启动硬件；失败也不恢复旧帧。
    // 生命周期由任务串行安排，不得与收发交错。
    [[nodiscard]] static Status start() noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        if (!Owner::owns(bsp::Peripheral::Fdcan, LogicalId)) return Status::error;
        if (!tx_queue_.init()) return Status::error;
        if (!tx_queue_.reset()) return Status::error;
        return Backend::start();
    }

    [[nodiscard]] static Status stop() noexcept {
        return Owner::owns(bsp::Peripheral::Fdcan, LogicalId) ? Backend::stop() : Status::error;
    }

    // 优先补投旧帧，不能直发时入队；满时淘汰最旧的软件待发帧。
    // data 沿用 Backend 的可读 padding 约定；ok 表示硬件或软件队列接纳。
    [[nodiscard]] static Status transmit(const TxHeader& header,
                                        const std::uint8_t* data) noexcept {
        if (!fdcan::isValidFdcanFrame(header) ||
            (header.length > 0U && data == nullptr)) {
            return Status::error;
        }
        const rtos::CriticalSection guard;
        drainTx();
        if (tx_queue_.empty() && txFree() > 0U &&
            transmitDirect(header, data) == Status::ok) {
            return Status::ok;
        }

        TxFrame frame{header, {}};
        if (header.length > 0U) {
            std::copy_n(data, header.length, frame.data.begin());
        }
        if (tx_queue_.full()) {
            TxFrame discarded{};
            if (!tx_queue_.receive(discarded, 0U)) return Status::error;
        }
        return tx_queue_.send(frame, 0U) ? Status::ok : Status::error;
    }

    // 直接读取不会触发 Signal；不得与 RX ISR 竞争同一个 FIFO。
    // data 的可写容量至少为 max_payload_size。
    [[nodiscard]] static Status receive(fdcan::RxLocation location, RxHeader& header,
                                       std::uint8_t* data) noexcept {
        return Backend::receive(location, header, data);
    }

    [[nodiscard]] static Status releaseTxEvents() noexcept {
        return Backend::releaseTxEvents();
    }

    [[nodiscard]] static std::uint32_t txFree() noexcept {
        return Backend::txFree();
    }

    [[nodiscard]] static std::uint32_t rxPending(fdcan::RxLocation location) noexcept {
        return Backend::rxPending(location);
    }

    [[nodiscard]] static std::uint32_t rxFree(fdcan::RxLocation location) noexcept {
        return Backend::rxFree(location);
    }

    [[nodiscard]] static fdcan::ErrorFlags getError() noexcept {
        return Backend::getError();
    }

private:
    struct TxFrame {
        TxHeader header{};
        std::array<std::uint8_t, max_payload_size> data{};
    };

    inline static rtos::MessageQueue<TxFrame, 12> tx_queue_{};

    [[nodiscard]] static Status transmitDirect(const TxHeader& header,
                                               const std::uint8_t* data) noexcept {
        return Backend::transmit(header, data);
    }

    static void drainTx() noexcept {
        while (!tx_queue_.empty() && txFree() > 0U) {
            TxFrame frame{};
            if (!tx_queue_.peek(frame, 0U)) return;
            if (transmitDirect(frame.header, frame.data.data()) != Status::ok) return;
            // 硬件接纳成功后才释放软件槽位；失败保留队首。
            if (!tx_queue_.receive(frame, 0U)) return;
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
        if (flags == fdcan::ErrorFlags::none) return;
        onError.emit({Status::error, flags});
    }

    static void onRxFifo0() { drainRx(fdcan::RxLocation::FIFO0); }
    static void onRxFifo1() { drainRx(fdcan::RxLocation::FIFO1); }

    // 仅从 TX ISR 调用：先释放硬件事件，再补投软件队列。
    // 任务发送已屏蔽此 ISR，同端口 ISR 不嵌套，无需再添加临界区。
    static void onTxComplete() noexcept {
        if (releaseTxEvents() != Status::ok) return;
        drainTx();
    }
};

} // namespace os

#endif // NOMADOS_FDCAN_QUEUE_VERSION
