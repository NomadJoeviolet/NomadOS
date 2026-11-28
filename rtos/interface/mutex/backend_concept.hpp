#pragma once
#include "NomadOS/rtos/interface/types.hpp"
#include <concepts>
namespace os::rtos::interface {
template<class B> concept MutexBackend = requires(typename B::Storage& storage, Timeout timeout) {
    { B::init(storage) } noexcept -> std::same_as<bool>;
    { B::destroy(storage) } noexcept -> std::same_as<bool>;
    { B::lock(storage) } noexcept -> std::same_as<void>;
    { B::try_lock(storage) } noexcept -> std::same_as<bool>;
    { B::try_lock_for(storage, timeout) } noexcept -> std::same_as<bool>;
    { B::unlock(storage) } noexcept -> std::same_as<void>;
};
}
