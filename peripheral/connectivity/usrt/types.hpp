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
using bsp::usrt::ErrorFlags;

} // namespace os::usrt
