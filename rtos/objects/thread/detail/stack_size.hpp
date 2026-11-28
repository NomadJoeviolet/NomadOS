#pragma once

#include <cstddef>
#include <span>

namespace os::rtos::detail::thread {
template <std::size_t Bytes> struct StackSize {
    constexpr std::size_t bytes() const noexcept { return Bytes; }
};

template <> struct StackSize<std::dynamic_extent> {
    explicit constexpr StackSize(std::size_t bytes) noexcept : bytes_(bytes) {}
    constexpr std::size_t bytes() const noexcept { return bytes_; }

  private:
    const std::size_t bytes_;
};
} // namespace os::rtos::detail::thread
