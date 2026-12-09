#include "NomadOS/peripheral/connectivity/uart/frame_processor.hpp"

#include <atomic>
#include <cstdint>

namespace os::uart::detail {
namespace {

bool hasStorage(std::span<std::uint8_t> b) noexcept { return b.data() != nullptr && !b.empty(); }

bool overlaps(std::span<std::uint8_t> a_span, std::span<std::uint8_t> b_span) noexcept {
    const auto a = reinterpret_cast<std::uintptr_t>(a_span.data());
    const auto b = reinterpret_cast<std::uintptr_t>(b_span.data());
    return a <= b ? (b - a < a_span.size()) : (a - b < b_span.size());
}

} // namespace

bool validReceiveConfig(TransferMode mode, const ReceiveConfig& config) noexcept {
    const auto rx = config.rx_buffer;
    if (!hasStorage(rx) || rx.size() < 2u || (rx.size() % 2u) != 0u || rx.size() > 65534u) return false;
    // ST HAL 在 IT 空闲接收中忽略 nb_rx_data==0 的 IDLE；single_frame 仅支持循环 DMA。
    if (mode != TransferMode::dma && config.mode == Mode::single_frame) return false;
    switch (config.mode) {
    case Mode::flow_frame:
        return true;
    case Mode::single_frame:
        return hasStorage(config.frame_buffer) && !overlaps(rx, config.frame_buffer);
    case Mode::typed_frame:
        return hasStorage(config.frame_buffer) && hasStorage(config.ring_buffer) &&
            config.parser != nullptr &&
            config.ring_buffer.size() >= config.frame_buffer.size() &&
            config.frame_timeout.raw() > 0 && config.frame_timeout.raw() <= INT32_MAX &&
            !overlaps(rx, config.frame_buffer) && !overlaps(rx, config.ring_buffer) &&
            !overlaps(config.frame_buffer, config.ring_buffer);
    default:
        return false;
    }
}

} // namespace os::uart::detail

namespace os::uart {

void FrameProcessor::reset(const ReceiveConfig& config) noexcept {
    mode_ = config.mode;
    frame_buffer_ = mode_ == Mode::flow_frame ? std::span<std::uint8_t>{} : config.frame_buffer;
    parser_ = mode_ == Mode::typed_frame ? config.parser : nullptr;
    frame_timeout_ms_ = mode_ == Mode::typed_frame ? static_cast<std::uint32_t>(config.frame_timeout.raw()) : 0u;
    buffer_.reset(mode_ == Mode::typed_frame ? config.ring_buffer : frame_buffer_);
    discard_until_idle_ = false;
    wait_started_ms_ = 0u;
}

void FrameProcessor::breakCandidate() noexcept {
    buffer_.clear();
    discard_until_idle_ = mode_ == Mode::single_frame;
}

bool FrameProcessor::process(std::span<const std::uint8_t> dma_slice, std::uint32_t received_at_ms,
                             bool idle_end, bool gap_before,
                             const std::atomic<std::uint32_t>& active_epoch, std::uint32_t slice_epoch,
                             ReceiveSignal& received, ErrorCallback on_error) {
    const auto overwritten = [&]() noexcept {
        return !dma_slice.empty() &&
               static_cast<std::uint32_t>(active_epoch.load(std::memory_order_acquire) - slice_epoch) >= 2u;
    };
    const auto abort_overwritten = [&]() {
        breakCandidate();
        if (idle_end) discard_until_idle_ = false;
        on_error(ErrorKind::overflow);
        return false;
    };

    if (gap_before) breakCandidate();
    if (overwritten()) return abort_overwritten();

    if (mode_ == Mode::flow_frame) {
        received.emit(dma_slice);
        std::atomic_signal_fence(std::memory_order_acq_rel);
        if (!overwritten()) return true;
        on_error(ErrorKind::overflow);
        return false;
    }

    if (mode_ == Mode::single_frame) {
        if (!discard_until_idle_ && dma_slice.size() > buffer_.free()) {
            breakCandidate();
            on_error(ErrorKind::overflow);
        }
        if (discard_until_idle_) {
            if (idle_end) discard_until_idle_ = false;
            return true;
        }
        if (!dma_slice.empty()) {
            (void)buffer_.append(dma_slice);
            std::atomic_signal_fence(std::memory_order_acq_rel);
            if (overwritten()) return abort_overwritten();
        }
        if (idle_end && buffer_.size() != 0u) {
            received.emit(frame_buffer_.first(buffer_.size()));
            buffer_.clear();
        }
        return true;
    }

    expire(received_at_ms, received, on_error);
    if (dma_slice.empty()) return true;
    bool overflow = false;
    for (auto bytes = dma_slice; !bytes.empty();) {
        if (buffer_.size() == 0u) wait_started_ms_ = received_at_ms;
        const auto copied = buffer_.append(bytes);
        bytes = bytes.subspan(copied);
        if (copied != 0u) {
            std::atomic_signal_fence(std::memory_order_acq_rel);
            if (overwritten()) return abort_overwritten();
        }
        if (!parseFrames(received_at_ms, received, on_error)) return true;
        if (buffer_.free() == 0u) {
            buffer_.consume(1u);
            wait_started_ms_ = received_at_ms;
            if (!overflow) {
                overflow = true;
                on_error(ErrorKind::overflow);
            }
            if (!parseFrames(received_at_ms, received, on_error)) return true;
        }
    }
    return true;
}

bool FrameProcessor::parseFrames(std::uint32_t now, ReceiveSignal& received, ErrorCallback on_error) {
    while (buffer_.size() != 0u) {
        const auto result = parser_(buffer_.view());
        if (result.action == ParseAction::need_more && result.size == 0u) return true;
        if ((result.action != ParseAction::discard && result.action != ParseAction::frame) ||
            result.size == 0u || result.size > buffer_.size()) {
            buffer_.clear();
            on_error(ErrorKind::parser_error);
            return false;
        }
        if (result.action == ParseAction::frame) {
            if (result.size > frame_buffer_.size()) {
                on_error(ErrorKind::overflow);
            } else {
                const auto frame = frame_buffer_.first(result.size);
                buffer_.copyFront(frame);
                received.emit(frame);
            }
        }
        buffer_.consume(result.size);
        wait_started_ms_ = now;
    }
    return true;
}

void FrameProcessor::expire(std::uint32_t now, ReceiveSignal& received, ErrorCallback on_error) {
    if (!hasCandidate() || now - wait_started_ms_ < frame_timeout_ms_) return;
    buffer_.consume(1u);
    wait_started_ms_ = now;
    on_error(ErrorKind::frame_timeout);
    (void)parseFrames(now, received, on_error);
}

std::uint32_t FrameProcessor::waitTime(std::uint32_t now) const noexcept {
    if (!hasCandidate()) return waitForever;
    const auto elapsed = now - wait_started_ms_;
    return elapsed >= frame_timeout_ms_ ? 0u : frame_timeout_ms_ - elapsed;
}

} // namespace os::uart
