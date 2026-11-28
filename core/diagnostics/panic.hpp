#pragma once

namespace os {
// 不依赖全局对象的失败出口。应用可提供同签名强定义，不得返回。
[[noreturn]] void panic(const char* reason) noexcept;
}
