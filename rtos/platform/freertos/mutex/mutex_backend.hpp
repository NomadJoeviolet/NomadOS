#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "detail/mutex.hpp"

namespace os::rtos::interface {
template<> struct Backend<platform::FreeRtos, Resource::mutex> {
    using Storage = platform::freertos::mutex::detail::Storage;
    static bool init(Storage& storage) noexcept {
        return platform::freertos::mutex::detail::init(storage);
    }
    static bool destroy(Storage& storage) noexcept {
        return platform::freertos::mutex::detail::destroy(storage);
    }
    static void lock(Storage& storage) noexcept {
        return platform::freertos::mutex::detail::lock(storage);
    }
    static bool try_lock(Storage& storage) noexcept {
        return platform::freertos::mutex::detail::tryLock(storage);
    }
    static bool try_lock_for(Storage& storage, Timeout timeout) noexcept {
        return platform::freertos::mutex::detail::tryLockFor(storage, timeout);
    }
    static void unlock(Storage& storage) noexcept {
        return platform::freertos::mutex::detail::unlock(storage);
    }
};
}
