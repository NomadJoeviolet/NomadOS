#pragma once

#include <freertos_layout.hpp>

namespace os::rtos::platform::freertos::common {
struct CriticalState { bool useSavedMask{}; layout::CriticalMask savedMask{}; };
void enterCritical(CriticalState&) noexcept;
void exitCritical(CriticalState&) noexcept;
class CriticalGuard {
public:
    CriticalGuard() noexcept { enterCritical(state_); }
    ~CriticalGuard() noexcept { exitCritical(state_); }
    CriticalGuard(const CriticalGuard&) = delete;
    CriticalGuard& operator=(const CriticalGuard&) = delete;
private:
    CriticalState state_{};
};
}
