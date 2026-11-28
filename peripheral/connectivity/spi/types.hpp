#pragma once

#include <concepts>
#include <span>
#include <type_traits>
#include "BSP/interface/peripheral/spi/types.hpp"
#include "BSP/interface/types.hpp"

namespace os {
using bsp::TransferMode;
} // namespace os

namespace os::spi {

using Status = bsp::Status;
using bsp::TransferMode;
using bsp::spi::BitOrder;
using bsp::spi::ClockPhase;
using bsp::spi::ClockPolarity;
using bsp::spi::Config;
using bsp::spi::Direction;
using bsp::spi::ErrorFlags;
using bsp::spi::Frame;
using bsp::spi::FrameSize;
using bsp::spi::NssMode;
using bsp::spi::Role;
using bsp::spi::SpeedSource;

template<class P>
concept CsPolicy = requires(P& policy, bool active) {
    { policy(active) } noexcept -> std::same_as<void>;
};

struct NullCsPolicy {
    constexpr void operator()(bool) const noexcept {}
};

template<class R>
concept TxBuffer = std::convertible_to<R, std::span<const std::uint8_t>> !=
                   std::convertible_to<R, std::span<const std::uint16_t>>;

template<class R>
concept RxBuffer = std::convertible_to<R, std::span<std::uint8_t>> !=
                   std::convertible_to<R, std::span<std::uint16_t>>;

template<class R>
using FrameOf = std::conditional_t<std::convertible_to<R, std::span<const std::uint8_t>>,
                                  std::uint8_t, std::uint16_t>;

} // namespace os::spi
