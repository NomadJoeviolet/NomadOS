#pragma once

#include "NomadOS/rtos/objects/thread/types.hpp"
#include "NomadOS/rtos/platform/freertos/thread/detail/stack_size.hpp"
#include <cstddef>

namespace os::rtos::platform::freertos::thread::detail {
struct StaticControl {
    alignas(layout::taskAlign) std::byte bytes[layout::taskBytes]{};
};

struct Storage {
    os::rtos::thread::Config config{};
    std::size_t stackBytes{};
    layout::StackWord* stack{};
    StaticControl* control{};
    void* handle{};
};

template <std::size_t Bytes> struct StaticStack {
    static_assert(isValidStackSize(Bytes), "Invalid thread stack size");
    alignas(layout::stackAlignment) layout::StackWord values[Bytes / sizeof(layout::StackWord)]{};
};
} // namespace os::rtos::platform::freertos::thread::detail
