#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

// 基于 github@archibate 的 Signal 实现，按 NomadOS 的 C++20 环境整理。
// 原参考：https://www.bilibili.com/video/BV1nf421B7Wk/
namespace os {

enum class CallbackResult { kKeep, kErase };

struct OneShotT {
    explicit constexpr OneShotT() = default;
};
inline constexpr OneShotT kOneShot{};

// 显式写成 NShot_t{次数}，与普通成员函数绑定区分。
enum class NShot_t : std::size_t {};

namespace detail {

template<class Self>
std::shared_ptr<Self> lockIfWeak(const std::weak_ptr<Self>& self) {
    return self.lock();
}

template<class Self>
const Self& lockIfWeak(const Self& self) {
    return self;
}

template<class Self, class MemFn>
auto bindMember(Self self, MemFn member) {
    return [self = std::move(self), member](auto&&... args) {
        // weak_ptr 锁定后的 shared_ptr 保留到调用结束；其他指针直接借用。
        const auto& ptr = lockIfWeak(self);
        if (ptr == nullptr) return CallbackResult::kErase;
        std::invoke(member, *ptr, std::forward<decltype(args)>(args)...);
        return CallbackResult::kKeep;
    };
}

template<class Self, class MemFn>
auto bindMember(Self self, MemFn member, OneShotT) {
    return [self = std::move(self), member](auto&&... args) {
        const auto& ptr = lockIfWeak(self);
        if (ptr != nullptr) {
            std::invoke(member, *ptr, std::forward<decltype(args)>(args)...);
        }
        return CallbackResult::kErase;
    };
}

template<class Self, class MemFn>
auto bindMember(Self self, MemFn member, NShot_t count) {
    return [self = std::move(self), member,
            remaining = static_cast<std::size_t>(count)](auto&&... args) mutable {
        if (remaining == 0) return CallbackResult::kErase;
        const auto& ptr = lockIfWeak(self);
        if (ptr == nullptr) return CallbackResult::kErase;
        std::invoke(member, *ptr, std::forward<decltype(args)>(args)...);
        return --remaining == 0 ? CallbackResult::kErase : CallbackResult::kKeep;
    };
}

} // namespace detail

// 按注册顺序同步广播，不依赖 BSP 或 RTOS。
// std::function 的回调须可复制；vector 和回调可能分配、释放动态内存。
// 调用方负责串行访问；回调期间不得连接新回调、递归 emit、赋值或销毁本 Signal。
template<class... T>
class Signal {
    using Callback = std::function<CallbackResult(T...)>;
    std::vector<Callback> callbacks_;

public:
    // 普通回调持续保留；返回 CallbackResult 的回调可以请求移除自己。
    template<class Func>
    void connect(Func callback) {
        if constexpr (std::is_invocable_r_v<CallbackResult, Func&, T...>) {
            callbacks_.push_back(std::move(callback));
        } else {
            callbacks_.push_back([callback = std::move(callback)](T... args) mutable {
                std::invoke(callback, std::forward<T>(args)...);
                return CallbackResult::kKeep;
            });
        }
    }

    // 支持裸指针、shared_ptr、weak_ptr；裸指针的对象寿命由调用方保证。
    // 可附加 kOneShot 或 NShot_t{n}，不附加时持续订阅；成员函数返回值被忽略。
    template<class Self, class MemFn, class... Tag>
    void connect(Self self, MemFn member, Tag... tag) {
        callbacks_.push_back(detail::bindMember(std::move(self), member, tag...));
    }

    void emit(T... args) {
        for (auto it = callbacks_.begin(); it != callbacks_.end();) {
            // 每个订阅者都收到完整参数：值参数分别复制，引用参数保持引用。
            // 这里不能 forward，否则前一个订阅者可能移走后一个需要的数据。
            if ((*it)(args...) == CallbackResult::kErase) {
                it = callbacks_.erase(it);
            } else {
                ++it;
            }
        }
    }
};

} // namespace os
