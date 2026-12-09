#pragma once
#include "rp_pcm_memory_policy.hpp"
#include "offline_resource_sample.hpp"

namespace rgsml::app::internal {

// Owner-side phase reservation, using the caller's existing resource ledger.
// A fresh OS sample already accounts for resident PCM. Charge only NEW PCM
// plus explicitly estimated scratch; existing ledger charges remain visible.
// This is a logical admission, not an OS allocation or publication guarantee.
// Caller must abandon an unused reservation, or materialize/retire/release
// according to the actual allocation lifetime. No independent ledger here.
struct RpPcmPhaseReservation final {
    RpPcmMemoryProjection projection;
    offline::ResourceLedger::Envelope charged_bytes;
    offline::ResourceLedger::Ticket ticket;
};

[[nodiscard]] inline std::optional<RpPcmPhaseReservation> reserve_rp_pcm_phase(
    offline::ResourceLedger& ledger, core::FrameCount frames,
    audio::ChannelLayout layout, RpPcmPhase phase,
    std::optional<offline::ResourceLedger::Envelope> scratch,
    std::optional<offline::ResourceLedger::Sample> observation,
    offline::ResourceLedger::Clock::time_point now)
{
    using B=offline::ResourceLedger::Bytes;
    using K=audio::MonitoringMemoryAdviceKind;
    if(!observation||!scratch||!ledger.sample(*observation,now)||
       !observation->audio_healthy)return {};
    const auto already=ledger.charged();
    // Conservative scalar advisory uses the larger outstanding charge
    // and scratch requirement. The ledger independently checks each axis.
    const auto prior=std::max(already.ram,already.commit);
    const auto extra=std::max(scratch->ram,scratch->commit);
    constexpr auto max=(std::numeric_limits<B>::max)();
    if(extra>max-prior)return {};
    const audio::MonitoringMemoryObservation mem{
        observation->available.ram,observation->available.commit,prior+extra};
    auto p=project_rp_pcm_memory(frames,layout,phase,mem);
    if(!p|| (p.value()->kind!=K::RECOMMENDED_MEMORY_ONLY&&
             p.value()->kind!=K::CAUTION_LIMITED_HEADROOM))return {};
    const auto bytes=p.value()->new_native_pcm_bytes;
    if(scratch->ram>max-bytes||scratch->commit>max-bytes)return {};
    const offline::ResourceLedger::Envelope need{bytes+scratch->ram,bytes+scratch->commit};
    auto ticket=ledger.reserve(need,now);
    if(!ticket)return {};
    return RpPcmPhaseReservation{*p.value(),need,*ticket};
}

} // namespace rgsml::app::internal
