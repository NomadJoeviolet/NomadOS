#pragma once

#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/objects/timer/types.hpp"
#include "NomadOS/rtos/platform/platform.hpp"

namespace os::rtos::platform::freertos::timer {
using Callback = os::rtos::timer::Callback;
using Mode = os::rtos::timer::Mode;
struct Storage {
    alignas(layout::timerAlign) std::byte control[layout::timerBytes]{};
    void* handle{};
    Callback callback{};
    void* argument{};
};
bool init(Storage&, Callback callback, void* argument, Mode mode, const char* name) noexcept;
bool start(Storage&, Tick period) noexcept;
bool stop(Storage&) noexcept;
bool startFromThread(Storage&, Tick period) noexcept;
bool stopFromThread(Storage&) noexcept;
bool startFromISR(Storage&, Tick period) noexcept;
bool stopFromISR(Storage&) noexcept;
} // namespace os::rtos::platform::freertos::timer

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::timer> {
    using Storage = platform::freertos::timer::Storage;
    static bool init(Storage& storage, timer::Callback callback, void* argument, timer::Mode mode, const char* name) noexcept {
        return platform::freertos::timer::init(storage, callback, argument, mode, name);
    }
    static bool start(Storage& storage, Tick period) noexcept {
        return platform::freertos::timer::start(storage, period);
    }
    static bool stop(Storage& storage) noexcept {
        return platform::freertos::timer::stop(storage);
    }
    static bool startFromThread(Storage& storage, Tick period) noexcept {
        return platform::freertos::timer::startFromThread(storage, period);
    }
    static bool stopFromThread(Storage& storage) noexcept {
        return platform::freertos::timer::stopFromThread(storage);
    }
    static bool startFromISR(Storage& storage, Tick period) noexcept {
        return platform::freertos::timer::startFromISR(storage, period);
    }
    static bool stopFromISR(Storage& storage) noexcept {
        return platform::freertos::timer::stopFromISR(storage);
    }
};
} // namespace os::rtos::interface
