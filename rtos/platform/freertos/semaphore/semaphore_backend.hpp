#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "detail/semaphore.hpp"

namespace os::rtos::interface {
template<> struct Backend<platform::FreeRtos, Resource::semaphore> {
    using Storage = platform::freertos::semaphore::detail::Storage;
    static bool init(Storage& storage, std::uint32_t maxCount, std::uint32_t initialCount) noexcept {
        return platform::freertos::semaphore::detail::init(storage, maxCount, initialCount);
    }
    static bool acquire(Storage& storage) noexcept {
        return platform::freertos::semaphore::detail::acquire(storage);
    }
    static bool acquire(Storage& storage, Timeout timeout) noexcept {
        return platform::freertos::semaphore::detail::acquire(storage, timeout);
    }
    static bool acquireFromThread(Storage& storage, Timeout timeout) noexcept {
        return platform::freertos::semaphore::detail::acquireFromThread(storage, timeout);
    }
    static bool acquireFromISR(Storage& storage) noexcept {
        return platform::freertos::semaphore::detail::acquireFromISR(storage);
    }
    static bool release(Storage& storage) noexcept {
        return platform::freertos::semaphore::detail::release(storage);
    }
    static bool releaseFromThread(Storage& storage) noexcept {
        return platform::freertos::semaphore::detail::releaseFromThread(storage);
    }
    static bool releaseFromISR(Storage& storage) noexcept {
        return platform::freertos::semaphore::detail::releaseFromISR(storage);
    }
    static std::uint32_t count(const Storage& storage) noexcept {
        return platform::freertos::semaphore::detail::count(storage);
    }
};
}
