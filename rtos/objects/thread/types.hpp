#pragma once

namespace os::rtos::thread {
using Entry = void (*)(void*) noexcept;
enum class Priority { low, belowNormal, normal, aboveNormal, high, realtime };
struct Config {
    const char* name{};
    Priority priority{Priority::normal};
    Entry entry{};
    void* argument{};
};
} // namespace os::rtos::thread
