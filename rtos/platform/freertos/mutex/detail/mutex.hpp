#pragma once

#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/types.hpp"

namespace os::rtos::platform::freertos::mutex::detail {
struct Storage {
    alignas(layout::semaphoreAlign) std::byte control[layout::semaphoreBytes]{};
    void* handle{};
};
bool init(Storage&) noexcept;
bool destroy(Storage&) noexcept;
void lock(Storage&) noexcept;
bool tryLock(Storage&) noexcept;
bool tryLockFor(Storage&, Timeout timeout) noexcept;
void unlock(Storage&) noexcept;
}
