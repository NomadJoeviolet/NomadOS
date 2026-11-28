# 设备和外设源码自动收集；各可选实现由源文件中的配置宏决定是否生效。
# core、rtos、third 使用各自的 CMake。
option(NOMADOS_FDCAN_QUEUE_VERSION "Use queued FDCAN with a shared worker" OFF)
option(NOMADOS_CAN_QUEUE_VERSION "Use queued classic CAN with a shared worker" OFF)

set(nomados_sources)
foreach(directory IN ITEMS device peripheral)
    file(GLOB_RECURSE directory_sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/${directory}/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/${directory}/*.cpp")
    list(APPEND nomados_sources ${directory_sources})
endforeach()
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${nomados_sources})
# Applications may include <NomadOS.hpp>; root-qualified leaf includes remain valid.
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_subdirectory(core)
add_subdirectory(third)
add_subdirectory(rtos)
target_link_libraries(${CMAKE_PROJECT_NAME} etl::etl)

# 同一目标中的 App、OS、BSP 使用一致的版本定义。
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    NOMADOS_FDCAN_QUEUE_VERSION=$<BOOL:${NOMADOS_FDCAN_QUEUE_VERSION}>
    NOMADOS_CAN_QUEUE_VERSION=$<BOOL:${NOMADOS_CAN_QUEUE_VERSION}>)
