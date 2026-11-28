#include "NomadOS/config.hpp"

#if NOMADOS_CAN_QUEUE_VERSION && (NOMADOS_CAN_RUNTIME_MASK != 0u)

#include <utility>
#include "NomadOS/peripheral/connectivity/can/queue_version/can.hpp"
#include "NomadOS/rtos/objects/thread/static_thread.hpp"
#include "NomadOS/rtos/objects/semaphore/semaphore.hpp"

namespace os::can::detail {
namespace {

constinit os::rtos::Semaphore workReady{};
static_assert(NOMADOS_CAN_THREAD_STACK_BASE_BYTES > 0, "CAN thread stack base must be positive");
constinit os::rtos::StaticThread<NOMADOS_CAN_THREAD_STACK_BASE_BYTES> worker{};
bool workerStarted{};

// 按逻辑编号升序服务启用端口；短路不能跳过后面的端口。
template<std::size_t... Ids>
bool serveEnabledPorts(std::index_sequence<Ids...>) {
    bool moreRx = false;
    ([&] {
        if constexpr (Ids >= 1 && Ids <= 3 && ((NOMADOS_CAN_RUNTIME_MASK >> Ids) & 1u) != 0u)
            if (Worker::step<Ids>()) moreRx = true;
    }(), ...);
    return moreRx;
}

void run(void*) noexcept {
    bool moreRx = false;
    for (;;) {
        // RX 批次尚有积压时直接继续；否则消费通知后再扫描。
        if (!moreRx && !workReady.acquire(rtos::waitForever)) continue;
        moreRx = serveEnabledPorts(std::make_index_sequence<4>{});
    }
}

} // namespace

Status initThread() noexcept {
    // 各端口在任务中串行初始化，共用一个线程与二值信号量。
    if (workerStarted) return Status::ok;
    if (!workReady.init(1, 0) ||
        !worker.init({"CanTask", os::rtos::thread::Priority::aboveNormal, run, nullptr}) ||
        !worker.start())
        return Status::error;
    workerStarted = true;
    return Status::ok;
}

void notifyThread() noexcept {
    // release 自动选择任务或合法 ISR 上下文。
    (void)workReady.release();
}

} // namespace os::can::detail

#endif // NOMADOS_CAN_QUEUE_VERSION && (NOMADOS_CAN_RUNTIME_MASK != 0u)
