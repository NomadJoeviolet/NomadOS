#pragma once

#include "NomadOS/config.hpp"
#include "NomadOS/rtos/objects/thread/detail/stack_size.hpp"
#include "NomadOS/rtos/objects/thread/types.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/thread/backend_concept.hpp"
#include "NomadOS/core/diagnostics/panic.hpp"
#include <rtos_platform.hpp>
#include <thread/thread_backend.hpp>

namespace os::rtos {
// Serialize lifecycle calls and withdraw task/ISR borrowers before destroy.
// Config name and argument remain borrowed until destroy succeeds.
template <std::size_t StackBytes = std::dynamic_extent> class StaticThread final {
    using Implementation = interface::Backend<platform::Active, interface::Resource::thread>;
    static constexpr std::size_t capacityBytes_ =
        StackBytes == std::dynamic_extent ? NOMADOS_RTOS_STATIC_STACK_CAPACITY_BYTES : StackBytes;
    static_assert(interface::StaticThreadBackend<Implementation, capacityBytes_>);
    static_assert(
        StackBytes == std::dynamic_extent || Implementation::isValidStackSize(StackBytes),
        "Invalid thread stack size"
    );
    [[no_unique_address]] detail::thread::StackSize<StackBytes> stackSize_;
    typename Implementation::Storage storage_{};
    typename Implementation::StaticControl control_{};
    typename Implementation::template StaticStack<capacityBytes_> stack_{};

  public:
    constexpr StaticThread() noexcept requires(StackBytes != std::dynamic_extent) = default;
    explicit constexpr StaticThread(std::size_t stackBytes) noexcept
        requires(StackBytes == std::dynamic_extent)
        : stackSize_(stackBytes) {}
    ~StaticThread() noexcept {
        if (!destroy())
            os::panic("Invalid thread destruction context");
    }
    StaticThread(const StaticThread&) = delete;
    StaticThread& operator=(const StaticThread&) = delete;
    StaticThread(StaticThread&&) = delete;
    StaticThread& operator=(StaticThread&&) = delete;
    // Replace valid configuration until start succeeds; reject changes afterward.
    bool init(const thread::Config& config) noexcept {
        return Implementation::initStatic(storage_, control_, stack_, config, stackSize_.bytes());
    }
    bool start() noexcept { return Implementation::start(storage_); }
    bool destroy() noexcept { return Implementation::destroy(storage_); }
};
StaticThread(std::size_t) -> StaticThread<>;
} // namespace os::rtos
