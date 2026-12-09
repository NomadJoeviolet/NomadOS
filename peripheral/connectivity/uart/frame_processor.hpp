#pragma once

#include <atomic>
#include <cstdint>
#include <span>
#include "NomadOS/core/signal/signal.hpp"
#include "NomadOS/peripheral/connectivity/uart/types.hpp"

namespace os::uart::detail {
[[nodiscard]] bool validReceiveConfig(TransferMode mode, const ReceiveConfig& config) noexcept;
} // namespace os::uart::detail

namespace os::uart {

// 每个 UART 端口组合一个实例；仅在线程持有端口锁时处理数据，不分配内存，不调用 HAL/RTOS。
class FrameProcessor {
public:
    using ReceiveSignal = Signal<std::span<const std::uint8_t>>;
    using ErrorCallback = void (*)(ErrorKind);

    void reset(const ReceiveConfig& config = {}) noexcept;
    [[nodiscard]] Mode mode() const noexcept { return mode_; }

    [[nodiscard]] bool process(std::span<const std::uint8_t> dma_slice, std::uint32_t received_at_ms,
                               bool idle_end, bool gap_before,
                               const std::atomic<std::uint32_t>& active_epoch, std::uint32_t slice_epoch,
                               ReceiveSignal& received, ErrorCallback on_error);

    void breakCandidate() noexcept;

    [[nodiscard]] bool hasCandidate() const noexcept {
        return mode_ == Mode::typed_frame && buffer_.size() != 0u;
    }
    void expire(std::uint32_t now, ReceiveSignal& received, ErrorCallback on_error);
    [[nodiscard]] std::uint32_t waitTime(std::uint32_t now) const noexcept;

private:
    Mode mode_{Mode::single_frame};
    std::span<std::uint8_t> frame_buffer_{};
    FrameParser parser_{};
    detail::RxBuffer buffer_{};
    bool discard_until_idle_{};
    std::uint32_t wait_started_ms_{};
    std::uint32_t frame_timeout_ms_{};

    bool parseFrames(std::uint32_t now, ReceiveSignal& received, ErrorCallback on_error);
};

} // namespace os::uart
