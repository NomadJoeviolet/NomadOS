#pragma once

#include <freertos_layout.hpp>
#include <cstddef>

namespace os::rtos::platform::freertos::thread::detail {
constexpr bool isValidStackSize(std::size_t bytes) noexcept {
    return bytes > 0 && bytes % layout::stackAlignment == 0 && bytes % sizeof(layout::StackWord) == 0 &&
           bytes / sizeof(layout::StackWord) >= layout::minimalStackDepth &&
           bytes / sizeof(layout::StackWord) <= layout::maxStackDepth;
}
} // namespace os::rtos::platform::freertos::thread::detail
