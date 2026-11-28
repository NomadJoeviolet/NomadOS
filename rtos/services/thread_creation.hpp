#pragma once

#include "NomadOS/config.hpp"
#include "NomadOS/core/diagnostics/panic.hpp"
#include "NomadOS/core/startup/init_hooks.hpp"
#include "NomadOS/rtos/objects/thread/static_thread.hpp"

#if NOMADOS_RTOS_DYNAMIC_THREADS
#include "NomadOS/rtos/objects/thread/dynamic_thread.hpp"
#endif

// Define at namespace scope and follow with the body of the entry function.
// InitEnv creates the task. The startup registry holds it through InitLate.
#define NOMADOS_DEFINE_THREAD(threadType, threadObject, stackBytes, threadArg, threadPriority)  \
    static constinit threadType<(stackBytes)> threadObject{};                                   \
    static void nomados_entry_##threadObject(void*) noexcept;                                   \
    static void nomados_create_##threadObject() noexcept;                                       \
    InitEnv(nomados_create_##threadObject) {                                                    \
        if (!threadObject.init({.name = #threadObject,                                          \
                                .priority = (threadPriority),                                   \
                                .entry = &nomados_entry_##threadObject,                         \
                                .argument = (threadArg)}) ||                                    \
            !threadObject.start())                                                              \
            ::os::panic("Thread creation failed: " #threadObject);                              \
    }                                                                                         \
    static void nomados_entry_##threadObject([[maybe_unused]] void* argument) noexcept

#define CREATE_THREAD_STATIC(threadObject, stackBytes, threadArg, threadPriority) \
    NOMADOS_DEFINE_THREAD(::os::rtos::StaticThread, threadObject, (stackBytes), (threadArg), (threadPriority))

#if NOMADOS_RTOS_DYNAMIC_THREADS
#define CREATE_THREAD_DYNAMIC(threadObject, stackBytes, threadArg, threadPriority) \
    NOMADOS_DEFINE_THREAD(::os::rtos::DynamicThread, threadObject, (stackBytes), (threadArg), (threadPriority))
#else
#define CREATE_THREAD_DYNAMIC(threadObject, stackBytes, threadArg, threadPriority)                   \
    static_assert(false, "CREATE_THREAD_DYNAMIC requires NOMADOS_RTOS_DYNAMIC_THREADS enabled"); \
    static void nomados_entry_##threadObject([[maybe_unused]] void* argument) noexcept
#endif
