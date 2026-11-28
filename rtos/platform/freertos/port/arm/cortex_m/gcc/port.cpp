#include "BSP/interface/core/cpu.hpp"
#include "FreeRTOS.h"

// 核对编译器实际指令集与浮点配置是否与所选 FreeRTOS 端口一致；芯片 CMSIS 元数据由 BSP 自行核对。
#if !defined(__GNUC__)
#error "Selected FreeRTOS Cortex-M port requires GNU-compatible compiler"
#endif
#if !defined(__ARM_ARCH_6M__) && !defined(__ARM_ARCH_7M__) && !defined(__ARM_ARCH_7EM__) && \
    !defined(__ARM_ARCH_8M_BASE__) && !defined(__ARM_ARCH_8M_MAIN__)
#error "Selected FreeRTOS port requires an ARM Cortex-M target architecture"
#endif
#if configENABLE_FPU == 1
#if !defined(__ARM_FP)
#error "FreeRTOS FPU context saving is enabled, but compiler FPU generation is disabled"
#endif
#else
#if defined(__ARM_FP)
#error "Compiler FPU generation is enabled, but FreeRTOS FPU context saving is disabled"
#endif
#endif
static_assert(NOMADOS_RTOS_CPU_CORES == 1, "This port requires single-core reclamation");

extern "C" std::uint32_t nomadosRtosCpuClockHz(void) { return bsp::Cpu::clockHz(); }

namespace os::rtos::platform::freertos::common {
bool interruptsMasked() noexcept {
    return bsp::Cpu::interruptsMasked();
}
} // namespace os::rtos::platform::freertos::common
