#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/kernel/types.hpp"
#include "NomadOS/rtos/platform/platform.hpp"

namespace os::rtos::platform::freertos::kernel {
void kernelInitialize() noexcept;
[[noreturn]] void kernelStart(os::rtos::kernel::BootEntry, void*) noexcept;
void releaseStartupThreads() noexcept;
[[noreturn]] void kernelExitCurrentThread() noexcept;
[[noreturn]] void kernelHalt() noexcept;
} // namespace os::rtos::platform::freertos::kernel

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::kernel> {
    static void initialize() noexcept { platform::freertos::kernel::kernelInitialize(); }
    [[noreturn]] static void start(os::rtos::kernel::BootEntry entry, void* argument) noexcept {
        platform::freertos::kernel::kernelStart(entry, argument);
    }
    static void releaseStartupThreads() noexcept {
        platform::freertos::kernel::releaseStartupThreads();
    }
    [[noreturn]] static void exitCurrentThread() noexcept {
        platform::freertos::kernel::kernelExitCurrentThread();
    }
    [[noreturn]] static void halt() noexcept { platform::freertos::kernel::kernelHalt(); }
};
} // namespace os::rtos::interface
