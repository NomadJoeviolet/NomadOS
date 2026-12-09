#pragma once

#include "BSP/interface/peripheral/backend.hpp"

namespace os::peripheral::common {

// 按物理控制器键唯一标记硬件归属，在 init() 期拦截多 LogicalId 别名或 UART/USRT 跨角色复用同一实例。
template<bsp::PhysicalResourceKey Key>
struct ResourceOwner {
    inline static bool claimed{false};
};

} // namespace os::peripheral::common
