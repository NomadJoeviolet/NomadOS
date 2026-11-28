#include "NomadOS/core/startup/cxx_init.hpp"

extern "C" void __libc_init_array();

namespace os::detail {

void initializeCpp() noexcept {
    // 沿用工具链的 preinit/init_array 处理，不自行枚举或重复调用构造函数。
    __libc_init_array();
}

} // namespace os::detail
