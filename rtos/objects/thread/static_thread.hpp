#pragma once

#include "NomadOS/rtos/objects/thread/types.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include "NomadOS/rtos/interface/thread/backend_concept.hpp"
#include <cstddef>
#include <rtos_platform.hpp>
#include <thread/thread_backend.hpp>

namespace os::rtos {
// Serialize lifecycle calls and withdraw task/ISR borrowers before destroy.
// Config name and argument remain borrowed until destroy succeeds.
template <std::size_t StackBytes> class StaticThread final {
    using Implementation = interface::Backend<platform::Active, interface::Resource::thread>;
    static_assert(interface::StaticThreadBackend<Implementation, StackBytes>);
    static_assert(Implementation::isValidStackSize(StackBytes), "Invalid thread stack size");

    typename Implementation::Storage storage_{};
    typename Implementation::StaticControl control_{};
    typename Implementation::template StaticStack<StackBytes> stack_{};

  public:
    constexpr StaticThread() noexcept = default;
    ~StaticThread() noexcept = default;
    StaticThread(const StaticThread&) = delete;
    StaticThread& operator=(const StaticThread&) = delete;
    StaticThread(StaticThread&&) = delete;
    StaticThread& operator=(StaticThread&&) = delete;

    // Replace valid configuration until start succeeds; reject changes afterward.
    bool init(const thread::Config& config) noexcept {
        return Implementation::initStatic(storage_, control_, stack_, config);
    }
    bool start() noexcept { return Implementation::start(storage_); }
    bool destroy() noexcept { return Implementation::destroy(storage_); }
};
} // namespace os::rtos
