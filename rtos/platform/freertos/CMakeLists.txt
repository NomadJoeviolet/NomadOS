include("${CMAKE_CURRENT_LIST_DIR}/port/select_port.cmake")
get_filename_component(nomados_root "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
get_filename_component(repository_root "${nomados_root}/.." ABSOLUTE)

add_library(freertos_config INTERFACE)
target_include_directories(freertos_config SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/config")
target_compile_definitions(freertos_config INTERFACE
    NOMADOS_RTOS_DYNAMIC_THREADS=${NOMADOS_RTOS_DYNAMIC_VALUE}
    NOMADOS_RTOS_HEAP_BYTES=${NOMADOS_RTOS_EFFECTIVE_HEAP_BYTES}
    NOMADOS_RTOS_CPU_CORES=${BSP_CPU_CORES}
    NOMADOS_RTOS_NVIC_PRIORITY_BITS=${BSP_CPU_NVIC_PRIORITY_BITS}
    NOMADOS_RTOS_ENABLE_FPU=${NOMADOS_RTOS_ENABLE_FPU}
    NOMADOS_RTOS_HAS_BASEPRI=${NOMADOS_RTOS_HAS_BASEPRI}
    NOMADOS_RTOS_V2_HANDLERS=${NOMADOS_RTOS_V2_HANDLERS}
    BSP_HAL_TIMEBASE_SYSTICK=$<BOOL:${BSP_HAL_TIMEBASE_SYSTICK}>)
add_subdirectory("${nomados_root}/third/rtos/freertos" "${CMAKE_CURRENT_BINARY_DIR}/kernel")
if(BSP_HAL_TIMEBASE_SYSTICK AND NOMADOS_RTOS_V2_HANDLERS)
    # V2 端口（CM0 / CM23 / CM33）原生直接定义 SysTick_Handler；仅对内核端口对象重命名以接入共享时基桥。
    target_compile_definitions(freertos_kernel_port PRIVATE SysTick_Handler=nomadosRtosSysTickHandler)
endif()

# Keep the selected implementation inventory explicit. CPU ports are selected
# separately; a new source must be assigned to a resource or shared helper.
add_library(nomados_rtos OBJECT
    "${nomados_root}/rtos/kernel/kernel.cpp"
    common/execution_context.cpp
    common/critical_guard.cpp
    thread/detail/operations.cpp
    thread/detail/actions.cpp
    kernel/detail/scheduler.cpp
    kernel/detail/startup_registry.cpp
    kernel/detail/hooks.c
    mutex/detail/mutex.cpp
    message_queue/detail/message_queue.cpp
    semaphore/detail/semaphore.cpp
    event_group/detail/event_group.cpp
    timer/detail/timer.cpp
    clock/detail/clock.cpp
    ${NOMADOS_RTOS_PORT_SOURCES})

target_include_directories(nomados_rtos PUBLIC
    "${repository_root}"
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${NOMADOS_RTOS_LAYOUT_DIR}")

target_compile_definitions(nomados_rtos PUBLIC
    NOMADOS_RTOS_DYNAMIC_THREADS=${NOMADOS_RTOS_DYNAMIC_VALUE}
    NOMADOS_RTOS_STATIC_STACK_CAPACITY_BYTES=${NOMADOS_RTOS_STATIC_STACK_CAPACITY_BYTES})
target_link_libraries(nomados_rtos PUBLIC units::units PRIVATE freertos_config freertos_kernel)

if(NOMADOS_RTOS_LIFECYCLE_PROBE)
    set(probe "${repository_root}/tools/rtos_thread_tests/probe.cpp")
    if(NOT EXISTS "${probe}")
        message(FATAL_ERROR "Lifecycle probe source is missing: ${probe}")
    endif()
    target_sources(nomados_rtos PRIVATE "${probe}")
    # Keep a debugger-callable entry in an otherwise unreferenced probe object.
    target_link_options(nomados_rtos INTERFACE "LINKER:--undefined=nomadosRtosLifecycleProbe")
endif()
message(STATUS "[NomadOS] RTOS=freertos | ${FREERTOS_PORT} | heap_${FREERTOS_HEAP}="
    "${NOMADOS_RTOS_EFFECTIVE_HEAP_BYTES} bytes | dynamic threads=${NOMADOS_RTOS_DYNAMIC_VALUE}")

# 链接产物检查：ELF 变化时执行一次。
set(nomados_verify_stamp "${CMAKE_BINARY_DIR}/nomados_verify.stamp")
add_custom_command(OUTPUT "${nomados_verify_stamp}"
    COMMAND "${CMAKE_COMMAND}" "-DELF=$<TARGET_FILE:${CMAKE_PROJECT_NAME}>"
        "-DMAP=${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}.map" "-DNM=${CMAKE_NM}"
        "-DHANDLERS=${NOMADOS_RTOS_REQUIRED_HANDLERS}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/verify.cmake"
    COMMAND "${CMAKE_COMMAND}" -E touch "${nomados_verify_stamp}"
    DEPENDS ${CMAKE_PROJECT_NAME} "${CMAKE_CURRENT_SOURCE_DIR}/verify.cmake"
    COMMENT "Verifying RTOS ownership in the firmware image"
    VERBATIM)
add_custom_target(nomados_verify ALL DEPENDS "${nomados_verify_stamp}")
