#pragma once
// Windows process diagnostics. Peaks are process-lifetime high-water
// marks, NOT isolated per-candidate memory or an allocation guarantee.
#include <cstdint>
#include <optional>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif
namespace rgsml::app::offline {
struct ProcessMemoryObservation final {
    std::uint64_t working_set{},peak_working_set{},private_commit{},peak_pagefile_usage{};
};
[[nodiscard]] inline std::optional<ProcessMemoryObservation>
observe_process_memory() noexcept {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb=sizeof(counters);
    if(!K32GetProcessMemoryInfo(GetCurrentProcess(),
        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),sizeof(counters)))return {};
    return ProcessMemoryObservation{counters.WorkingSetSize,counters.PeakWorkingSetSize,
        counters.PrivateUsage,counters.PeakPagefileUsage};
#else
    return {};
#endif
}
} // namespace rgsml::app::offline
