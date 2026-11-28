#pragma once
#include <concepts>
namespace os::rtos::interface {
template<class B> concept CriticalSectionBackend = requires(typename B::Storage& storage) {
    { B::enter(storage) } noexcept -> std::same_as<void>;
    { B::exit(storage) } noexcept -> std::same_as<void>;
};
}
