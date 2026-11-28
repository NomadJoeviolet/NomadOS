#pragma once

#include <cstdint>

namespace os::rtos::interface {

enum class Resource : std::uint8_t {
    thread, threadAction, mutex, messageQueue, semaphore, eventGroup,
    timer, criticalSection, clock, kernel
};

// Specializations bind one selected RTOS to one resource contract.
template<class Platform, Resource Kind>
struct Backend;

} // namespace os::rtos::interface
