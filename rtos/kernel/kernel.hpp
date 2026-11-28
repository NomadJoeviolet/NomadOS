#pragma once

namespace os::rtos::kernel {
using BootEntry = void (*)(void*);
}

namespace os::rtos {
// Internal startup orchestration; applications use resources and os::delay/yield.
class Kernel final {
  public:
    static void initialize() noexcept;
    [[noreturn]] static void start(kernel::BootEntry, void*) noexcept;
    static void releaseStartupThreads() noexcept;
    [[noreturn]] static void exitCurrentThread() noexcept;
    [[noreturn]] static void halt() noexcept;
};
} // namespace os::rtos
