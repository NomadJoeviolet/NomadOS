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
struct Worker;
using StepFn = bool (*)();
[[nodiscard]] Status initThread(std::size_t id, StepFn step) noexcept;
void notifyThread() noexcept;
} // namespace os::fdcan::detail

namespace os {

// LogicalId 是逻辑端口编号，由 Traits 选择具体平台、系列和物理 FDCAN 实例。
// 每个逻辑端口拥有独立静态收发队列；发送事务以 RTOS 临界区保护。
// HAL 和 RTOS 内核初始化完成、相关通知关闭后调用 init()。
// 使用发送和收发处理入口前，先在任务上下文调用 start() 完成队列准备。
// init/start/stop 与主动发送由调用方串行管理；process 仅由共享任务调用。
// 收发 ISR 必须处于 FreeRTOS 允许调用系统 API 的优先级范围；同端口 ISR 不嵌套。
// 订阅者不得重入 process；信号连接与生命周期修改由调用方串行管理。
template<std::size_t LogicalId>
class Fdcan {
    friend struct fdcan::detail::Worker;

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
    // 普通接收回调由共享通信任务分发。
    inline static Signal<const RxFrame&> onReceive{};
    // 错误回调在 ERROR ISR 中同步执行，须在 init/start 前永久连接。
    // 订阅者必须非阻塞；不得修改订阅关系或重入 init/start/stop 等生命周期。
    inline static Signal<fdcan::Error> onError{};

    // 端口通过静态函数访问，不创建驱动对象或触发构造期初始化。
    Fdcan() = delete;

    // 先准备共享任务再绑定入口；不创建端口队列或开启硬件通知。
    // 任一步失败立即返回，调用方须确认成功后才允许启动端口。
    [[nodiscard]] static Status init() noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        if (!Owner::canClaim(bsp::Peripheral::Fdcan, LogicalId)) return Status::error;
        if (Owner::owns(bsp::Peripheral::Fdcan, LogicalId)) return Status::ok;
        auto status = fdcan::detail::initThread(LogicalId, &process);
        if (status != Status::ok) return status;
        status = Backend::bindRxFifo0Handler(&onRxFifo0);
        if (status != Status::ok) return status;

        status = Backend::bindRxFifo1Handler(&onRxFifo1);
        if (status != Status::ok) return status;

        status = Backend::bindTxEventHandler(&onTxComplete);
        if (status != Status::ok) return status;

        status = Backend::bindErrorHandler(&onHardwareError);
        if (status == Status::ok) Owner::claim(bsp::Peripheral::Fdcan, LogicalId);
        return status;
    }

    // 配置存储由调用者提供；读写含义和启停要求沿用 Backend，不保存配置副本。
    [[nodiscard]] static Status readConfig(Configuration& config) noexcept {
        return Backend::readConfig(config);
    }

    [[nodiscard]] static Status writeConfig(const Configuration& config) noexcept {
        return Backend::writeConfig(config);
    }

    // 每次启动清空软件收发缓存，再启动硬件；失败也不恢复旧帧。
    // 平台须已完成 HAL 初始化；队列 reset 仅支持任务上下文。
    [[nodiscard]] static Status start() noexcept {
        static_assert(runtimeEnabled, "Fdcan runtime is disabled for this logical port");
        if (!Owner::owns(bsp::Peripheral::Fdcan, LogicalId)) return Status::error;
        {
            const rtos::CriticalSection guard;
            active_ = false;
            rx_dropped_.store(0, std::memory_order_relaxed);
        }
        if (!rx_queue_.init() || !tx_queue_.init()) return Status::error;
        if (!rx_queue_.reset() || !tx_queue_.reset()) return Status::error;
        const auto status = Backend::start();
        if (status != Status::ok) return status;
        {
            const rtos::CriticalSection guard;
            active_ = true;
        }
        fdcan::detail::notifyThread();
        return Status::ok;
    }

    // 关闭后台处理后再停硬件；失败恢复原状态，成功清空 RX。
    // 已出队的回调可在 stop 返回后完成；此处不等待订阅者。
    [[nodiscard]] static Status stop() noexcept {
        if (!Owner::owns(bsp::Peripheral::Fdcan, LogicalId)) return Status::error;
        bool was_active;
        {
            const rtos::CriticalSection guard;
            was_active = active_;
            active_ = false;
        }
        const auto status = Backend::stop();
        if (status == Status::ok) {
            (void)rx_queue_.reset();
        } else {
            {
                const rtos::CriticalSection guard;
                active_ = was_active;
            }
            fdcan::detail::notifyThread();
        }
        return status;
    }

    [[nodiscard]] static std::uint32_t rxDropped() noexcept {
        return rx_dropped_.load(std::memory_order_relaxed);
    }

    // ok 表示硬件或软件队列已接纳；队列满时淘汰最旧帧并保留最新帧。
    // 直接发送仍沿用 Backend 对 data 可读 padding 的要求；入队只复制实际长度。
    [[nodiscard]] static Status transmit(const TxHeader& header,
                                        const std::uint8_t* data) noexcept {
        if (!fdcan::isValidFdcanFrame(header) ||
            (header.length > 0U && data == nullptr)) {
            return Status::error;
        }
        const rtos::CriticalSection guard;
        drainTx();
        const bool was_empty = tx_queue_.empty();
        if (was_empty && txFree() > 0U &&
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
        const bool queued = tx_queue_.send(frame, 0U);
        // 首个待发帧获得一次处理机会；持续失败时等待后续事件，不自通知重试。
        if (queued && was_empty && active_) fdcan::detail::notifyThread();
        return queued ? Status::ok : Status::error;
    }

    // 从指定 FIFO 取出一帧，由 Backend 完成硬件槽位释放；不分发接收回调。
    // data 由调用者提供，容量至少为 max_payload_size；None 的处理沿用 Backend。
    [[nodiscard]] static Status receive(fdcan::RxLocation location, RxHeader& header,
                                       std::uint8_t* data) noexcept {
        return Backend::receive(location, header, data);
    }

    // 释放进入本次调用时已有的发送事件；具体 FIFO 操作由 Backend 完成。
    [[nodiscard]] static Status releaseTxEvents() noexcept {
        return Backend::releaseTxEvents();
    }

    // 查询单位为帧/槽位，只反映当前状态，不预留资源；发送空位不含专用 Tx Buffer。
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

    inline static rtos::MessageQueue<RxFrame, 12> rx_queue_{};
    inline static rtos::MessageQueue<TxFrame, 12> tx_queue_{};
    inline static bool active_{};
    inline static std::atomic<std::uint32_t> rx_dropped_{};

    // 每轮处理进入时已有的最多八帧 RX，再补投 TX；回调在临界区外执行。
    // 返回是否仍有 RX 积压，不因本轮做过工作而追加空扫描或忙等 TX。
    [[nodiscard]] static bool process() {
        std::size_t pending;
        {
            const rtos::CriticalSection guard;
            if (!active_) return false;
            pending = std::min(rx_queue_.size(), std::size_t{8});
        }
        for (std::size_t count = 0; count < pending; ++count) {
            RxFrame frame{};
            {
                const rtos::CriticalSection guard;
                if (!active_) return false;
                if (!rx_queue_.receive(frame, 0U)) break;
            }
            onReceive.emit(frame);
        }
        const rtos::CriticalSection guard;
        if (!active_) return false;
        drainTx();
        // 检查后到达的报文仍会通知线程，等待时消费通知，不在处理尾部清除。
        return !rx_queue_.empty();
    }

    [[nodiscard]] static Status transmitDirect(const TxHeader& header,
                                               const std::uint8_t* data) noexcept {
        return Backend::transmit(header, data);
    }

    static void drainTx() noexcept {
        const auto pending = tx_queue_.size();
        for (std::size_t count = 0; count < pending && !tx_queue_.empty() && txFree() > 0U; ++count) {
            TxFrame frame{};
            if (!tx_queue_.peek(frame, 0U)) return;
            if (transmitDirect(frame.header, frame.data.data()) != Status::ok) return;
            if (!tx_queue_.receive(frame, 0U)) return;
        }
    }

    static void drainRx(fdcan::RxLocation location) {
        const auto pending = rxPending(location);
        bool queued = false;
        for (std::uint32_t count = 0; count < pending; ++count) {
            RxFrame frame{};
            if (receive(location, frame.header, frame.data.data()) != Status::ok) break;
            frame.received_at_ms = rtos::Clock::nowMs();
            if (rx_queue_.send(frame, 0U)) queued = true;
            else rx_dropped_.fetch_add(1, std::memory_order_relaxed);
        }
        if (queued) fdcan::detail::notifyThread();
    }

    // 不经过队列/任务通知或 active_ 门控，保留启动期间的错误。
    static void onHardwareError(fdcan::ErrorFlags flags) {
        if (flags == fdcan::ErrorFlags::none) return;
        onError.emit({Status::error, flags});
    }

    static void onRxFifo0() { drainRx(fdcan::RxLocation::FIFO0); }
    static void onRxFifo1() { drainRx(fdcan::RxLocation::FIFO1); }

    // 仅由已绑定的发送完成 ISR 调用，任务不得把该入口作为周期补投服务。
    static void onTxComplete() noexcept {
        if (releaseTxEvents() != Status::ok) return;
        const rtos::CriticalSection guard;
        if (active_ && !tx_queue_.empty()) fdcan::detail::notifyThread();
    }
};

namespace fdcan::detail {
struct Worker {
    template<std::size_t Id>
    [[nodiscard]] static bool step() { return Fdcan<Id>::process(); }
};
} // namespace fdcan::detail

} // namespace os

#endif // NOMADOS_FDCAN_QUEUE_VERSION
