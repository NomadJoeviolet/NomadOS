#include "FreeRTOS.h"
#include "task.h"
#include "NomadOS/rtos/platform/freertos/thread/thread_backend.hpp"
#include "NomadOS/rtos/platform/freertos/kernel/startup_registry.hpp"
#include "NomadOS/rtos/platform/freertos/common/execution_context.hpp"
#include "NomadOS/config.hpp"
#include <limits>

namespace os::rtos::platform::freertos::thread {
static_assert(sizeof(StaticTask_t) == layout::taskBytes && alignof(StaticTask_t) <= layout::taskAlign);
static_assert(sizeof(TaskHandle_t) == sizeof(void*) && alignof(TaskHandle_t) <= alignof(void*));
static_assert(sizeof(StackType_t) == sizeof(layout::StackWord));
static_assert(alignof(StackType_t) == alignof(layout::StackWord));
static_assert(portBYTE_ALIGNMENT == layout::byteAlignment);
static_assert(portBYTE_ALIGNMENT == layout::stackAlignment);
static_assert(configMINIMAL_STACK_SIZE == layout::minimalStackDepth);
static_assert(std::numeric_limits<configSTACK_DEPTH_TYPE>::max() == layout::maxStackDepth);

namespace {
int priorityValue(os::rtos::thread::Priority priority) noexcept {
    switch (priority) {
    case os::rtos::thread::Priority::low:
        return 2;
    case os::rtos::thread::Priority::belowNormal:
        return 3;
    case os::rtos::thread::Priority::normal:
        return 4;
    case os::rtos::thread::Priority::aboveNormal:
        return 5;
    case os::rtos::thread::Priority::belowHigh:
        return 6;
    case os::rtos::thread::Priority::high:
        return 7;
    case os::rtos::thread::Priority::aboveHigh:
        return 8;
    case os::rtos::thread::Priority::realtime:
        return 9;
    }
    return -1;
}

void taskEntry(void* argument) noexcept {
    const auto config = static_cast<Storage*>(argument)->config;
    config.entry(config.argument);
    for (;;)
        vTaskSuspend(nullptr);
}

bool configure(Storage& storage, const os::rtos::thread::Config& config, std::size_t bytes,
               layout::StackWord* stack, StaticControl* control) noexcept {
    if (storage.handle)
        return false;
    if (!config.entry || priorityValue(config.priority) < 0 || !isValidStackSize(bytes))
        return false;
    storage = {config, bytes, stack, control, nullptr};
    return true;
}
} // namespace

bool initStatic(Storage& storage, StaticControl& control, layout::StackWord* stack,
                std::size_t stackBytes, const os::rtos::thread::Config& config) noexcept {
    return stack && configure(storage, config, stackBytes, stack, &control);
}

bool initDynamic(Storage& storage, const os::rtos::thread::Config& config, std::size_t stackBytes) noexcept {
    return NOMADOS_RTOS_DYNAMIC_THREADS && configure(storage, config, stackBytes, nullptr, nullptr);
}

bool start(Storage& storage) noexcept {
    if (!storage.config.entry || !common::inRunningTask())
        return false;
    if (storage.handle)
        return true;

    // Suspend the scheduler so startup registration and handle publication
    // complete atomically before any newly created higher-priority task runs.
    vTaskSuspendAll();
    if (kernel::admitWorker()) {
        const auto name = storage.config.name ? storage.config.name : "thread";
        const auto depth = static_cast<configSTACK_DEPTH_TYPE>(storage.stackBytes / sizeof(StackType_t));
        const auto priority = static_cast<UBaseType_t>(priorityValue(storage.config.priority));
        if (storage.control) {
            storage.handle = xTaskCreateStatic(
                taskEntry, name, depth, &storage, priority,
                reinterpret_cast<StackType_t*>(storage.stack),
                reinterpret_cast<StaticTask_t*>(storage.control->bytes)
            );
        }
#if NOMADOS_RTOS_DYNAMIC_THREADS
        else {
            TaskHandle_t created{};
            if (xTaskCreate(taskEntry, name, depth, &storage, priority, &created) == pdPASS)
                storage.handle = created;
        }
#endif
        if (storage.handle)
            kernel::registerWorker(static_cast<TaskHandle_t>(storage.handle));
    }
    const bool created = storage.handle != nullptr;
    (void)xTaskResumeAll();
    return created;
}

bool destroy(Storage& storage) noexcept {
    if (!storage.handle) {
        storage = {};
        return true;
    }
    if (!common::inRunningTask() || storage.handle == xTaskGetCurrentTaskHandle())
        return false;

    vTaskSuspendAll();
    const auto handle = static_cast<TaskHandle_t>(storage.handle);
    storage.handle = nullptr;
    kernel::unregisterWorker(handle);
    vTaskDelete(handle);
    storage = {};
    (void)xTaskResumeAll();
    return true;
}
} // namespace os::rtos::platform::freertos::thread
