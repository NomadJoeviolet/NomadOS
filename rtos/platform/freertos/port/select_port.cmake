# 按硬件架构与编译器族 FIRMWARE_COMPILER_FAMILY 路由 FreeRTOS 端口描述脚本。
if(BSP_CPU_ARCHITECTURE STREQUAL "arm")
    set(nomados_port_script "${CMAKE_CURRENT_LIST_DIR}/arm/cortex_m/${FIRMWARE_COMPILER_FAMILY}/port.cmake")
else()
    set(nomados_port_script "${CMAKE_CURRENT_LIST_DIR}/${BSP_CPU_ARCHITECTURE}/${FIRMWARE_COMPILER_FAMILY}/port.cmake")
endif()

if(NOT EXISTS "${nomados_port_script}")
    message(FATAL_ERROR
        "FreeRTOS port is not implemented for architecture='${BSP_CPU_ARCHITECTURE}', "
        "family='${FIRMWARE_COMPILER_FAMILY}' (toolchain='${FIRMWARE_TOOLCHAIN}')")
endif()
include("${nomados_port_script}")
