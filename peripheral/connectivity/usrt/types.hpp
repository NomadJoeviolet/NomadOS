#pragma once

#include "BSP/interface/types.hpp"
#include "BSP/interface/peripheral/usrt/types.hpp"

namespace os {
using bsp::TransferMode;
} // namespace os

namespace os::usrt {

using Status = bsp::Status;
using bsp::TransferMode;
using bsp::usrt::ClockPhase;
using bsp::usrt::ClockPolarity;
using bsp::usrt::Config;
using bsp::usrt::Direction;
using bsp::usrt::ErrorFlags;
using bsp::usrt::LastBitClock;
using bsp::usrt::Parity;
using bsp::usrt::StopBits;

} // namespace os::usrt
