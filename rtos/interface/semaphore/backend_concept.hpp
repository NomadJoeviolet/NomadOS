#pragma once
#include "NomadOS/rtos/interface/types.hpp"
#include <concepts>
namespace os::rtos::interface {
template<class B> concept SemaphoreBackend = requires(typename B::Storage& storage, const typename B::Storage& constStorage, std::uint32_t maxCount, std::uint32_t initialCount, Timeout timeout) {
    { B::init(storage, maxCount, initialCount) } noexcept -> std::same_as<bool>;
    { B::acquire(storage) } noexcept -> std::same_as<bool>;
    { B::acquire(storage, timeout) } noexcept -> std::same_as<bool>;
    { B::acquireFromThread(storage, timeout) } noexcept -> std::same_as<bool>;
    { B::acquireFromISR(storage) } noexcept -> std::same_as<bool>;
    { B::release(storage) } noexcept -> std::same_as<bool>;
    { B::releaseFromThread(storage) } noexcept -> std::same_as<bool>;
    { B::releaseFromISR(storage) } noexcept -> std::same_as<bool>;
    { B::count(constStorage) } noexcept -> std::same_as<std::uint32_t>;
};
}
