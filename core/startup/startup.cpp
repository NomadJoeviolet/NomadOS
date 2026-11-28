#include "NomadOS/core/startup/startup.hpp"
#include "NomadOS/core/startup/init_hooks.hpp"
#include "NomadOS/core/startup/cxx_init.hpp"
#include "NomadOS/core/diagnostics/panic.hpp"
#include "NomadOS/rtos/kernel/kernel.hpp"
#include <init_table.hpp>

namespace os {
namespace {

HardwareInit initializePeripherals{};
constinit const detail::InitEntry* nextInit = NOMADOS_INIT_TABLE_BEGIN;

// 依次执行阶段不晚于 stage 的登记函数；表已按阶段排序，整个启动只前移一次游标。
void runThrough(InitStage stage) noexcept {
    for (; nextInit != NOMADOS_INIT_TABLE_END && nextInit->stage <= stage; ++nextInit)
        nextInit->function();
}

void bootstrap(void*) {
    runThrough(InitStage::postCore);
    runThrough(InitStage::preDevice);
    initializePeripherals();
    runThrough(InitStage::device);
    runThrough(InitStage::postDevice);
    runThrough(InitStage::preEnv);

    // InitPreEnv 之后、InitEnv 之前执行全局构造；Reset_Handler 不再调用。
    detail::initializeCpp();
    runThrough(InitStage::env);
    runThrough(InitStage::postEnv);
    runThrough(InitStage::late);

    // 构造或初始化中创建的工作线程至此才能执行。
    rtos::Kernel::releaseStartupThreads();
    rtos::Kernel::exitCurrentThread();
}

} // namespace

[[noreturn]] void start(HardwareInit initCore, HardwareInit initPeripherals) noexcept {
    if (initCore == nullptr || initPeripherals == nullptr) panic("Missing board initialization");
    initializePeripherals = initPeripherals;
    runThrough(InitStage::preCore);
    initCore();
    rtos::Kernel::initialize();
    rtos::Kernel::start(&bootstrap, nullptr);
}

} // namespace os
