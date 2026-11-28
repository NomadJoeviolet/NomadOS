# 使用各库精简后的构建入口；普通变量只在本目录及子目录生效。
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(UNITS_DISABLE_IOSTREAM ON)
add_subdirectory(units)
target_compile_definitions(units INTERFACE UNIT_LIB_DEFAULT_TYPE=float)
# 使用库目标导出的路径，将第三方头标为系统头；工程自身仍保留严格警告。
get_target_property(units_include_directories units INTERFACE_INCLUDE_DIRECTORIES)
set_property(TARGET units APPEND PROPERTY INTERFACE_SYSTEM_INCLUDE_DIRECTORIES
    "${units_include_directories}")

add_subdirectory(etl)
target_compile_definitions(etl INTERFACE ETL_CHECK_PUSH_POP ETL_NO_PROFILE_HEADER)

add_subdirectory(eigen)
