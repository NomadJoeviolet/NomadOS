#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include "NomadOS/rtos/interface/types.hpp"

namespace os::rtos::platform::freertos::layout {
// FreeRTOS V11.3.3 Cortex-M 全系列（CM0 / CM3 / CM4F / CM23_NTZ / CM33_NTZ，configENABLE_MPU=0）。
inline constexpr std::uint32_t tickRateHz = 1000U;
inline constexpr Tick maxPeriod = std::numeric_limits<std::uint32_t>::max();
inline constexpr Tick maxFiniteWait = maxPeriod - 1U;

inline constexpr std::size_t byteAlignment = 8;
inline constexpr std::size_t semaphoreBytes = 80;
inline constexpr std::size_t semaphoreAlign = 4;
inline constexpr std::size_t queueBytes = 80;
inline constexpr std::size_t queueAlign = 4;
inline constexpr std::size_t eventGroupBytes = NOMADOS_RTOS_DYNAMIC_THREADS ? 32 : 28;
inline constexpr std::size_t eventGroupAlign = 4;
inline constexpr std::size_t timerBytes = 44;
inline constexpr std::size_t timerAlign = 4;
inline constexpr std::size_t taskBytes = NOMADOS_RTOS_DYNAMIC_THREADS ? 96 : 92;
inline constexpr std::size_t taskAlign = 4;

using StackWord = std::uint32_t;
inline constexpr std::size_t stackAlignment = 8;
inline constexpr std::size_t minimalStackDepth = 128;
inline constexpr std::size_t maxStackDepth = std::numeric_limits<std::uint32_t>::max();
using CriticalMask = std::uint32_t;
} // namespace os::rtos::platform::freertos::layout
