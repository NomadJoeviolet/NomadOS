#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "NomadOS/rtos/platform/freertos/thread/detail/operations.hpp"

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::thread> {
    using Storage = platform::freertos::thread::detail::Storage;
    using StaticControl = platform::freertos::thread::detail::StaticControl;
    template <std::size_t Bytes> using StaticStack = platform::freertos::thread::detail::StaticStack<Bytes>;
    static constexpr bool isValidStackSize(std::size_t bytes) noexcept {
        return platform::freertos::thread::detail::isValidStackSize(bytes);
    }
    static bool initDynamic(Storage& storage, const os::rtos::thread::Config& config, std::size_t bytes) noexcept {
        return platform::freertos::thread::detail::initDynamic(storage, config, bytes);
    }
    template <std::size_t Capacity>
    static bool initStatic(
        Storage& storage, StaticControl& control, StaticStack<Capacity>& stack,
        const os::rtos::thread::Config& config, std::size_t stackBytes
    ) noexcept {
        return platform::freertos::thread::detail::initStatic(
            storage, control, stack.values, Capacity, stackBytes, config
        );
    }
    static bool start(Storage& storage) noexcept {
        return platform::freertos::thread::detail::start(storage);
    }
    static bool destroy(Storage& storage) noexcept {
        return platform::freertos::thread::detail::destroy(storage);
    }
};
} // namespace os::rtos::interface
