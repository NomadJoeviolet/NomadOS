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

// 依次执行阶段不晚于 stage 的登记函数；表已按 (阶段, 优先级) 排序，整个启动只前移一次游标。
void runThrough(InitStage stage) noexcept {
    for (; nextInit != NOMADOS_INIT_TABLE_END && nextInit->stage <= stage; ++nextInit)
        nextInit->function();
}

void bootstrap(void*) {
    runThrough(InitStage::postCore);

    runThrough(InitStage::preDevice);
    // InitDevice：先执行板级外设初始化，再执行同阶段钩子。
    initializePeripherals();
    runThrough(InitStage::device);
    runThrough(InitStage::postDevice);

    runThrough(InitStage::preEnv);
    // InitEnv：先执行唯一一次 C++ 全局构造，再执行同阶段钩子（含 CREATE_THREAD_*）。
    detail::initializeCpp();
    runThrough(InitStage::env);
    runThrough(InitStage::postEnv);

    runThrough(InitStage::service);
    runThrough(InitStage::app);
    runThrough(InitStage::late);
    runThrough(static_cast<InitStage>(99));

    // 构造或初始化中创建的工作线程至此才能执行。
    rtos::Kernel::releaseStartupThreads();
    rtos::Kernel::exitCurrentThread();
}

} // namespace

[[noreturn]] void start(HardwareInit initCore, HardwareInit initPeripherals) noexcept {
    if (initCore == nullptr || initPeripherals == nullptr) panic("Missing board initialization");
    initializePeripherals = initPeripherals;
    runThrough(InitStage::preCore);
    // InitCore：依次完成板级核心初始化、内核基础初始化、同阶段钩子与调度器启动。
    initCore();
    rtos::Kernel::initialize();
    runThrough(InitStage::core);
    rtos::Kernel::start(&bootstrap, nullptr);
}

} // namespace os
