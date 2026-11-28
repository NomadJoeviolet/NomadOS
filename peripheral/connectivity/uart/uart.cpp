#include "NomadOS/peripheral/connectivity/uart/uart.hpp"

#if NOMADOS_UART_RUNTIME_MASK != 0u

#include <algorithm>
#include <utility>
#include "NomadOS/rtos/objects/semaphore/semaphore.hpp"
#include "NomadOS/rtos/objects/thread/static_thread.hpp"
#include "NomadOS/rtos/services/clock.hpp"

namespace os::uart::detail {
namespace {

constinit os::rtos::Semaphore workReady{};
static_assert(NOMADOS_UART_THREAD_STACK_BASE_BYTES > 0, "UART thread stack base must be positive");
constinit os::rtos::StaticThread<NOMADOS_UART_THREAD_STACK_BASE_BYTES> worker{};
bool workerStarted{};

void updateWait(std::uint32_t next, std::uint32_t& wait, std::uint32_t& sampled) noexcept {
    if (next == 0 || wait == 0) { wait = 0; return; }
    if (next == waitForever && wait == waitForever) return;
    const auto now = os::rtos::Clock::nowMs();
    if (wait != waitForever) {
        const auto elapsed = now - sampled;
        wait = elapsed >= wait ? 0 : wait - elapsed;
    }
    wait = std::min(wait, next);
    sampled = now;
}

template<std::size_t... Ids>
void serveEnabledPorts(std::index_sequence<Ids...>, std::uint32_t& wait, std::uint32_t& sampled) {
    ([&] {
        if constexpr (Ids >= 1 && Ids <= 12 && ((NOMADOS_UART_RUNTIME_MASK >> Ids) & 1u) != 0u)
            updateWait(Worker::step<Ids>(), wait, sampled);
    }(), ...);
}

void run(void*) noexcept {
    for (;;) {
        auto wait = waitForever;
        std::uint32_t sampled{};
        serveEnabledPorts(std::make_index_sequence<13>{}, wait, sampled);
        if (wait == 0) continue;
        if (wait == waitForever)
            (void)workReady.acquire(rtos::waitForever);
        else
            (void)workReady.acquire(units::time::milliseconds{wait});
    }
}

} // namespace

Status initThread() noexcept {
    if (workerStarted) return Status::ok;
    if (!workReady.init(1, 0) ||
        !worker.init({"UartTask", os::rtos::thread::Priority::aboveNormal, run, nullptr}) ||
        !worker.start())
        return Status::error;
    workerStarted = true;
    return Status::ok;
}

void notifyThread() noexcept {
    (void)workReady.release();
}

} // namespace os::uart::detail

#endif // NOMADOS_UART_RUNTIME_MASK != 0u
