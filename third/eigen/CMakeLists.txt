cmake_minimum_required(VERSION 3.22)

project(eigen LANGUAGES CXX)

add_library(${PROJECT_NAME} INTERFACE)

# Eigen 为头文件库，仅向使用者传递包含目录。
target_include_directories(${PROJECT_NAME} SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
