#pragma once

#include <cstdint>
#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/platform/platform.hpp"

namespace os::rtos::platform::freertos::semaphore {
struct Storage {
    alignas(layout::semaphoreAlign) std::byte control[layout::semaphoreBytes]{};
    void* handle{};
};
bool init(Storage&, std::uint32_t maxCount, std::uint32_t initialCount) noexcept;
bool acquire(Storage&) noexcept;
bool acquire(Storage&, Timeout timeout) noexcept;
bool acquireFromThread(Storage&, Timeout timeout) noexcept;
bool acquireFromISR(Storage&) noexcept;
bool release(Storage&) noexcept;
bool releaseFromThread(Storage&) noexcept;
bool releaseFromISR(Storage&) noexcept;
std::uint32_t count(const Storage&) noexcept;
} // namespace os::rtos::platform::freertos::semaphore

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::semaphore> {
    using Storage = platform::freertos::semaphore::Storage;
    static bool init(Storage& storage, std::uint32_t maxCount, std::uint32_t initialCount) noexcept {
        return platform::freertos::semaphore::init(storage, maxCount, initialCount);
    }
    static bool acquire(Storage& storage) noexcept {
        return platform::freertos::semaphore::acquire(storage);
    }
    static bool acquire(Storage& storage, Timeout timeout) noexcept {
        return platform::freertos::semaphore::acquire(storage, timeout);
    }
    static bool acquireFromThread(Storage& storage, Timeout timeout) noexcept {
        return platform::freertos::semaphore::acquireFromThread(storage, timeout);
    }
    static bool acquireFromISR(Storage& storage) noexcept {
        return platform::freertos::semaphore::acquireFromISR(storage);
    }
    static bool release(Storage& storage) noexcept {
        return platform::freertos::semaphore::release(storage);
    }
    static bool releaseFromThread(Storage& storage) noexcept {
        return platform::freertos::semaphore::releaseFromThread(storage);
    }
    static bool releaseFromISR(Storage& storage) noexcept {
        return platform::freertos::semaphore::releaseFromISR(storage);
    }
    static std::uint32_t count(const Storage& storage) noexcept {
        return platform::freertos::semaphore::count(storage);
    }
};
} // namespace os::rtos::interface
