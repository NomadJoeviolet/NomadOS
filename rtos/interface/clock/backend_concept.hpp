#pragma once
#include <concepts>
#include <type_traits>
#include "NomadOS/rtos/interface/types.hpp"
namespace os::rtos::interface {
template<class B> concept ClockBackend = requires {
    typename std::bool_constant<(B::tickRateHz > 0)>;
    requires B::tickRateHz > 0;
    typename std::integral_constant<Tick, B::maxFiniteWait>;
    typename std::integral_constant<Tick, B::maxPeriod>;
    { B::nowTicks() } noexcept -> std::same_as<Tick>;
    { B::nowMs() } noexcept -> std::same_as<std::uint32_t>;
    { B::hasHighResolutionCounter() } noexcept -> std::same_as<bool>;
    { B::highResolutionCount() } noexcept -> std::same_as<std::uint32_t>;
    { B::highResolutionFrequencyHz() } noexcept -> std::same_as<std::uint32_t>;
};
}
