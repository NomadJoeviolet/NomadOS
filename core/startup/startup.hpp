#pragma once

namespace os {

using HardwareInit = void (*)() noexcept;

// 仅由 main 调用一次；在启动线程中构造 C++ 对象，全部初始化完成后放行工作线程。
[[noreturn]] void start(HardwareInit initCore, HardwareInit initPeripherals) noexcept;

} // namespace os
