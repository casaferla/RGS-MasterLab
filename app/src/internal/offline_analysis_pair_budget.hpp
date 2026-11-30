#pragma once
// Qualification-only resource estimate for a second analysis of an
// immutable full PCM. No claim of measured scratch/sidecar bounds.
#include "offline_resource_sample.hpp"
namespace rgsml::app::offline {
[[nodiscard]] inline std::optional<ResourceLedger::Envelope>
analysis_pair_qualification_envelope(std::uint64_t frames,std::uint64_t channels) noexcept {
    using B=ResourceLedger::Bytes;
    constexpr B extra=256ULL*1024ULL*1024ULL;
    constexpr B limit=std::numeric_limits<B>::max();
    if(!frames||(channels!=1&&channels!=2)||
       frames>(limit-extra)/(channels*sizeof(double)*4))return {};
    const B bytes=frames*channels*sizeof(double)*4+extra;
    return ResourceLedger::Envelope{bytes,bytes};
}
// Two cold full-candidate lanes (including retained joined PCM).
// Conservative qualification heuristic, not a measured allocation bound.
[[nodiscard]] inline std::optional<ResourceLedger::Envelope>
candidate_pair_qualification_envelope(std::uint64_t frames,std::uint64_t channels) noexcept {
    const auto single=analysis_pair_qualification_envelope(frames,channels);
    if(!single||single->ram>std::numeric_limits<ResourceLedger::Bytes>::max()/2||
       single->commit>std::numeric_limits<ResourceLedger::Bytes>::max()/2)return {};
    return ResourceLedger::Envelope{single->ram*2,single->commit*2};
}
} // namespace rgsml::app::offline
