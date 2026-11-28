cmake_minimum_required(VERSION 3.16)

# 版本直接读取随库保存的文件，不查询外层工程的 Git 仓库。
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/version.txt" ETL_VERSION LIMIT_COUNT 1)
project(etl VERSION ${ETL_VERSION} LANGUAGES CXX)

add_library(etl INTERFACE)
add_library(etl::etl ALIAS etl)

option(NO_SYSTEM_INCLUDE "Do not include ETL with -isystem" OFF)
if(NO_SYSTEM_INCLUDE)
    target_include_directories(etl INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
else()
    target_include_directories(etl SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
endif()
