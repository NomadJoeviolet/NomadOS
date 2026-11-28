#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "NomadOS/rtos/platform/freertos/kernel/detail/scheduler.hpp"
#include "NomadOS/rtos/platform/freertos/kernel/detail/startup_registry.hpp"

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::kernel> {
    static void initialize() noexcept { platform::freertos::kernel::detail::kernelInitialize(); }
    [[noreturn]] static void start(os::rtos::kernel::BootEntry entry, void* argument) noexcept {
        platform::freertos::kernel::detail::kernelStart(entry, argument);
    }
    static void releaseStartupThreads() noexcept {
        platform::freertos::kernel::detail::releaseStartupThreads();
    }
    [[noreturn]] static void exitCurrentThread() noexcept {
        platform::freertos::kernel::detail::kernelExitCurrentThread();
    }
    [[noreturn]] static void halt() noexcept { platform::freertos::kernel::detail::kernelHalt(); }
};
} // namespace os::rtos::interface
