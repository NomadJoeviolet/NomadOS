#pragma once

#include "NomadOS/rtos/kernel/types.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/kernel/backend_concept.hpp"
#include <rtos_platform.hpp>
#include <kernel/kernel_backend.hpp>

namespace os::rtos {
// Internal startup orchestration; applications use resources and os::delay/yield.
class Kernel final {
    using Implementation = interface::Backend<platform::Active, interface::Resource::kernel>;
    static_assert(interface::KernelBackend<Implementation>);

  public:
    static void initialize() noexcept { Implementation::initialize(); }
    [[noreturn]] static void start(kernel::BootEntry entry, void* argument) noexcept {
        Implementation::start(entry, argument);
    }
    static void releaseStartupThreads() noexcept { Implementation::releaseStartupThreads(); }
    [[noreturn]] static void exitCurrentThread() noexcept { Implementation::exitCurrentThread(); }
    [[noreturn]] static void halt() noexcept { Implementation::halt(); }
};
} // namespace os::rtos
