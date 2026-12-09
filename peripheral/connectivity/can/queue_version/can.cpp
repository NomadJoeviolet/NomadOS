#include "NomadOS/config.hpp"

#if NOMADOS_CAN_QUEUE_VERSION && (NOMADOS_CAN_RUNTIME_MASK != 0u)

#include <array>
#include <atomic>
#include <cstddef>
#include "NomadOS/peripheral/connectivity/can/queue_version/can.hpp"
#include "NomadOS/rtos/objects/thread/static_thread.hpp"
#include "NomadOS/rtos/objects/semaphore/semaphore.hpp"

namespace os::can::detail {
namespace {

static_assert(std::atomic<StepFn>::is_always_lock_free);
constinit std::array<std::atomic<StepFn>, 4> portSteps{};
constinit os::rtos::Semaphore workReady{};
static_assert(NOMADOS_CAN_THREAD_STACK_BASE_BYTES > 0, "CAN thread stack base must be positive");
using WorkerThread = os::rtos::StaticThread<NOMADOS_CAN_THREAD_STACK_BASE_BYTES>;
constinit WorkerThread worker{};
bool semReady{};
bool workerStarted{};

// 按逻辑编号升序服务已注册端口；不短路跳过后面的端口。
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
    if (!worker.init({"CanTask", NOMADOS_CAN_THREAD_PRIORITY, run, nullptr}) ||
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

} // namespace os::can::detail

#endif // NOMADOS_CAN_QUEUE_VERSION && (NOMADOS_CAN_RUNTIME_MASK != 0u)
