#include "NomadOS/rtos/platform/freertos/kernel/kernel_backend.hpp"
#include "NomadOS/rtos/platform/freertos/kernel/startup_registry.hpp"
#include "NomadOS/core/diagnostics/panic.hpp"
#include "NomadOS/config.hpp"
#include "BSP/interface/core/cpu.hpp"
#if BSP_HAL_TIMEBASE_SYSTICK
#include "BSP/interface/core/startup.hpp"
#endif

#if NOMADOS_RTOS_DYNAMIC_THREADS
static_assert(configTOTAL_HEAP_SIZE >= 2048, "NOMADOS_RTOS_HEAP_BYTES must be at least 2048 bytes");
#endif

extern "C" void nomadosRtosAssert(const char* file, int line) {
    (void)file;
    (void)line;
    taskDISABLE_INTERRUPTS();
    for (;;) {}
}

namespace os::rtos::platform::freertos::kernel {
namespace {
alignas(8) StackType_t bootStack[NOMADOS_STARTUP_STACK_BYTES / sizeof(StackType_t)]{};
StaticTask_t bootControl{};
static_assert(NOMADOS_STARTUP_STACK_BYTES % 8 == 0);
static_assert(NOMADOS_STARTUP_STACK_BYTES / sizeof(StackType_t) >= configMINIMAL_STACK_SIZE);
static_assert(configMAX_PRIORITIES == 16);
} // namespace

// 仅由 os::start 在复位上下文调用一次；入口与调用时机由 core 保证。
[[noreturn]] void kernelStart(void (*entry)(void*), void* argument) noexcept {
    const auto bootstrap = xTaskCreateStatic(
        entry, "startup", static_cast<configSTACK_DEPTH_TYPE>(sizeof(bootStack) / sizeof(StackType_t)),
        argument, configMAX_PRIORITIES - 1, bootStack, &bootControl
    );
    if (bootstrap == nullptr)
        os::panic("Startup task creation failed");
    beginStartup(bootstrap);
#if BSP_HAL_TIMEBASE_SYSTICK
    BSP_PrepareHalSysTickForScheduler();
#endif
    vTaskStartScheduler();
    os::panic("Kernel start returned");
}

[[noreturn]] void kernelExitCurrentThread() noexcept {
    vTaskDelete(nullptr);
    kernelHalt();
}

void kernelInitialize() noexcept {
    if (!bsp::Cpu::initializeHighResolutionCounter())
        os::panic("High resolution counter unavailable");
}

[[noreturn]] void kernelHalt() noexcept {
    bsp::Cpu::halt();
}
} // namespace os::rtos::platform::freertos::kernel
