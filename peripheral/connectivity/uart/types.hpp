#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <units/time.h>

#include "BSP/interface/types.hpp"
#include "BSP/interface/peripheral/uart/types.hpp"
#include "NomadOS/peripheral/connectivity/uart/rx_buffer.hpp"

namespace os {
using bsp::TransferMode;
} // namespace os

namespace os::uart {

// 系统层直接复用 BSP 公共类型，不引入 HAL 依赖或额外转换。
using Status = bsp::Status;
using bsp::TransferMode;
using bsp::uart::Config;
using bsp::uart::Direction;
using bsp::uart::ErrorFlags;
using bsp::uart::FlowControl;
using bsp::uart::Parity;
using bsp::uart::RxEvent;
using bsp::uart::RxEventType;
using bsp::uart::StopBits;
using bsp::uart::waitForever;

inline constexpr std::size_t default_rx_buffer_size = 64;
inline constexpr std::size_t default_ring_buffer_size = 128 * 4;

enum class Mode : std::uint8_t { single_frame, flow_frame, typed_frame };
enum class ParseAction : std::uint8_t { need_more, discard, frame };

struct ParseResult {
    ParseAction action{ParseAction::need_more};
    std::size_t size{};
};

using FrameParser = ParseResult (*)(ByteView) noexcept;

// 本模式使用的存储由调用方持有，到成功 stop() 前保持有效且互不重叠。
struct ReceiveConfig {
    Mode mode{Mode::single_frame};
    std::span<std::uint8_t> rx_buffer{};
    std::span<std::uint8_t> frame_buffer{};
    std::span<std::uint8_t> ring_buffer{};
    FrameParser parser{};
    units::time::milliseconds<std::int64_t> frame_timeout{};
    bool auto_recover{true};
};

enum class ErrorKind : std::uint8_t { hardware, overflow, parser_error, frame_timeout };

struct Error {
    ErrorKind kind;
    Status status{Status::error};
    ErrorFlags flags{ErrorFlags::none};
};

} // namespace os::uart
