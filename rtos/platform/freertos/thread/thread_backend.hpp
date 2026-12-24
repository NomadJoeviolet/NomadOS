#pragma once

#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/objects/thread/types.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include <cstddef>

namespace os::rtos::platform::freertos::thread {
constexpr bool isValidStackSize(std::size_t bytes) noexcept {
    return bytes > 0 && bytes % layout::stackAlignment == 0 && bytes % sizeof(layout::StackWord) == 0 &&
           bytes / sizeof(layout::StackWord) >= layout::minimalStackDepth &&
           bytes / sizeof(layout::StackWord) <= layout::maxStackDepth;
}

struct StaticControl {
    alignas(layout::taskAlign) std::byte bytes[layout::taskBytes]{};
};

struct Storage {
    // Zero-initialize placeholder priority so uninitialized StaticThread stays in .bss.
    os::rtos::thread::Config config{
        .name = nullptr,
        .priority = os::rtos::thread::Priority{},
        .entry = nullptr,
        .argument = nullptr,
    };
    std::size_t stackBytes{};
    layout::StackWord* stack{};
    StaticControl* control{};
    void* handle{};
};

template <std::size_t Bytes> struct StaticStack {
    static_assert(isValidStackSize(Bytes), "Invalid thread stack size");
    alignas(layout::stackAlignment) layout::StackWord values[Bytes / sizeof(layout::StackWord)]{};
};

bool initDynamic(Storage& storage, const os::rtos::thread::Config& config, std::size_t stackBytes) noexcept;
bool initStatic(
    Storage& storage, StaticControl& control, layout::StackWord* stack,
    std::size_t stackBytes, const os::rtos::thread::Config& config
) noexcept;
bool start(Storage& storage) noexcept;
bool destroy(Storage& storage) noexcept;
} // namespace os::rtos::platform::freertos::thread

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::thread> {
    using Storage = platform::freertos::thread::Storage;
    using StaticControl = platform::freertos::thread::StaticControl;
    template <std::size_t Bytes> using StaticStack = platform::freertos::thread::StaticStack<Bytes>;
    static constexpr bool isValidStackSize(std::size_t bytes) noexcept {
        return platform::freertos::thread::isValidStackSize(bytes);
    }
    static bool initDynamic(Storage& storage, const os::rtos::thread::Config& config, std::size_t bytes) noexcept {
        return platform::freertos::thread::initDynamic(storage, config, bytes);
    }
    template <std::size_t Bytes>
    static bool initStatic(
        Storage& storage, StaticControl& control, StaticStack<Bytes>& stack,
        const os::rtos::thread::Config& config
    ) noexcept {
        return platform::freertos::thread::initStatic(storage, control, stack.values, Bytes, config);
    }
    static bool start(Storage& storage) noexcept {
        return platform::freertos::thread::start(storage);
    }
    static bool destroy(Storage& storage) noexcept {
        return platform::freertos::thread::destroy(storage);
    }
};
} // namespace os::rtos::interface
