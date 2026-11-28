#pragma once

#include "BSP/interface/peripheral/i2c/types.hpp"
#include "BSP/interface/types.hpp"

namespace os {
using bsp::TransferMode;
} // namespace os

namespace os::i2c {

using Status = bsp::Status;
using bsp::TransferMode;
using bsp::i2c::Address;
using bsp::i2c::AddressMode;
using bsp::i2c::AddressPolicy;
using bsp::i2c::Config;
using bsp::i2c::ErrorFlags;
using bsp::i2c::RegisterAddressSize;
using bsp::i2c::SpeedSource;

} // namespace os::i2c
