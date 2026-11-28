# 按架构与编译器族 FIRMWARE_COMPILER_FAMILY 路由启动适配目录（初始化表符号与全局构造触发方式）。
set(nomados_startup_port_dir
    "${CMAKE_CURRENT_SOURCE_DIR}/startup/port/${BSP_CPU_ARCHITECTURE}/${FIRMWARE_COMPILER_FAMILY}")
if(NOT EXISTS "${nomados_startup_port_dir}/cxx_init.cpp"
        OR NOT EXISTS "${nomados_startup_port_dir}/init_table.hpp")
    message(FATAL_ERROR
        "Unsupported NomadOS startup port: architecture='${BSP_CPU_ARCHITECTURE}', "
        "family='${FIRMWARE_COMPILER_FAMILY}' (toolchain='${FIRMWARE_TOOLCHAIN}')")
endif()

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    diagnostics/panic.cpp
    startup/main.cpp
    startup/startup.cpp
    "${nomados_startup_port_dir}/cxx_init.cpp")
set_property(SOURCE startup/startup.cpp TARGET_DIRECTORY ${CMAKE_PROJECT_NAME}
    APPEND PROPERTY INCLUDE_DIRECTORIES "${nomados_startup_port_dir}")
