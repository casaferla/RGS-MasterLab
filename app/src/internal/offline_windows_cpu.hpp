#pragma once
#include "offline_cpu_sample.hpp"
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace rgsml::app::offline {
[[nodiscard]] inline std::optional<CpuCounters> current_cpu_counters() noexcept {
#if defined(_WIN32)
    // GetSystemTimes is scoped to the primary processor group on systems
    // above 64 logical CPUs. Until group-aware sampling is qualified, deny
    // optional concurrency there instead of extrapolating misleading data.
    if(GetActiveProcessorGroupCount()!=1)return {};
    const auto active=GetActiveProcessorCount(0);
    if(!active)return {};
    FILETIME idle{},kernel{},user{};
    const auto at=CpuClock::now();
    if(!GetSystemTimes(&idle,&kernel,&user))return {};
    const auto ticks=[](FILETIME t)->std::uint64_t {
        return (static_cast<std::uint64_t>(t.dwHighDateTime)<<32U)|t.dwLowDateTime;
    };
    return CpuCounters{at,ticks(idle),ticks(kernel),ticks(user),static_cast<std::uint32_t>(active)};
#else
    return {};
#endif
}
} // namespace rgsml::app::offline
