#pragma once

#include <cstdint>

#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/objects/timer/types.hpp"

namespace os::rtos::platform::freertos::timer::detail {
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
}
