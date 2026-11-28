#pragma once

#include <cstdint>
#include "NomadOS/core/compiler.hpp"

#define NOMADOS_INIT_STAGE_PRE_CORE    15
#define NOMADOS_INIT_STAGE_POST_CORE   25
#define NOMADOS_INIT_STAGE_PRE_DEVICE  35
#define NOMADOS_INIT_STAGE_DEVICE      45
#define NOMADOS_INIT_STAGE_POST_DEVICE 55
#define NOMADOS_INIT_STAGE_PRE_ENV     65
#define NOMADOS_INIT_STAGE_ENV         75
#define NOMADOS_INIT_STAGE_POST_ENV    85
#define NOMADOS_INIT_STAGE_LATE        95

namespace os {

// 两位数阶段号决定链接段名排序与运行顺序；留出间隔便于插入自定义阶段。
enum class InitStage : std::uint8_t {
    preCore    = NOMADOS_INIT_STAGE_PRE_CORE,
    postCore   = NOMADOS_INIT_STAGE_POST_CORE,
    preDevice  = NOMADOS_INIT_STAGE_PRE_DEVICE,
    device     = NOMADOS_INIT_STAGE_DEVICE,
    postDevice = NOMADOS_INIT_STAGE_POST_DEVICE,
    preEnv     = NOMADOS_INIT_STAGE_PRE_ENV,
    env        = NOMADOS_INIT_STAGE_ENV,
    postEnv    = NOMADOS_INIT_STAGE_POST_ENV,
    late       = NOMADOS_INIT_STAGE_LATE,
};

static_assert(InitStage::preCore < InitStage::postCore &&
              InitStage::postCore < InitStage::preDevice &&
              InitStage::preDevice < InitStage::device &&
              InitStage::device < InitStage::postDevice &&
              InitStage::postDevice < InitStage::preEnv &&
              InitStage::preEnv < InitStage::env &&
              InitStage::env < InitStage::postEnv &&
              InitStage::postEnv < InitStage::late,
              "NomadOS InitStage values must be strictly increasing");

} // namespace os

namespace os::detail {
using InitFunction = void (*)() noexcept;
// 初始化表项：链接器按段名排序，段名以两位阶段号开头，因此整张表按阶段有序。
struct InitEntry {
    InitStage stage;
    InitFunction function;
};
} // namespace os::detail

#define NOMADOS_INIT_STR_IMPL(x) #x
#define NOMADOS_INIT_STR(x) NOMADOS_INIT_STR_IMPL(x)

// 链接器保留常量表项；登记本身不执行构造，不分配内存。
// 同阶段内不承诺先后顺序，有依赖的操作应写在同一个初始化函数中。
#define NOMADOS_INIT_AT(name, stage)                                                      \
    static_assert((stage) >= 10 && (stage) <= 99, "NomadOS init stages use two digits");  \
    void name() noexcept;                                                                 \
    namespace {                                                                           \
    NOMADOS_USED_SECTION(".nomados_init." NOMADOS_INIT_STR(stage) "." #name)              \
    constinit const ::os::detail::InitEntry nomados_init_##name{                          \
        static_cast<::os::InitStage>(stage), &name};                                      \
    }                                                                                     \
    void name() noexcept

// InitPreCore 在调度器启动前执行：不得使用 os::rtos 对象（CriticalSection 除外），
// 对象 init() 在此阶段返回 false。其余阶段均在启动线程中执行。
#define InitPreCore(name)    NOMADOS_INIT_AT(name, NOMADOS_INIT_STAGE_PRE_CORE)
#define InitPostCore(name)   NOMADOS_INIT_AT(name, NOMADOS_INIT_STAGE_POST_CORE)
#define InitPreDevice(name)  NOMADOS_INIT_AT(name, NOMADOS_INIT_STAGE_PRE_DEVICE)
#define InitDevice(name)     NOMADOS_INIT_AT(name, NOMADOS_INIT_STAGE_DEVICE)
#define InitPostDevice(name) NOMADOS_INIT_AT(name, NOMADOS_INIT_STAGE_POST_DEVICE)
#define InitPreEnv(name)     NOMADOS_INIT_AT(name, NOMADOS_INIT_STAGE_PRE_ENV)
#define InitEnv(name)        NOMADOS_INIT_AT(name, NOMADOS_INIT_STAGE_ENV)
#define InitPostEnv(name)    NOMADOS_INIT_AT(name, NOMADOS_INIT_STAGE_POST_ENV)
#define InitLate(name)       NOMADOS_INIT_AT(name, NOMADOS_INIT_STAGE_LATE)
