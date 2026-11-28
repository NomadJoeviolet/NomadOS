#pragma once

#include <cstdint>
#include "NomadOS/rtos/interface/types.hpp"

#include <freertos_layout.hpp>
#include <array>
#include <cstddef>

namespace os::rtos::platform::freertos::message_queue::detail {
struct State {
    alignas(layout::queueAlign) std::byte control[layout::queueBytes]{};
    void* handle{};
};
template<class T, std::size_t Capacity> struct Storage {
    State state{};
    alignas(layout::byteAlignment) std::array<std::byte, sizeof(T) * Capacity> bytes{};
};
bool init(State&, void* bytes, std::size_t capacity, std::size_t itemSize) noexcept;
bool destroy(State&) noexcept;
bool send(State&, const void*, Timeout) noexcept;
bool receive(State&, void*) noexcept;
bool receive(State&, void*, Timeout) noexcept;
bool peek(State&, void*, Timeout) noexcept;
bool sendFromThread(State&, const void*, Timeout) noexcept;
bool receiveFromThread(State&, void*, Timeout) noexcept;
bool peekFromThread(State&, void*, Timeout) noexcept;
bool sendFromISR(State&, const void*) noexcept;
bool receiveFromISR(State&, void*) noexcept;
bool peekFromISR(State&, void*) noexcept;
std::size_t size(const State&) noexcept;
bool reset(State&) noexcept;
}
