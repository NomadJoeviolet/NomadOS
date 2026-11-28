#include "NomadOS/peripheral/connectivity/uart/uart.hpp"

#if NOMADOS_UART_RUNTIME_MASK != 0u

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <new>
#include "NomadOS/rtos/objects/semaphore/semaphore.hpp"
#include "NomadOS/rtos/objects/thread/static_thread.hpp"
#include "NomadOS/rtos/services/clock.hpp"

namespace os::uart::detail {
namespace {

static_assert(std::atomic<StepFn>::is_always_lock_free);
constinit std::array<std::atomic<StepFn>, 13> portSteps{};
constinit os::rtos::Semaphore workReady{};
static_assert(NOMADOS_UART_THREAD_STACK_BASE_BYTES > 0, "UART thread stack base must be positive");
// 常驻线程采用纯字节存储按需原位构造，避免非平凡析构进入 .init_array 阻碍未用裁剪并使栈归入 .bss。
using WorkerThread = os::rtos::StaticThread<NOMADOS_UART_THREAD_STACK_BASE_BYTES>;
alignas(WorkerThread) std::byte workerStorage[sizeof(WorkerThread)]{};
WorkerThread* worker{};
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

void run(void*) noexcept {
    for (;;) {
        auto wait = waitForever;
        std::uint32_t sampled{};
        for (std::size_t id = 1; id < portSteps.size(); ++id) {
            if (const auto step = portSteps[id].load(std::memory_order_acquire))
                updateWait(step(), wait, sampled);
        }
        if (wait == 0) continue;
        if (wait == waitForever)
            (void)workReady.acquire(rtos::waitForever);
        else
            (void)workReady.acquire(units::time::milliseconds{wait});
    }
}

} // namespace

Status initThread(std::size_t id, StepFn step) noexcept {
    if (id == 0 || id >= portSteps.size() || step == nullptr) return Status::error;
    portSteps[id].store(step, std::memory_order_release);
    if (workerStarted) return Status::ok;
    if (worker == nullptr) worker = ::new (static_cast<void*>(workerStorage)) WorkerThread{};
    if (!workReady.init(1, 0) ||
        !worker->init({"UartTask", os::rtos::thread::Priority::aboveNormal, run, nullptr}) ||
        !worker->start()) {
        portSteps[id].store(nullptr, std::memory_order_release);
        return Status::error;
    }
    workerStarted = true;
    return Status::ok;
}

void notifyThread() noexcept {
    (void)workReady.release();
}

} // namespace os::uart::detail

#endif // NOMADOS_UART_RUNTIME_MASK != 0u
