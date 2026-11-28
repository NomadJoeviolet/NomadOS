#include "NomadOS/config.hpp"

#if NOMADOS_FDCAN_QUEUE_VERSION && (NOMADOS_FDCAN_RUNTIME_MASK != 0u)

#include <array>
#include <atomic>
#include <cstddef>
#include <new>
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
alignas(WorkerThread) std::byte workerStorage[sizeof(WorkerThread)]{};
WorkerThread* worker{};
bool workerStarted{};

bool serveRegisteredPorts() {
    bool moreRx = false;
    for (std::size_t id = 1; id < portSteps.size(); ++id) {
        if (const auto step = portSteps[id].load(std::memory_order_acquire))
            if (step()) moreRx = true;
    }
    return moreRx;
}

void run(void*) noexcept {
    bool moreRx = false;
    for (;;) {
        // RX 批次尚有积压时直接继续；否则消费通知后再扫描。
        if (!moreRx && !workReady.acquire(rtos::waitForever)) continue;
        moreRx = serveRegisteredPorts();
    }
}

} // namespace

Status initThread(std::size_t id, StepFn step) noexcept {
    // 各端口在任务中串行初始化，共用一个线程与二值信号量。
    if (id == 0 || id >= portSteps.size() || step == nullptr) return Status::error;
    portSteps[id].store(step, std::memory_order_release);
    if (workerStarted) return Status::ok;
    if (worker == nullptr) worker = ::new (static_cast<void*>(workerStorage)) WorkerThread{};
    if (!workReady.init(1, 0) ||
        !worker->init({"FdcanTask", os::rtos::thread::Priority::aboveNormal, run, nullptr}) ||
        !worker->start()) {
        portSteps[id].store(nullptr, std::memory_order_release);
        return Status::error;
    }
    workerStarted = true;
    return Status::ok;
}

void notifyThread() noexcept {
    // release 自动选择任务或合法 ISR 上下文。
    (void)workReady.release();
}

} // namespace os::fdcan::detail

#endif // NOMADOS_FDCAN_QUEUE_VERSION && (NOMADOS_FDCAN_RUNTIME_MASK != 0u)
