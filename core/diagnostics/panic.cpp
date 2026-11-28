#include "NomadOS/core/diagnostics/panic.hpp"
#include "NomadOS/core/compiler.hpp"
#include "NomadOS/rtos/kernel/kernel.hpp"

namespace os {

NOMADOS_WEAK [[noreturn]] void panic(const char* reason) noexcept {
    (void)reason;
    rtos::Kernel::halt();
}

} // namespace os
