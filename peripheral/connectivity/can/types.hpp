#pragma once

#include <array>
#include <cstdint>
#include "BSP/interface/peripheral/can/types.hpp"
#include "BSP/interface/types.hpp"

namespace os::can {

// 系统层复用 BSP 的经典 CAN 公共类型；与 fdcan / uart 完全独立，不共享头文件或别名。
using Status = bsp::Status;
using ErrorFlags = bsp::can::ErrorFlags;

struct Error {
    Status status{Status::error};
    ErrorFlags flags{ErrorFlags::none};
};

using IdType = bsp::can::IdType;
using FrameType = bsp::can::FrameType;
using FrameHeader = bsp::can::FrameHeader;
using RxLocation = bsp::can::RxLocation;
using OperatingMode = bsp::can::OperatingMode;
using BitTiming = bsp::can::BitTiming;
using Config = bsp::can::Config;
using FilterType = bsp::can::FilterType;
using Filter = bsp::can::Filter;
using bsp::can::isValidCanFrame;

struct RxFrame {
    FrameHeader header{};
    std::array<std::uint8_t, 8> data{};
    std::uint32_t received_at_ms{};
};

} // namespace os::can
