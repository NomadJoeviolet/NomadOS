#pragma once

#include "NomadOS/rtos/objects/thread/types.hpp"
#include <concepts>
#include <cstddef>
#include <type_traits>

namespace os::rtos::interface {
template <class Implementation>
concept ThreadBackend = requires(
    typename Implementation::Storage& storage, std::size_t bytes
) {
    { Implementation::isValidStackSize(bytes) } noexcept -> std::same_as<bool>;
    typename std::bool_constant<Implementation::isValidStackSize(0)>;
    { Implementation::start(storage) } noexcept -> std::same_as<bool>;
    { Implementation::destroy(storage) } noexcept -> std::same_as<bool>;
};

template <class Implementation>
concept DynamicThreadBackend =
    ThreadBackend<Implementation> &&
    requires(typename Implementation::Storage& storage, const os::rtos::thread::Config& config, std::size_t bytes) {
        { Implementation::initDynamic(storage, config, bytes) } noexcept -> std::same_as<bool>;
    };
template <class Implementation, std::size_t Bytes>
concept StaticThreadBackend =
    ThreadBackend<Implementation> &&
    requires(
        typename Implementation::Storage& storage,
        typename Implementation::StaticControl& control,
        typename Implementation::template StaticStack<Bytes>& stack, const os::rtos::thread::Config& config,
        std::size_t bytes
    ) {
        { Implementation::initStatic(storage, control, stack, config, bytes) } noexcept -> std::same_as<bool>;
    };
} // namespace os::rtos::interface
