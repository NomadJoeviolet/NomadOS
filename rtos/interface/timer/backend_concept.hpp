#pragma once
#include "NomadOS/rtos/objects/timer/types.hpp"
#include "NomadOS/rtos/interface/types.hpp"
#include <concepts>
namespace os::rtos::interface {
template<class B> concept TimerBackend = requires(typename B::Storage& storage, timer::Callback callback, void* argument, timer::Mode mode, const char* name, Tick period) {
    { B::init(storage, callback, argument, mode, name) } noexcept -> std::same_as<bool>;
    { B::start(storage, period) } noexcept -> std::same_as<bool>;
    { B::stop(storage) } noexcept -> std::same_as<bool>;
    { B::startFromThread(storage, period) } noexcept -> std::same_as<bool>;
    { B::stopFromThread(storage) } noexcept -> std::same_as<bool>;
    { B::startFromISR(storage, period) } noexcept -> std::same_as<bool>;
    { B::stopFromISR(storage) } noexcept -> std::same_as<bool>;
};
}
