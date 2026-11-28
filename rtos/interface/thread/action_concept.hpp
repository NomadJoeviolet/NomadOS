#pragma once
#include <concepts>
#include "NomadOS/rtos/interface/types.hpp"
namespace os::rtos::interface {
template <class B>
concept ThreadActionBackend = requires(Tick tick, std::uint32_t value) {
    { B::delay_until_ms(value) } noexcept -> std::same_as<bool>;
    { B::delay_ticks(tick) } noexcept -> std::same_as<bool>;
    { B::delay_until_ticks(tick) } noexcept -> std::same_as<bool>;
    { B::yield() } noexcept -> std::same_as<void>;
};
} // namespace os::rtos::interface
