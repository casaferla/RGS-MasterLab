#pragma once
#include "audition_source_selector.hpp"
#include "rp_pcm_lifetime_tracker.hpp"

namespace rgsml::app::internal {

// Actual selector lease provider. The caller supplies the owner ledger,
// fresh observations and explicit non-payload scratch/concurrency reserve.
// No application-wide authority is fabricated here. Existing live ledger
// charges may conservatively overlap fresh OS residency measurements.
class RpRawAllocationCoordinator final {
public:
    using Ledger=offline::ResourceLedger;
    explicit RpRawAllocationCoordinator(Ledger& ledger) noexcept
        : ledger_(ledger),tracker_(ledger),owner_(std::this_thread::get_id()){}
    [[nodiscard]] RpPcmLease acquire(
        const AuditionSourceSelector::RawAllocationRequest& request,
        std::optional<Ledger::Envelope> otherScratch,
        std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!otherScratch)return {};
        (void)tracker_.collect();
        const auto known=request.known_phase_payload_scratch_bytes;
        constexpr auto max=(std::numeric_limits<Ledger::Bytes>::max)();
        if(known>max-otherScratch->ram||known>max-otherScratch->commit)return {};
        const Ledger::Envelope scratch{known+otherScratch->ram,known+otherScratch->commit};
        const auto phase=request.phase==RpPcmPhase::before_source_decode?
            RpPcmPhase::before_raw_decode_only:request.phase;
        if(phase!=RpPcmPhase::before_raw_decode_only&&phase!=RpPcmPhase::decoded_raw_resident&&
           phase!=RpPcmPhase::before_prepared_replacement)return {};
        // Before decode, retain the original two-buffer feasibility quote
        // as a conservative early refusal, then reserve only the RAW owner.
        if(phase==RpPcmPhase::before_raw_decode_only){
            if(!observation)return {};
            const auto prior=ledger_.charged();
            const auto used=std::max(prior.ram,prior.commit);
            const auto extra=std::max(scratch.ram,scratch.commit);
            if(extra>max-used)return {};
            const auto quote=project_rp_pcm_memory(request.frames,request.format.channel_layout(),
                RpPcmPhase::before_source_decode,{observation->available.ram,
                    observation->available.commit,used+extra});
            using Kind=audio::MonitoringMemoryAdviceKind;
            if(!quote||(quote.value()->kind!=Kind::CAUTION_LIMITED_HEADROOM&&
                        quote.value()->kind!=Kind::RECOMMENDED_MEMORY_ONLY)){
                // Do not hide a fresh pressure observation from the shared
                // ledger merely because the more conservative quote failed.
                (void)ledger_.sample(*observation,now);
                return {};
            }
        }
        const auto reservation=reserve_rp_pcm_phase(ledger_,request.frames,
            request.format.channel_layout(),phase,scratch,observation,now);
        return reservation?tracker_.adopt(*reservation,now):RpPcmLease{};
    }
    // Scratch-only admission for immutable diagnostic jobs. The same
    // ledger/tracker accounts for retained PCM and the actual worker
    // lifetime; do not pretend a diagnostic allocates another full PCM.
    [[nodiscard]] RpPcmLease acquire_scratch(Ledger::Envelope need,
        std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!observation||
           !ledger_.sample(*observation,now)||!observation->audio_healthy)return {};
        (void)tracker_.collect();
        const auto ticket=ledger_.reserve(need,now);
        return ticket?tracker_.adopt_ticket(*ticket,now):RpPcmLease{};
    }
    // Nonallocating quote: account for existing snapshot owners and
    // both OS reserve axes before changing SOURCE identity.
    [[nodiscard]] bool preflight(core::FrameCount frames,audio::ChannelLayout layout,
        Ledger::Envelope scratch,std::optional<Ledger::Sample> observation,
        Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!observation)return false;
        (void)tracker_.collect();
        if(!ledger_.sample(*observation,now)||!observation->audio_healthy)return false;
        const auto prior=ledger_.charged();
        const auto used=std::max(prior.ram,prior.commit);
        const auto extra=std::max(scratch.ram,scratch.commit);
        constexpr auto max=(std::numeric_limits<Ledger::Bytes>::max)();
        if(extra>max-used)return false;
        const auto p=project_rp_pcm_memory(frames,layout,RpPcmPhase::before_source_decode,
            {observation->available.ram,observation->available.commit,used+extra});
        using Kind=audio::MonitoringMemoryAdviceKind;
        if(!p||(p.value()->kind!=Kind::CAUTION_LIMITED_HEADROOM&&
                p.value()->kind!=Kind::RECOMMENDED_MEMORY_ONLY))return false;
        const auto bytes=p.value()->new_native_pcm_bytes;
        if(scratch.ram>max-bytes||scratch.commit>max-bytes)return false;
        return ledger_.max_admissible_lanes({bytes+scratch.ram,bytes+scratch.commit},1,now)==1;
    }
    // Real Windows observation adapter; caller still attests idle audio
    // and accounts for non-payload scratch and other unreserved work.
    [[nodiscard]] RpPcmLease acquire_current(
        const AuditionSourceSelector::RawAllocationRequest& request,
        std::optional<Ledger::Envelope> otherScratch,bool audioHealthy)
    {
        if(std::this_thread::get_id()!=owner_)return {};
        const auto observation=offline::current_resource_sample(audioHealthy);
        return acquire(request,otherScratch,observation,Ledger::Clock::now());
    }
    [[nodiscard]] std::size_t collect() noexcept{return tracker_.collect();}
private:
    Ledger& ledger_;
    RpPcmLifetimeTracker tracker_;
    const std::thread::id owner_;
};

} // namespace rgsml::app::internal
