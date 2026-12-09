#pragma once

#include <array>
#include <cstddef>
#include <freertos_layout.hpp>
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/types.hpp"
#include "NomadOS/rtos/platform/platform.hpp"

namespace os::rtos::platform::freertos::message_queue {
struct State {
    alignas(layout::queueAlign) std::byte control[layout::queueBytes]{};
    void* handle{};
};
template <class T, std::size_t Capacity> struct Storage {
    State state{};
    alignas(T) std::array<std::byte, sizeof(T) * Capacity> bytes{};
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
} // namespace os::rtos::platform::freertos::message_queue

namespace os::rtos::interface {
template <> struct Backend<platform::FreeRtos, Resource::messageQueue> {
    template <class T, std::size_t N> using Storage = platform::freertos::message_queue::Storage<T, N>;
    template <class T, std::size_t N> static bool init(Storage<T, N>& storage) noexcept {
        return platform::freertos::message_queue::init(storage.state, storage.bytes.data(), N, sizeof(T));
    }
    template <class T, std::size_t N> static bool destroy(Storage<T, N>& storage) noexcept {
        return platform::freertos::message_queue::destroy(storage.state);
    }
    template <class T, std::size_t N>
    static bool send(Storage<T, N>& storage, const T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::send(storage.state, &value, timeout);
    }
    template <class T, std::size_t N> static bool receive(Storage<T, N>& storage, T& value) noexcept {
        return platform::freertos::message_queue::receive(storage.state, &value);
    }
    template <class T, std::size_t N>
    static bool receive(Storage<T, N>& storage, T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::receive(storage.state, &value, timeout);
    }
    template <class T, std::size_t N>
    static bool peek(Storage<T, N>& storage, T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::peek(storage.state, &value, timeout);
    }
    template <class T, std::size_t N>
    static bool sendFromThread(Storage<T, N>& storage, const T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::sendFromThread(storage.state, &value, timeout);
    }
    template <class T, std::size_t N>
    static bool receiveFromThread(Storage<T, N>& storage, T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::receiveFromThread(storage.state, &value, timeout);
    }
    template <class T, std::size_t N>
    static bool peekFromThread(Storage<T, N>& storage, T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::peekFromThread(storage.state, &value, timeout);
    }
    template <class T, std::size_t N> static bool sendFromISR(Storage<T, N>& storage, const T& value) noexcept {
        return platform::freertos::message_queue::sendFromISR(storage.state, &value);
    }
    template <class T, std::size_t N> static bool receiveFromISR(Storage<T, N>& storage, T& value) noexcept {
        return platform::freertos::message_queue::receiveFromISR(storage.state, &value);
    }
    template <class T, std::size_t N> static bool peekFromISR(Storage<T, N>& storage, T& value) noexcept {
        return platform::freertos::message_queue::peekFromISR(storage.state, &value);
    }
    template <class T, std::size_t N> static std::size_t size(const Storage<T, N>& storage) noexcept {
        return platform::freertos::message_queue::size(storage.state);
    }
    template <class T, std::size_t N> static bool reset(Storage<T, N>& storage) noexcept {
        return platform::freertos::message_queue::reset(storage.state);
    }
};
} // namespace os::rtos::interface
