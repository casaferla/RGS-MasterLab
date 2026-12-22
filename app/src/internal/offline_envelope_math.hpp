#pragma once
#include "offline_resource_ledger.hpp"
namespace rgsml::app::offline {
[[nodiscard]] inline std::optional<ResourceLedger::Envelope> add_envelopes(
    ResourceLedger::Envelope a,ResourceLedger::Envelope b) noexcept {
    constexpr auto max=(std::numeric_limits<ResourceLedger::Bytes>::max)();
    if(b.ram>max-a.ram||b.commit>max-a.commit)return {};
    return ResourceLedger::Envelope{a.ram+b.ram,a.commit+b.commit};
}
[[nodiscard]] inline std::optional<ResourceLedger::Envelope> pcm_envelope(
    std::uint64_t frames,std::uint32_t channels,std::uint32_t bytes_per_sample,
    std::uint32_t copies) noexcept {
    constexpr auto max=(std::numeric_limits<ResourceLedger::Bytes>::max)();
    if(!frames||!channels||!bytes_per_sample||!copies)return {};
    std::uint64_t bytes=frames;
    for(const auto factor:{channels,bytes_per_sample,copies}){
        if(bytes>max/factor)return {};
        bytes*=factor;
    }
    return ResourceLedger::Envelope{bytes,bytes};
}
} // namespace rgsml::app::offline
