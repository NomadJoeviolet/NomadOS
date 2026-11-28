#pragma once

namespace os::detail {
// 启动模块内部使用；实现由构建选择的工具链 port 提供。
void initializeCpp() noexcept;
}
