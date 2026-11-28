#pragma once

#include <cstdint>

#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/types.hpp"

namespace os::rtos::platform::freertos::semaphore::detail {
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
}
