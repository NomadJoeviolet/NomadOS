#pragma once

#include <array>
#include <cstdint>
#include "BSP/interface/peripheral/fdcan/types.hpp"
#include "BSP/interface/types.hpp"

namespace os::fdcan {

// 系统层复用 BSP 的公共类型；别名不创建新类型，也不增加存储或转换。
using Status = bsp::Status;
using ErrorFlags = bsp::fdcan::ErrorFlags;

struct Error {
    Status status{Status::error};
    ErrorFlags flags{ErrorFlags::none};
};
using Config = bsp::fdcan::Config;
using IdType = bsp::fdcan::IdType;
using FrameType = bsp::fdcan::FrameType;
using FrameFormat = bsp::fdcan::FrameFormat;
using FrameHeader = bsp::fdcan::FrameHeader;
using RxLocation = bsp::fdcan::RxLocation;
using BitTiming = bsp::fdcan::BitTiming;
using Timing = bsp::fdcan::Timing;
using FilterType = bsp::fdcan::FilterType;
using bsp::fdcan::isValidFdcanFrame;

struct RxFrame {
    FrameHeader header{};
    std::array<std::uint8_t, 64> data{};
    std::uint32_t received_at_ms{};
};

} // namespace os::fdcan
