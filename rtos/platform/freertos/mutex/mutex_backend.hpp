#pragma once

#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/platform/platform.hpp"

namespace os::rtos::platform::freertos::mutex {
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
} // namespace os::rtos::platform::freertos::mutex

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::mutex> {
    using Storage = platform::freertos::mutex::Storage;
    static bool init(Storage& storage) noexcept { return platform::freertos::mutex::init(storage); }
    static bool destroy(Storage& storage) noexcept { return platform::freertos::mutex::destroy(storage); }
    static void lock(Storage& storage) noexcept { platform::freertos::mutex::lock(storage); }
    static bool try_lock(Storage& storage) noexcept { return platform::freertos::mutex::tryLock(storage); }
    static bool try_lock_for(Storage& storage, Timeout timeout) noexcept {
        return platform::freertos::mutex::tryLockFor(storage, timeout);
    }
    static void unlock(Storage& storage) noexcept { platform::freertos::mutex::unlock(storage); }
};
} // namespace os::rtos::interface
