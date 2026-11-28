#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "NomadOS/rtos/platform/freertos/common/critical_guard.hpp"

namespace os::rtos::interface {
template<> struct Backend<platform::FreeRtos, Resource::criticalSection> {
    using Storage = platform::freertos::common::CriticalState;
    static void enter(Storage& storage) noexcept { platform::freertos::common::enterCritical(storage); }
    static void exit(Storage& storage) noexcept { platform::freertos::common::exitCritical(storage); }
};
}
