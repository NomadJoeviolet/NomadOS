cmake_minimum_required(VERSION 3.16)
project(units VERSION 3.6.1 LANGUAGES CXX)

# 随库保留头文件目标；已移除上游测试、示例、文档和安装打包入口。
add_library(units INTERFACE)
add_library(units::units ALIAS units)
target_include_directories(units INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(units INTERFACE cxx_std_23)

option(UNITS_DISABLE_IOSTREAM "Disable iostream support" OFF)
option(UNITS_DISABLE_FORMAT "Disable std::format / std::print support" OFF)
option(UNITS_DISABLE_STRING "Disable string support" OFF)

if(UNITS_DISABLE_IOSTREAM)
    target_compile_definitions(units INTERFACE UNIT_LIB_DISABLE_IOSTREAM)
endif()
if(UNITS_DISABLE_FORMAT)
    target_compile_definitions(units INTERFACE UNIT_LIB_DISABLE_FORMAT)
endif()
if(UNITS_DISABLE_STRING)
    target_compile_definitions(units INTERFACE UNIT_LIB_DISABLE_STRING)
endif()
