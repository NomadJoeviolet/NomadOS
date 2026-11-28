#pragma once

#include <cstddef>
#include "BSP/interface/peripheral/backend.hpp"

namespace os::peripheral::common {

// 按物理控制器键唯一绑定归属端口，拦截多 LogicalId 别名或跨角色复用同一硬件实例。
template<bsp::PhysicalResourceKey Key>
struct ResourceOwner {
    inline static bsp::Peripheral kind{};
    inline static std::size_t logical_id{};

    [[nodiscard]] static bool canClaim(bsp::Peripheral p, std::size_t id) noexcept {
        return id != 0u && (logical_id == 0u || (kind == p && logical_id == id));
    }

    [[nodiscard]] static bool owns(bsp::Peripheral p, std::size_t id) noexcept {
        return id != 0u && kind == p && logical_id == id;
    }

    static void claim(bsp::Peripheral p, std::size_t id) noexcept {
        kind = p;
        logical_id = id;
    }
};

} // namespace os::peripheral::common
