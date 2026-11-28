#pragma once
namespace os::rtos::timer {
enum class Mode { once, periodic };
using Callback = void (*)(void*) noexcept;
}
