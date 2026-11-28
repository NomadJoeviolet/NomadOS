#pragma once

#include "FreeRTOS.h"
#include "task.h"

namespace os::rtos::platform::freertos::kernel::detail {
void beginStartup(TaskHandle_t) noexcept;
bool admitWorker() noexcept;
void registerWorker(TaskHandle_t) noexcept;
bool unregisterWorker(TaskHandle_t) noexcept;
void releaseStartupThreads() noexcept;
} // namespace os::rtos::platform::freertos::kernel::detail
