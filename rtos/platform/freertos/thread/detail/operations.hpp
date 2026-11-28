#pragma once

#include "NomadOS/rtos/platform/freertos/thread/detail/storage.hpp"

namespace os::rtos::platform::freertos::thread::detail {
bool initDynamic(Storage& storage, const os::rtos::thread::Config& config, std::size_t stackBytes) noexcept;
bool initStatic(
    Storage& storage, StaticControl& control, layout::StackWord* stack, std::size_t capacityBytes,
    std::size_t stackBytes, const os::rtos::thread::Config& config
) noexcept;
bool start(Storage& storage) noexcept;
bool destroy(Storage& storage) noexcept;
} // namespace os::rtos::platform::freertos::thread::detail
