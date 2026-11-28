#pragma once

#include <concepts>
#include "NomadOS/rtos/kernel/kernel.hpp"

namespace os::rtos::interface {
template<class B>
concept KernelBackend = requires(kernel::BootEntry entry, void* argument) {
    { B::initialize() } noexcept -> std::same_as<void>;
    { B::start(entry, argument) } noexcept -> std::same_as<void>;
    { B::releaseStartupThreads() } noexcept -> std::same_as<void>;
    { B::exitCurrentThread() } noexcept -> std::same_as<void>;
    { B::halt() } noexcept -> std::same_as<void>;
};
} // namespace os::rtos::interface
