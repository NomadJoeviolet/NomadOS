#pragma once

#include "NomadOS/rtos/interface/critical_section/backend_concept.hpp"
#include "NomadOS/rtos/interface/backend.hpp"
#include <rtos_platform.hpp>
#include <critical_section/critical_section_backend.hpp>

namespace os::rtos {
// Short nonblocking task/ISR scope; only RTOS syscall-priority interrupts are masked.
class CriticalSection {
    using Implementation = interface::Backend<platform::Active, interface::Resource::criticalSection>;
    static_assert(interface::CriticalSectionBackend<Implementation>);
public:
    CriticalSection() noexcept { Implementation::enter(storage_); }
    ~CriticalSection() noexcept { Implementation::exit(storage_); }
    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;
    CriticalSection(CriticalSection&&) = delete;
    CriticalSection& operator=(CriticalSection&&) = delete;
private:
    Implementation::Storage storage_{};
};
}
