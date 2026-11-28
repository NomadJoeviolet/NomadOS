#pragma once

#include "NomadOS/rtos/kernel/kernel.hpp"

namespace os::rtos::platform::freertos::kernel::detail {
void kernelInitialize() noexcept;
[[noreturn]] void kernelStart(os::rtos::kernel::BootEntry, void*) noexcept;
[[noreturn]] void kernelExitCurrentThread() noexcept;
[[noreturn]] void kernelHalt() noexcept;
} // namespace os::rtos::platform::freertos::kernel::detail
