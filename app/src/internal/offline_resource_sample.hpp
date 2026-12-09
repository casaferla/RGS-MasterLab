#pragma once
// Windows offline resource sample. Process commit headroom is the
// smaller of system and process limit reported by GlobalMemoryStatusEx.
// Not a guarantee of future allocations; no guessed Linux commit.
#include "offline_resource_ledger.hpp"
#include <atomic>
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
// Conservatively reserve retained optional PCM cache envelope in
// addition to the live OS headroom. It may double-charge resident PCM:
// the unobserved part of its estimated envelope is not known exactly.
// This is an inter-ledger safety margin, not global allocation accounting.
[[nodiscard]] inline std::optional<ResourceLedger::Sample> with_retained_envelope(
    ResourceLedger::Sample sample,ResourceLedger::Envelope retained) noexcept {
    using B=ResourceLedger::Bytes;
    if(retained.ram>(std::numeric_limits<B>::max)()-sample.reserve.ram||
       retained.commit>(std::numeric_limits<B>::max)()-sample.reserve.commit)return {};
    sample.reserve.ram+=retained.ram;
    sample.reserve.commit+=retained.commit;
    return sample;
}
// Process-local, single Product GUI-owner publication. Workers only read
// a conservative scalar max(RAM,commit); one atomic gives a coherent pair.
// Includes retained old snapshots until actual destruction. Zero in legacy
// mode. This is an inter-ledger margin, not a shared global allocation ledger.
inline std::atomic<ResourceLedger::Bytes> product_rp_retained_margin{0};
inline void publish_product_rp_retained_margin(ResourceLedger::Envelope charged) noexcept {
    product_rp_retained_margin.store(std::max(charged.ram,charged.commit),
        std::memory_order_release);
}
[[nodiscard]] inline std::optional<ResourceLedger::Sample> apply_product_rp_retained_margin(
    ResourceLedger::Sample sample) noexcept {
    const auto bytes=product_rp_retained_margin.load(std::memory_order_acquire);
    return with_retained_envelope(sample,{bytes,bytes});
}
// The RP owner has its own live charges in its ledger already. Do not
// add its publication again when taking its own observations.
[[nodiscard]] inline std::optional<ResourceLedger::Sample> current_resource_sample_unadjusted(
    bool audio_healthy) noexcept {
    const auto at=ResourceLedger::Clock::now();
    const auto m=current_memory_headroom();
    return m?make_resource_sample(*m,at,audio_healthy):std::nullopt;
}
[[nodiscard]] inline std::optional<ResourceLedger::Sample> current_resource_sample(
    bool audio_healthy) noexcept {
    const auto sample=current_resource_sample_unadjusted(audio_healthy);
    return sample?apply_product_rp_retained_margin(*sample):std::nullopt;
}
} // namespace rgsml::app::offline
