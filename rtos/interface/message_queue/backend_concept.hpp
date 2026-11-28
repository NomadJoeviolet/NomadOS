#pragma once
#include "NomadOS/rtos/interface/types.hpp"
#include <concepts>
#include <cstddef>
namespace os::rtos::interface {
template<class B, class T, std::size_t N> concept MessageQueueBackend =
requires(typename B::template Storage<T,N>& storage, const typename B::template Storage<T,N>& constStorage, T& value, Timeout timeout) {
    { B::init(storage) } noexcept -> std::same_as<bool>;
    { B::destroy(storage) } noexcept -> std::same_as<bool>;
    { B::send(storage, value, timeout) } noexcept -> std::same_as<bool>;
    { B::receive(storage, value) } noexcept -> std::same_as<bool>;
    { B::receive(storage, value, timeout) } noexcept -> std::same_as<bool>;
    { B::peek(storage, value, timeout) } noexcept -> std::same_as<bool>;
    { B::sendFromThread(storage, value, timeout) } noexcept -> std::same_as<bool>;
    { B::receiveFromThread(storage, value, timeout) } noexcept -> std::same_as<bool>;
    { B::peekFromThread(storage, value, timeout) } noexcept -> std::same_as<bool>;
    { B::sendFromISR(storage, value) } noexcept -> std::same_as<bool>;
    { B::receiveFromISR(storage, value) } noexcept -> std::same_as<bool>;
    { B::peekFromISR(storage, value) } noexcept -> std::same_as<bool>;
    { B::size(constStorage) } noexcept -> std::same_as<std::size_t>;
    { B::reset(storage) } noexcept -> std::same_as<bool>;
};
}
