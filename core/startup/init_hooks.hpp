#pragma once

#include <cstdint>
#include "NomadOS/core/compiler.hpp"
#include "NomadOS/core/startup/detail/init_priority.hpp"

#define NOMADOS_INIT_STAGE_PRE_CORE     10
#define NOMADOS_INIT_STAGE_CORE         15
#define NOMADOS_INIT_STAGE_POST_CORE    20
#define NOMADOS_INIT_STAGE_PRE_DEVICE   30
#define NOMADOS_INIT_STAGE_DEVICE       35
#define NOMADOS_INIT_STAGE_POST_DEVICE  40
#define NOMADOS_INIT_STAGE_PRE_ENV      50
#define NOMADOS_INIT_STAGE_ENV          55
#define NOMADOS_INIT_STAGE_POST_ENV     60
#define NOMADOS_INIT_STAGE_SERVICE      70
#define NOMADOS_INIT_STAGE_APP          80
#define NOMADOS_INIT_STAGE_LATE         90

#define NOMADOS_INIT_PRIORITY_DEFAULT   50

namespace os {

// 两位数阶段号决定链接段名排序与运行顺序；留出间隔便于插入自定义阶段。
enum class InitStage : std::uint8_t {
    preCore    = NOMADOS_INIT_STAGE_PRE_CORE,
    core       = NOMADOS_INIT_STAGE_CORE,
    postCore   = NOMADOS_INIT_STAGE_POST_CORE,
    preDevice  = NOMADOS_INIT_STAGE_PRE_DEVICE,
    device     = NOMADOS_INIT_STAGE_DEVICE,
    postDevice = NOMADOS_INIT_STAGE_POST_DEVICE,
    preEnv     = NOMADOS_INIT_STAGE_PRE_ENV,
    env        = NOMADOS_INIT_STAGE_ENV,
    postEnv    = NOMADOS_INIT_STAGE_POST_ENV,
    service    = NOMADOS_INIT_STAGE_SERVICE,
    app        = NOMADOS_INIT_STAGE_APP,
    late       = NOMADOS_INIT_STAGE_LATE,
};

inline constexpr std::uint8_t defaultInitPriority = NOMADOS_INIT_PRIORITY_DEFAULT;

static_assert(InitStage::preCore < InitStage::core &&
              InitStage::core < InitStage::postCore &&
              InitStage::postCore < InitStage::preDevice &&
              InitStage::preDevice < InitStage::device &&
              InitStage::device < InitStage::postDevice &&
              InitStage::postDevice < InitStage::preEnv &&
              InitStage::preEnv < InitStage::env &&
              InitStage::env < InitStage::postEnv &&
              InitStage::postEnv < InitStage::service &&
              InitStage::service < InitStage::app &&
              InitStage::app < InitStage::late,
              "NomadOS InitStage values must be strictly increasing");

} // namespace os

namespace os::detail {
using InitFunction = void (*)() noexcept;
// 初始化表项：链接段名以两位阶段号与两位优先级开头，整张表在链接期按 (stage, priority) 升序排列。
struct InitEntry {
    InitStage stage;
    std::uint8_t priority;
    InitFunction function;
};
} // namespace os::detail

// 链接器保留常量表项；登记本身不执行构造，不分配内存。
// 优先级范围为 0..99（越小越先执行，缺省为 50）；同阶段且同优先级内不承诺先后顺序。
#define NOMADOS_INIT_EMIT_IMPL(stage, tag, prio, uid)                                         \
    static_assert((stage) >= 10 && (stage) <= 99, "NomadOS init stages use two digits");      \
    static_assert((prio) >= 0 && (prio) <= 99, "NomadOS init priority must be in 0..99");     \
    static void nomados_init_fn_##tag##_##uid() noexcept;                                     \
    namespace {                                                                               \
    NOMADOS_USED_SECTION(                                                                     \
        ".nomados_init." NOMADOS_INIT_PAD2(stage) "." NOMADOS_INIT_PAD2(prio) "." #tag "."    \
        NOMADOS_INIT_STR(uid))                                                                \
    alignas(::os::detail::InitFunction) constinit const ::os::detail::InitEntry               \
        nomados_init_entry_##tag##_##uid{                                                     \
            static_cast<::os::InitStage>(stage),                                              \
            static_cast<std::uint8_t>(prio),                                                  \
            &nomados_init_fn_##tag##_##uid};                                                  \
    }                                                                                         \
    static void nomados_init_fn_##tag##_##uid() noexcept

#define NOMADOS_INIT_EMIT(stage, tag, prio, uid) \
    NOMADOS_INIT_EMIT_IMPL(stage, tag, prio, uid)

#define NOMADOS_INIT_1_0(stage, name) \
    NOMADOS_INIT_EMIT(stage, name, NOMADOS_INIT_PRIORITY_DEFAULT, __COUNTER__)
#define NOMADOS_INIT_1_1(stage, prio) \
    NOMADOS_INIT_EMIT(stage, anon, prio, __COUNTER__)
#define NOMADOS_INIT_1(stage, arg) \
    NOMADOS_INIT_CAT(NOMADOS_INIT_1_, NOMADOS_INIT_IS_PRIO(arg))(stage, arg)
#define NOMADOS_INIT_2(stage, name, prio) \
    NOMADOS_INIT_EMIT(stage, name, prio, __COUNTER__)

#define NOMADOS_INIT_SELECT(_1, _2, macro, ...) macro
#define NOMADOS_INIT_STAGE_DISPATCH(stage, ...) \
    NOMADOS_INIT_SELECT(__VA_ARGS__, NOMADOS_INIT_2, NOMADOS_INIT_1, ~)(stage, __VA_ARGS__)

#define NOMADOS_INIT_AT_2(name, stage) \
    NOMADOS_INIT_EMIT(stage, name, NOMADOS_INIT_PRIORITY_DEFAULT, __COUNTER__)
#define NOMADOS_INIT_AT_3(name, stage, prio) \
    NOMADOS_INIT_EMIT(stage, name, prio, __COUNTER__)
#define NOMADOS_INIT_AT_SELECT(_1, _2, _3, macro, ...) macro
#define NOMADOS_INIT_AT(...) \
    NOMADOS_INIT_AT_SELECT(__VA_ARGS__, NOMADOS_INIT_AT_3, NOMADOS_INIT_AT_2, ~)(__VA_ARGS__)

// 每个阶段宏均支持三种写法：InitXxx(name)、InitXxx(prio)、InitXxx(name, prio)。
// - InitPreCore / InitCore 在调度器启动前（MSP）执行，不得初始化或使用 os::rtos 对象（CriticalSection 除外）；
//   其中 InitCore 钩子运行于 bsp::initCore() 与 Kernel::initialize() 之后、Kernel::start() 之前。
// - InitPostCore .. InitLate 均在最高优先级 startup 线程中执行：
//   InitDevice 钩子运行于 bsp::initPeripherals() 之后；InitEnv 钩子运行于 C++ 全局构造之后。
#define InitPreCore(...)    NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_PRE_CORE, __VA_ARGS__)
#define InitCore(...)       NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_CORE, __VA_ARGS__)
#define InitPostCore(...)   NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_POST_CORE, __VA_ARGS__)
#define InitPreDevice(...)  NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_PRE_DEVICE, __VA_ARGS__)
#define InitDevice(...)     NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_DEVICE, __VA_ARGS__)
#define InitPostDevice(...) NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_POST_DEVICE, __VA_ARGS__)
#define InitPreEnv(...)     NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_PRE_ENV, __VA_ARGS__)
#define InitEnv(...)        NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_ENV, __VA_ARGS__)
#define InitPostEnv(...)    NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_POST_ENV, __VA_ARGS__)
#define InitService(...)    NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_SERVICE, __VA_ARGS__)
#define InitApp(...)        NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_APP, __VA_ARGS__)
#define InitLate(...)       NOMADOS_INIT_STAGE_DISPATCH(NOMADOS_INIT_STAGE_LATE, __VA_ARGS__)
