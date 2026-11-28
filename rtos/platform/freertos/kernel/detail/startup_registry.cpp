#include "NomadOS/rtos/platform/freertos/kernel/detail/startup_registry.hpp"
#include "NomadOS/config.hpp"
#include <cstddef>

namespace os::rtos::platform::freertos::kernel::detail {
namespace {
TaskHandle_t pending[NOMADOS_STARTUP_MAX_THREADS]{};
std::size_t count{};
bool collecting{};
TaskHandle_t bootstrap{};
static_assert(NOMADOS_STARTUP_MAX_THREADS > 0);
} // namespace
void beginStartup(TaskHandle_t creator) noexcept {
    bootstrap = creator;
    collecting = true;
}

bool admitWorker() noexcept {
    return !collecting || (xTaskGetCurrentTaskHandle() == bootstrap && count < NOMADOS_STARTUP_MAX_THREADS);
}

void registerWorker(TaskHandle_t handle) noexcept {
    if (!collecting)
        return;
    // Bootstrap priority 55 prevents execution before suspension and publication.
    vTaskSuspend(handle);
    pending[count++] = handle;
}

bool unregisterWorker(TaskHandle_t handle) noexcept {
    for (std::size_t index = 0; index < count; ++index) {
        if (pending[index] != handle)
            continue;
        for (std::size_t next = index + 1; next < count; ++next)
            pending[next - 1] = pending[next];
        pending[--count] = nullptr;
        return true;
    }
    return false;
}

void releaseStartupThreads() noexcept {
    collecting = false;
    for (std::size_t index = 0; index < count; ++index)
        vTaskResume(pending[index]);
    count = 0;
}
} // namespace os::rtos::platform::freertos::kernel::detail
