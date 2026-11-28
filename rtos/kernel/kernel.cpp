#include "NomadOS/rtos/kernel/kernel.hpp"
#include "NomadOS/rtos/interface/kernel/backend_concept.hpp"
#include <rtos_platform.hpp>
#include <kernel/kernel_backend.hpp>

namespace os::rtos {
using Implementation = interface::Backend<platform::Active, interface::Resource::kernel>;
static_assert(interface::KernelBackend<Implementation>);
void Kernel::initialize() noexcept {
    Implementation::initialize();
}

[[noreturn]] void Kernel::start(kernel::BootEntry entry, void* argument) noexcept {
    Implementation::start(entry, argument);
}

void Kernel::releaseStartupThreads() noexcept {
    Implementation::releaseStartupThreads();
}

[[noreturn]] void Kernel::exitCurrentThread() noexcept {
    Implementation::exitCurrentThread();
}

[[noreturn]] void Kernel::halt() noexcept {
    Implementation::halt();
}
} // namespace os::rtos
