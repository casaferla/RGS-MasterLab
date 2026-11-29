#pragma once
// Windows offline resource sample. Process commit headroom is the
// smaller of system and process limit reported by GlobalMemoryStatusEx.
// Not a guarantee of future allocations; no guessed Linux commit.
#include "offline_resource_ledger.hpp"
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace rgsml::app::offline {
struct MemoryHeadroom final {
    ResourceLedger::Bytes total_ram{},available_ram{},commit_limit{},available_commit{};
};
[[nodiscard]] inline std::optional<MemoryHeadroom> current_memory_headroom() noexcept {
#if defined(_WIN32)
    MEMORYSTATUSEX m{};
    m.dwLength=sizeof(m);
    if(!GlobalMemoryStatusEx(&m)||!m.ullTotalPhys||!m.ullTotalPageFile||
       m.ullAvailPhys>m.ullTotalPhys||m.ullAvailPageFile>m.ullTotalPageFile)return {};
    return MemoryHeadroom{m.ullTotalPhys,m.ullAvailPhys,m.ullTotalPageFile,m.ullAvailPageFile};
#else
    return {};
#endif
}
[[nodiscard]] inline std::optional<ResourceLedger::Sample> make_resource_sample(
    const MemoryHeadroom& m,ResourceLedger::Clock::time_point at,bool audio_healthy) noexcept {
    using B=ResourceLedger::Bytes;
    constexpr B gib=1024ULL*1024ULL*1024ULL;
    if(!m.total_ram||!m.commit_limit||m.available_ram>m.total_ram||
       m.available_commit>m.commit_limit)return {};
    // Avoid overflow in 15 percent calculation, rounding downward by at most one byte.
    const auto ram15=m.total_ram/100*15+(m.total_ram%100)*15/100;
    return ResourceLedger::Sample{at,{m.available_ram,m.available_commit},
        {std::max(gib,ram15),std::max(gib,m.commit_limit/10)},audio_healthy};
}
[[nodiscard]] inline std::optional<ResourceLedger::Sample> current_resource_sample(
    bool audio_healthy) noexcept {
    const auto at=ResourceLedger::Clock::now();
    const auto m=current_memory_headroom();
    return m?make_resource_sample(*m,at,audio_healthy):std::nullopt;
}
} // namespace rgsml::app::offline
