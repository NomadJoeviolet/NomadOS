#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "detail/timer.hpp"

namespace os::rtos::interface {
template<> struct Backend<platform::FreeRtos, Resource::timer> {
    using Storage = platform::freertos::timer::detail::Storage;
    static bool init(Storage& storage, timer::Callback callback, void* argument, timer::Mode mode, const char* name) noexcept {
        return platform::freertos::timer::detail::init(storage, callback, argument, mode, name);
    }
    static bool start(Storage& storage, Tick period) noexcept {
        return platform::freertos::timer::detail::start(storage, period);
    }
    static bool stop(Storage& storage) noexcept {
        return platform::freertos::timer::detail::stop(storage);
    }
    static bool startFromThread(Storage& storage, Tick period) noexcept {
        return platform::freertos::timer::detail::startFromThread(storage, period);
    }
    static bool stopFromThread(Storage& storage) noexcept {
        return platform::freertos::timer::detail::stopFromThread(storage);
    }
    static bool startFromISR(Storage& storage, Tick period) noexcept {
        return platform::freertos::timer::detail::startFromISR(storage, period);
    }
    static bool stopFromISR(Storage& storage) noexcept {
        return platform::freertos::timer::detail::stopFromISR(storage);
    }
};
}
