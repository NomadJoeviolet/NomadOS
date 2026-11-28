#pragma once

#include <concepts>
#include <type_traits>
#include "NomadOS/core/signal/signal.hpp"
#include "NomadOS/peripheral/connectivity/uart/types.hpp"

namespace os::uart::detail {
[[nodiscard]] bool validReceiveConfig(TransferMode mode, const ReceiveConfig& config) noexcept;
} // namespace os::uart::detail

namespace os::uart {

// 每个 UART 端口组合一个实例；仅在线程持有端口锁时处理数据。
// 不分配内存，不调用 HAL/RTOS；输入时间来自消息，Signal 在当前线程同步执行。
class FrameProcessor {
public:
    using ReceiveSignal = Signal<std::span<const std::uint8_t>>;
    class ErrorSink {
        void* context_;
        bool (*emit_)(void* context, ErrorKind kind);

    public:
        template<class Fn>
            requires (!std::same_as<std::remove_cvref_t<Fn>, ErrorSink>)
        ErrorSink(Fn& fn) noexcept
            : context_(&fn),
              emit_([](void* ctx, ErrorKind kind) { return (*static_cast<Fn*>(ctx))(kind); }) {}

        [[nodiscard]] bool operator()(ErrorKind kind) const { return emit_(context_, kind); }
    };

    void reset(const ReceiveConfig& config = {}) noexcept;
    [[nodiscard]] Mode mode() const noexcept { return mode_; }

    // 返回 false 表示错误回调内修改了接收会话生命周期（或已让出端口锁），须立即终止本轮旧扫描。
    [[nodiscard]] bool process(const detail::RxBlock& block, ReceiveSignal& received, ErrorSink errors);
    void breakCandidate() noexcept;

    // 只有协议模式的半帧需要计时；单帧模式等待 IDLE。
    [[nodiscard]] bool hasCandidate() const noexcept {
        return mode_ == Mode::typed_frame && buffer_.size() != 0;
    }
    [[nodiscard]] bool expire(std::uint32_t now, ReceiveSignal& received, ErrorSink errors);
    [[nodiscard]] std::uint32_t waitTime(std::uint32_t now) const noexcept;

private:
    Mode mode_{Mode::single_frame};
    std::span<std::uint8_t> frame_buffer_{};
    FrameParser parser_{};
    detail::RxBuffer buffer_{};
    bool discard_until_idle_{};
    std::uint32_t wait_started_ms_{};
    std::uint32_t frame_timeout_ms_{};

    bool parseFrames(std::uint32_t now, bool idle_end,
                     ReceiveSignal& received, ErrorSink errors, bool& aborted);
};

} // namespace os::uart
