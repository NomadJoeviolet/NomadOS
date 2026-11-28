#include "NomadOS/peripheral/connectivity/uart/frame_processor.hpp"

#include <bit>
#include <cstdint>

namespace os::uart::detail {
namespace {

bool hasStorage(std::span<std::uint8_t> b) noexcept {
    return b.data() != nullptr && !b.empty();
}

bool overlaps(std::span<std::uint8_t> a_span, std::span<std::uint8_t> b_span) noexcept {
    const auto a = reinterpret_cast<std::uintptr_t>(a_span.data());
    const auto b = reinterpret_cast<std::uintptr_t>(b_span.data());
    return a <= b ? (b - a < a_span.size()) : (a - b < b_span.size());
}

} // namespace

bool validReceiveConfig(TransferMode mode, const ReceiveConfig& config) noexcept {
    const auto rx = config.rx_buffer;
    if (!hasStorage(rx) || rx.size() > max_rx_buffer_size) return false;
    if (mode == TransferMode::dma) {
        if (rx.size() < 2u || !std::has_single_bit(rx.size())) return false;
    } else {
        // ST HAL 在 IT 空闲接收中忽略 nb_rx_data==0 的 IDLE；single_frame 仅支持循环 DMA。
        if (config.mode == Mode::single_frame) return false;
        if (config.mode == Mode::flow_frame && (rx.size() < 2u || (rx.size() % 2u) != 0u)) return false;
    }
    switch (config.mode) {
    case Mode::flow_frame:
        return true;
    case Mode::single_frame:
        return hasStorage(config.frame_buffer) && !overlaps(rx, config.frame_buffer);
    case Mode::typed_frame:
        return hasStorage(config.frame_buffer) && hasStorage(config.ring_buffer) &&
            std::has_single_bit(config.ring_buffer.size()) && config.parser != nullptr &&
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
    frame_timeout_ms_ = mode_ == Mode::typed_frame
        ? static_cast<std::uint32_t>(config.frame_timeout.raw()) : 0;
    // 单帧只追加、整帧清空，读头始终为零；直接借用输出存储，不增加一次复制。
    buffer_.reset(mode_ == Mode::typed_frame ? config.ring_buffer : frame_buffer_);
    discard_until_idle_ = false;
    wait_started_ms_ = 0;
}

void FrameProcessor::breakCandidate() noexcept {
    buffer_.clear();
    discard_until_idle_ = mode_ == Mode::single_frame;
}

bool FrameProcessor::process(const detail::RxBlock& block,
                             ReceiveSignal& received, ErrorSink errors) {
    if (block.gap_before) breakCandidate();
    auto bytes = std::span(block.data).first(block.size);
    if (mode_ == Mode::flow_frame) {
        received.emit(bytes);
        return true;
    }

    // 单帧超长后整帧作废，直到 IDLE 才恢复，不能把剩余尾部当作新帧。
    if (mode_ == Mode::single_frame && !discard_until_idle_ && bytes.size() > buffer_.free()) {
        breakCandidate();
        if (!errors(ErrorKind::overflow)) return false;
    }
    if (discard_until_idle_) {
        if (block.idle_end) discard_until_idle_ = false;
        return true;
    }

    const auto now = block.received_at_ms;
    if (!expire(now, received, errors)) return false;
    bool aborted = false;
    bool overflow = false;
    do {
        if (buffer_.size() == 0) wait_started_ms_ = now;
        bytes = bytes.subspan(buffer_.append(bytes));
        // IDLE 只在本块全部追加后生效；零新增 IDLE 也经过这里结束单帧。
        if (!parseFrames(now, block.idle_end && bytes.empty(), received, errors, aborted))
            return !aborted;
        if (mode_ == Mode::typed_frame && buffer_.free() == 0) {
            // 满缓存仍缺数据：仅移除一个候选头，保留后续可能已经完整的帧。
            buffer_.consume(1);
            wait_started_ms_ = now;
            if (!overflow) {
                overflow = true;
                if (!errors(ErrorKind::overflow)) return false;
            }
            if (!parseFrames(now, false, received, errors, aborted))
                return !aborted;
        }
    } while (!bytes.empty());
    return true;
}

bool FrameProcessor::parseFrames(std::uint32_t now, bool idle_end,
                                 ReceiveSignal& received, ErrorSink errors, bool& aborted) {
    while (buffer_.size() != 0) {
        // 共用结果处理：单帧由 IDLE 判定，协议帧由 parser 判定，可跨 IDLE。
        const auto result = mode_ == Mode::single_frame
            ? (idle_end ? ParseResult{ParseAction::frame, buffer_.size()} : ParseResult{})
            : parser_(buffer_.view());
        if (result.action == ParseAction::need_more && result.size == 0) return true;
        const bool consume = result.action == ParseAction::discard || result.action == ParseAction::frame;
        if (!consume || result.size == 0 || result.size > buffer_.size()) {
            buffer_.clear();
            if (!errors(ErrorKind::parser_error)) aborted = true;
            return false;
        }
        if (result.action == ParseAction::frame) {
            if (result.size > frame_buffer_.size()) {
                if (!errors(ErrorKind::overflow)) { aborted = true; return false; }
            } else {
                const auto frame = frame_buffer_.first(result.size);
                if (mode_ == Mode::typed_frame) buffer_.copyFront(frame);
                received.emit(frame);
            }
        }
        if (mode_ == Mode::single_frame) buffer_.clear();
        else buffer_.consume(result.size);
        wait_started_ms_ = now;
    }
    return true;
}

bool FrameProcessor::expire(std::uint32_t now, ReceiveSignal& received, ErrorSink errors) {
    if (!hasCandidate() || now - wait_started_ms_ < frame_timeout_ms_) return true;
    buffer_.consume(1);
    wait_started_ms_ = now;
    if (!errors(ErrorKind::frame_timeout)) return false;
    bool aborted = false;
    (void)parseFrames(now, false, received, errors, aborted);
    return !aborted;
}

std::uint32_t FrameProcessor::waitTime(std::uint32_t now) const noexcept {
    if (!hasCandidate()) return waitForever;
    const auto elapsed = now - wait_started_ms_;
    return elapsed >= frame_timeout_ms_ ? 0 : frame_timeout_ms_ - elapsed;
}

} // namespace os::uart
