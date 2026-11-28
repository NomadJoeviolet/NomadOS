#pragma once
#include "NomadOS/rtos/objects/event_group/types.hpp"
#include "NomadOS/rtos/interface/types.hpp"
#include <concepts>
#include <type_traits>
namespace os::rtos::interface {
template<class B> concept EventGroupBackend = requires(typename B::Storage& storage, const typename B::Storage& constStorage, std::uint32_t bits, std::uint32_t mask, event_group::WaitMode mode, bool clearOnExit, Timeout timeout) {
    typename std::integral_constant<std::uint32_t, B::usableBits>;
    { B::init(storage) } noexcept -> std::same_as<bool>;
    { B::set(storage, bits) } noexcept -> std::same_as<bool>;
    { B::clear(storage, bits) } noexcept -> std::same_as<bool>;
    { B::setFromThread(storage, bits) } noexcept -> std::same_as<bool>;
    { B::clearFromThread(storage, bits) } noexcept -> std::same_as<bool>;
    { B::get(constStorage) } noexcept -> std::same_as<std::uint32_t>;
    { B::wait(storage, mask, mode, clearOnExit, timeout) } noexcept -> std::same_as<std::uint32_t>;
    { B::setFromISR(storage, bits) } noexcept -> std::same_as<bool>;
    { B::clearFromISR(storage, bits) } noexcept -> std::same_as<bool>;
};
}
