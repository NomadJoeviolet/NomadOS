#pragma once

namespace os::rtos::thread {
using Entry = void (*)(void*) noexcept;
// 基础档位按优先级递增排列；枚举值由后端转换，不直接作为内核优先级。
enum class Priority {
    low,
    belowNormal,
    normal,
    aboveNormal,
    belowHigh,
    high,
    aboveHigh,
    realtime,

    // 功能标签与基础档位等价，可直接用于 Config::priority。
    REALTIME = realtime,
    COMM = aboveHigh,
    CONTROL = high,
    PLANNING = aboveNormal,
    LOG = belowNormal,
    BACKGROUND = low,
};
struct Config {
    const char* name{};
    Priority priority{Priority::normal};
    Entry entry{};
    void* argument{};
};
} // namespace os::rtos::thread
