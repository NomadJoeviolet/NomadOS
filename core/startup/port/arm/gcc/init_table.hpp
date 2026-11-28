#pragma once

#include "NomadOS/core/startup/init_hooks.hpp"

// GNU 链接脚本收集的初始化表：KEEP(*(SORT_BY_NAME(.nomados_init.*)))。
// 其他工具链（如 armclang 的 Image$$ER_NOMADOS_INIT$$Base/Limit）在各自 port 目录提供同宏绑定。
extern "C" {
extern const os::detail::InitEntry __nomados_init_start[];
extern const os::detail::InitEntry __nomados_init_end[];
}

#define NOMADOS_INIT_TABLE_BEGIN __nomados_init_start
#define NOMADOS_INIT_TABLE_END   __nomados_init_end
