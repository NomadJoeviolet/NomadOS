#pragma once

#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/platform/platform.hpp"
#include "detail/message_queue.hpp"

namespace os::rtos::interface {
template<> struct Backend<platform::FreeRtos, Resource::messageQueue> {
    template<class T, std::size_t N> using Storage = platform::freertos::message_queue::detail::Storage<T,N>;
    template<class T, std::size_t N>
    static bool init(Storage<T,N>& storage) noexcept {
        return platform::freertos::message_queue::detail::init(storage.state, storage.bytes.data(), N, sizeof(T));
    }
    template<class T, std::size_t N>
    static bool destroy(Storage<T,N>& storage) noexcept {
        return platform::freertos::message_queue::detail::destroy(storage.state);
    }
    template<class T, std::size_t N>
    static bool send(Storage<T,N>& storage, const T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::detail::send(storage.state, &value, timeout);
    }
    template<class T, std::size_t N>
    static bool receive(Storage<T,N>& storage, T& value) noexcept {
        return platform::freertos::message_queue::detail::receive(storage.state, &value);
    }
    template<class T, std::size_t N>
    static bool receive(Storage<T,N>& storage, T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::detail::receive(storage.state, &value, timeout);
    }
    template<class T, std::size_t N>
    static bool peek(Storage<T,N>& storage, T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::detail::peek(storage.state, &value, timeout);
    }
    template<class T, std::size_t N>
    static bool sendFromThread(Storage<T,N>& storage, const T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::detail::sendFromThread(storage.state, &value, timeout);
    }
    template<class T, std::size_t N>
    static bool receiveFromThread(Storage<T,N>& storage, T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::detail::receiveFromThread(storage.state, &value, timeout);
    }
    template<class T, std::size_t N>
    static bool peekFromThread(Storage<T,N>& storage, T& value, Timeout timeout) noexcept {
        return platform::freertos::message_queue::detail::peekFromThread(storage.state, &value, timeout);
    }
    template<class T, std::size_t N>
    static bool sendFromISR(Storage<T,N>& storage, const T& value) noexcept {
        return platform::freertos::message_queue::detail::sendFromISR(storage.state, &value);
    }
    template<class T, std::size_t N>
    static bool receiveFromISR(Storage<T,N>& storage, T& value) noexcept {
        return platform::freertos::message_queue::detail::receiveFromISR(storage.state, &value);
    }
    template<class T, std::size_t N>
    static bool peekFromISR(Storage<T,N>& storage, T& value) noexcept {
        return platform::freertos::message_queue::detail::peekFromISR(storage.state, &value);
    }
    template<class T, std::size_t N>
    static std::size_t size(const Storage<T,N>& storage) noexcept {
        return platform::freertos::message_queue::detail::size(storage.state);
    }
    template<class T, std::size_t N>
    static bool reset(Storage<T,N>& storage) noexcept {
        return platform::freertos::message_queue::detail::reset(storage.state);
    }
};
}
