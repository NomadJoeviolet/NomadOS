#include "NomadOS/config.hpp"

#if NOMADOS_FDCAN_QUEUE_VERSION && (NOMADOS_FDCAN_RUNTIME_MASK != 0u)

#include <array>
#include <atomic>
#include <cstddef>
#include "NomadOS/peripheral/connectivity/fdcan/queue_version/fdcan.hpp"
#include "NomadOS/rtos/objects/semaphore/semaphore.hpp"
#include "NomadOS/rtos/objects/thread/static_thread.hpp"

namespace os::fdcan::detail {
namespace {

static_assert(std::atomic<StepFn>::is_always_lock_free);
constinit std::array<std::atomic<StepFn>, 4> portSteps{};
constinit os::rtos::Semaphore workReady{};
static_assert(NOMADOS_FDCAN_THREAD_STACK_BASE_BYTES > 0, "FDCAN thread stack base must be positive");
using WorkerThread = os::rtos::StaticThread<NOMADOS_FDCAN_THREAD_STACK_BASE_BYTES>;
constinit WorkerThread worker{};
bool semReady{};
bool workerStarted{};

bool serveRegisteredPorts() {
    bool moreRx = false;
    for (std::size_t id = 0; id < portSteps.size(); ++id) {
        if (const auto step = portSteps[id].load(std::memory_order_acquire))
            if (step()) moreRx = true;
    }
    return moreRx;
}

void run(void*) noexcept {
    bool moreRx = false;
    for (;;) {
        if (!moreRx && !workReady.acquire(rtos::waitForever)) continue;
        moreRx = serveRegisteredPorts();
    }
}

} // namespace

Status initThread(std::size_t id, StepFn step) noexcept {
    if (id >= portSteps.size() || step == nullptr) return Status::error;
    portSteps[id].store(step, std::memory_order_release);
    if (workerStarted) return Status::ok;
    if (!semReady) {
        if (!workReady.init(1, 0)) {
            portSteps[id].store(nullptr, std::memory_order_release);
            return Status::error;
        }
        semReady = true;
    }
    if (!worker.init({"FdcanTask", NOMADOS_FDCAN_THREAD_PRIORITY, run, nullptr}) ||
        !worker.start()) {
        portSteps[id].store(nullptr, std::memory_order_release);
        return Status::error;
    }
    workerStarted = true;
    return Status::ok;
}

void notifyThread() noexcept {
    (void)workReady.release();
}

} // namespace os::fdcan::detail

#endif // NOMADOS_FDCAN_QUEUE_VERSION && (NOMADOS_FDCAN_RUNTIME_MASK != 0u)
