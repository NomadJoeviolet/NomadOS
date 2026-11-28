#pragma once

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
template <std::size_t StackBytes = std::dynamic_extent> class DynamicThread final {
    using Implementation = interface::Backend<platform::Active, interface::Resource::thread>;
    static_assert(interface::DynamicThreadBackend<Implementation>);
    static_assert(
        StackBytes == std::dynamic_extent || Implementation::isValidStackSize(StackBytes),
        "Invalid thread stack size"
    );
    [[no_unique_address]] detail::thread::StackSize<StackBytes> stackSize_;
    typename Implementation::Storage storage_{};

  public:
    constexpr DynamicThread() noexcept requires(StackBytes != std::dynamic_extent) = default;
    explicit constexpr DynamicThread(std::size_t stackBytes) noexcept
        requires(StackBytes == std::dynamic_extent)
        : stackSize_(stackBytes) {}
    ~DynamicThread() noexcept {
        if (!destroy())
            os::panic("Invalid thread destruction context");
    }
    DynamicThread(const DynamicThread&) = delete;
    DynamicThread& operator=(const DynamicThread&) = delete;
    DynamicThread(DynamicThread&&) = delete;
    DynamicThread& operator=(DynamicThread&&) = delete;
    // Replace valid configuration until start succeeds; reject changes afterward.
    bool init(const thread::Config& config) noexcept {
        return Implementation::initDynamic(storage_, config, stackSize_.bytes());
    }
    bool start() noexcept { return Implementation::start(storage_); }
    bool destroy() noexcept { return Implementation::destroy(storage_); }
};
DynamicThread(std::size_t) -> DynamicThread<>;
} // namespace os::rtos
