# 根工程未预先声明时默认使用 freertos；候选枚举、合法性校验与目录路由留在本层。
set(NOMADOS_RTOS freertos CACHE STRING "Selected NomadOS RTOS backend")
set_property(CACHE NOMADOS_RTOS PROPERTY STRINGS freertos rtthread)
option(NOMADOS_RTOS_DYNAMIC_THREADS "Enable dynamic RTOS thread objects" OFF)
option(NOMADOS_RTOS_LIFECYCLE_PROBE "Build the isolated firmware lifecycle probe" OFF)

# 字节数以十进制 C 记号传给编译器（避免前导 0 被当作八进制）；
# 下限与对齐由编译期断言检查（StaticStack 与 hooks.c）。
set(NOMADOS_RTOS_STATIC_STACK_CAPACITY_BYTES 1024 CACHE STRING
    "Stack capacity reserved by each runtime-sized StaticThread, in bytes")
if(NOT NOMADOS_RTOS_STATIC_STACK_CAPACITY_BYTES MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR "NOMADOS_RTOS_STATIC_STACK_CAPACITY_BYTES must be a decimal byte count")
endif()

# 空值表示随动态线程开关选择缺省值，用户覆盖不会被开关切换改写。
set(NOMADOS_RTOS_HEAP_BYTES "" CACHE STRING "Native heap bytes; empty selects the feature default")
if(NOMADOS_RTOS_DYNAMIC_THREADS)
    set(NOMADOS_RTOS_DYNAMIC_VALUE 1)
    set(NOMADOS_RTOS_EFFECTIVE_HEAP_BYTES 24576)
else()
    set(NOMADOS_RTOS_DYNAMIC_VALUE 0)
    set(NOMADOS_RTOS_EFFECTIVE_HEAP_BYTES 2048)
endif()
if(NOT NOMADOS_RTOS_HEAP_BYTES STREQUAL "")
    if(NOT NOMADOS_RTOS_HEAP_BYTES MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "NOMADOS_RTOS_HEAP_BYTES must be a decimal byte count")
    endif()
    set(NOMADOS_RTOS_EFFECTIVE_HEAP_BYTES ${NOMADOS_RTOS_HEAP_BYTES})
endif()

if(NOMADOS_RTOS_LIFECYCLE_PROBE AND NOT NOMADOS_RTOS_DYNAMIC_THREADS)
    message(FATAL_ERROR "NOMADOS_RTOS_LIFECYCLE_PROBE requires NOMADOS_RTOS_DYNAMIC_THREADS=ON")
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/platform/${NOMADOS_RTOS}/CMakeLists.txt")
    message(FATAL_ERROR "Unsupported NOMADOS_RTOS backend: ${NOMADOS_RTOS}")
endif()
add_subdirectory("platform/${NOMADOS_RTOS}")
target_link_libraries(${CMAKE_PROJECT_NAME} nomados_rtos)
