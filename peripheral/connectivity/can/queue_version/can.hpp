#pragma once

#include "NomadOS/config.hpp"

#if NOMADOS_CAN_QUEUE_VERSION

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include "BSP/interface/peripheral/can/backend_concept.hpp"
#include "BSP/interface/peripheral/can/can_traits.hpp"
#include "NomadOS/core/signal/signal.hpp"
#include "NomadOS/peripheral/common/resource_owner.hpp"
#include "NomadOS/peripheral/connectivity/can/types.hpp"
#include "NomadOS/rtos/objects/critical_section/critical_section.hpp"
#include "NomadOS/rtos/objects/message_queue/message_queue.hpp"
#include "NomadOS/rtos/services/clock.hpp"

namespace os::can::detail {
struct Worker;
using StepFn = bool (*)();
[[nodiscard]] Status initThread(std::size_t id, StepFn step) noexcept;
void notifyThread() noexcept;
} // namespace os::can::detail

namespace os {

// LogicalId 是逻辑端口编号，由 Traits 选择具体平台、系列和物理 CAN 实例。
// 每个逻辑端口拥有独立静态收发队列；发送事务以 RTOS 临界区保护。
// HAL 和 RTOS 内核初始化完成、相关通知关闭后调用 init()。
// 使用发送和收发处理入口前，先在任务上下文调用 start() 完成队列准备。
// init/start/stop 与主动发送由调用方串行管理；process 仅由共享任务调用。
// 收发 ISR 必须处于 FreeRTOS 允许调用系统 API 的优先级范围；同端口 ISR 不嵌套。
// 订阅者不得重入 process；信号连接与生命周期修改由调用方串行管理。
template<std::size_t LogicalId>
class Can {
    friend struct can::detail::Worker;

    using Backend = typename bsp::CanPortTraits<LogicalId>::Backend;
    static_assert(bsp::can::CanConfigurationBackend<Backend>,
                  "Can requires a CAN backend");
    using Owner = peripheral::common::ResourceOwner<Backend::physical_resource>;

    static_assert((NOMADOS_CAN_RUNTIME_MASK & ~0xEu) == 0u,
                  "NOMADOS_CAN_RUNTIME_MASK selects logical CAN ports 1..3");
    static constexpr bool runtimeEnabled = LogicalId >= 1 && LogicalId <= 3 &&
        ((NOMADOS_CAN_RUNTIME_MASK >> LogicalId) & 1u) != 0u;

public:
    using Status = can::Status;
    using Configuration = can::Config;
    using TxHeader = typename Backend::TxHeader;
    using RxHeader = typename Backend::RxHeader;
    using RxFrame = can::RxFrame;
    static constexpr std::size_t max_payload_size = Backend::max_payload_size;
    // 普通接收回调由共享通信任务分发。
    inline static Signal<const RxFrame&> onReceive{};
    // 错误回调在 ERROR ISR 中同步执行，须在 init/start 前永久连接。
    // 订阅者必须非阻塞；不得修改订阅关系或重入 init/start/stop 等生命周期。
    inline static Signal<can::Error> onError{};

    // 端口通过静态函数访问，不创建驱动对象或触发构造期初始化。
    Can() = delete;

    // 先准备共享任务再绑定入口；不创建端口队列或开启硬件通知。
    // 任一步失败立即返回，调用方须确认成功后才允许启动端口。
    [[nodiscard]] static Status init() noexcept {
        static_assert(runtimeEnabled, "Can runtime is disabled for this logical port");
        if (!Owner::canClaim(bsp::Peripheral::Can, LogicalId)) return Status::error;
        if (Owner::owns(bsp::Peripheral::Can, LogicalId)) return Status::ok;
        auto status = can::detail::initThread(LogicalId, &process);
        if (status != Status::ok) return status;
        status = Backend::bindRxFifo0Handler(&onRxFifo0);
        if (status != Status::ok) return status;

        status = Backend::bindRxFifo1Handler(&onRxFifo1);
        if (status != Status::ok) return status;

        status = Backend::bindTxCompleteHandler(&onTxComplete);
        if (status != Status::ok) return status;

        status = Backend::bindErrorHandler(&onHardwareError);
        if (status == Status::ok) Owner::claim(bsp::Peripheral::Can, LogicalId);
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
        static_assert(runtimeEnabled, "Can runtime is disabled for this logical port");
        if (!Owner::owns(bsp::Peripheral::Can, LogicalId)) return Status::error;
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
        can::detail::notifyThread();
        return Status::ok;
    }

    // 关闭后台处理后再停硬件；失败恢复原状态，成功清空 RX。
    // 已出队的回调可在 stop 返回后完成；此处不等待订阅者。
    [[nodiscard]] static Status stop() noexcept {
        if (!Owner::owns(bsp::Peripheral::Can, LogicalId)) return Status::error;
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
            can::detail::notifyThread();
        }
        return status;
    }

    [[nodiscard]] static std::uint32_t rxDropped() noexcept {
        return rx_dropped_.load(std::memory_order_relaxed);
    }

    // ok 表示硬件或软件队列已接纳；队列满时淘汰最旧帧并保留最新帧。
    // 载荷先补齐为八字节；零长度允许空指针，直接发送与入队共用副本。
    [[nodiscard]] static Status transmit(const TxHeader& header,
                                        const std::uint8_t* data) noexcept {
        if (!can::isValidCanFrame(header) ||
            (header.length > 0U && data == nullptr)) {
            return Status::error;
        }
        TxFrame frame{header, {}};
        if (header.length > 0U) {
            std::copy_n(data, header.length, frame.data.begin());
        }
        const rtos::CriticalSection guard;
        drainTx();
        const bool was_empty = tx_queue_.empty();
        if (was_empty && txFree() > 0U &&
            transmitDirect(frame.header, frame.data.data()) == Status::ok) {
            return Status::ok;
        }

        if (tx_queue_.full()) {
            TxFrame discarded{};
            if (!tx_queue_.receive(discarded, 0U)) return Status::error;
        }
        const bool queued = tx_queue_.send(frame, 0U);
        // 首个待发帧获得一次处理机会；持续失败时等待后续事件，不自通知重试。
        if (queued && was_empty && active_) can::detail::notifyThread();
        return queued ? Status::ok : Status::error;
    }

    // 从指定 FIFO 取出一帧，由 Backend 完成硬件槽位释放；不分发接收回调。
    // data 由调用者提供，容量至少为 max_payload_size；None 的处理沿用 Backend。
    [[nodiscard]] static Status receive(can::RxLocation location, RxHeader& header,
                                       std::uint8_t* data) noexcept {
        return Backend::receive(location, header, data);
    }

    // 查询单位为帧/槽位，只反映当前状态，不预留硬件邮箱。
    [[nodiscard]] static std::uint32_t txFree() noexcept {
        return Backend::txFree();
    }

    [[nodiscard]] static std::uint32_t rxPending(can::RxLocation location) noexcept {
        return Backend::rxPending(location);
    }

    [[nodiscard]] static std::uint32_t rxFree(can::RxLocation location) noexcept {
        return Backend::rxFree(location);
    }

    [[nodiscard]] static can::ErrorFlags getError() noexcept {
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

    static void drainRx(can::RxLocation location) {
        const auto pending = rxPending(location);
        bool queued = false;
        for (std::uint32_t count = 0; count < pending; ++count) {
            RxFrame frame{};
            if (receive(location, frame.header, frame.data.data()) != Status::ok) break;
            frame.received_at_ms = rtos::Clock::nowMs();
            if (rx_queue_.send(frame, 0U)) queued = true;
            else rx_dropped_.fetch_add(1, std::memory_order_relaxed);
        }
        if (queued) can::detail::notifyThread();
    }

    // 不经过队列/任务通知或 active_ 门控，保留启动期间的错误。
    static void onHardwareError(can::ErrorFlags flags) {
        if (flags == can::ErrorFlags::none) return;
        onError.emit({Status::error, flags});
    }

    static void onRxFifo0() { drainRx(can::RxLocation::FIFO0); }
    static void onRxFifo1() { drainRx(can::RxLocation::FIFO1); }

    // 仅由已绑定的发送完成 ISR 调用，任务不得把该入口作为周期补投服务。
    static void onTxComplete() noexcept {
        const rtos::CriticalSection guard;
        if (active_ && !tx_queue_.empty()) can::detail::notifyThread();
    }
};

namespace can::detail {
struct Worker {
    template<std::size_t Id>
    [[nodiscard]] static bool step() { return Can<Id>::process(); }
};
} // namespace can::detail

} // namespace os

#endif // NOMADOS_CAN_QUEUE_VERSION
