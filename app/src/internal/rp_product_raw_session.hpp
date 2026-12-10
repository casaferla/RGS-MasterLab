#pragma once
#include "rp_raw_allocation_coordinator.hpp"
#include <rgsml/audio/source_resource.hpp>

namespace rgsml::app::internal {
// Explicit development Product retention mode, NOT default or global
// allocation authority. M18 still owns actual SOURCE mutation. Fresh OS
// samples and conservative margins are not hard allocation guarantees.
// Independent worker ledgers remain; measure actual process overhead
// and resource coexistence before enabling by default.
class RpProductRawSession final {
public:
    using Ledger=offline::ResourceLedger;
    static constexpr Ledger::Bytes phase_extra_margin=64ULL*1024*1024;
    static constexpr Ledger::Bytes max_decode_payload=(4096ULL+256ULL)*2*8;
    explicit RpProductRawSession(bool publishToWorkers=false):coordinator_(ledger_),
        ready_(ledger_.begin(1)),publishToWorkers_(publishToWorkers){}
    // Main is the only publisher, for the full Product process lifetime.
    // No destructor resets the margin while external owners could survive.
    [[nodiscard]] core::Status preflight(const audio::SourceResource& source,
        std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_)
            return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_RAW_SESSION_WRONG_OWNER_THREAD"});
        const auto& info=source.wav_info();
        constexpr auto scratch=2*phase_extra_margin+max_decode_payload;
        const bool admitted=ready_&&coordinator_.preflight(info.frame_count(),info.audio_format().channel_layout(),
                {scratch,scratch},observation,now);
        publish();
        if(!admitted)
            return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_RAW_SOURCE_PREFLIGHT_REFUSED"});
        return core::Status::success();
    }
    [[nodiscard]] core::Status preflight_current(const audio::SourceResource& source,bool idle)
    {
        const auto sample=offline::current_resource_sample_unadjusted(idle);
        return preflight(source,sample,Ledger::Clock::now());
    }
    [[nodiscard]] RpPcmLease acquire(
        const AuditionSourceSelector::RawAllocationRequest& request,
        std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!ready_)return {};
        auto lease=coordinator_.acquire(request,Ledger::Envelope{phase_extra_margin,phase_extra_margin},
            observation,now);
        publish(); // before the caller can allocate or dispatch a worker
        return lease;
    }
    // A companion adds private stack/scratch overhead, not another full
    // PCM. Charge it to the same replacement reservation before dispatch.
    // These conservative margins are provisional estimates, not measured
    // allocation bounds; if a requested pair cannot fit, refuse the job.
    [[nodiscard]] RpPcmLease acquire_dc_repair(
        const AuditionSourceSelector::RawAllocationRequest& request,
        bool companion,std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!ready_||
           request.phase!=RpPcmPhase::before_prepared_replacement)return {};
        const auto margin=phase_extra_margin*(companion?2U:1U);
        auto lease=coordinator_.acquire(request,Ledger::Envelope{margin,margin},observation,now);
        publish();
        return lease;
    }
    // Bounded scratch estimate, not measured RSS. Independent channel
    // jobs share the existing RP ledger, including retained PCM owners.
    [[nodiscard]] RpPcmLease acquire_diagnostic_scratch(std::size_t probes,
        std::uint32_t lanes,std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!ready_||!probes||lanes<1U||lanes>2U)return {};
        constexpr auto max=(std::numeric_limits<Ledger::Bytes>::max)();
        const auto margin=phase_extra_margin*lanes;
        if(probes>(max-margin)/128U)return {};
        const auto bytes=margin+static_cast<Ledger::Bytes>(probes)*128U;
        auto lease=coordinator_.acquire_scratch({bytes,bytes},observation,now);
        publish();
        return lease;
    }
    struct ReopenPair final {
        RpPcmLease raw,prepared;
    };
    // Two distinct fresh observations, one ledger and two retained leases.
    // No PCM may be allocated until BOTH reservations are live. If the
    // second admission fails, retire the unused first charge immediately.
    [[nodiscard]] std::optional<ReopenPair> acquire_reopen_pair(
        const AuditionSourceSelector::RawAllocationRequest& raw,
        const AuditionSourceSelector::RawAllocationRequest& prepared,
        std::optional<Ledger::Sample> rawSample,Ledger::Clock::time_point rawNow,
        std::optional<Ledger::Sample> preparedSample,Ledger::Clock::time_point preparedNow)
    {
        if(std::this_thread::get_id()!=owner_||!ready_||
           raw.phase!=RpPcmPhase::before_source_decode||
           prepared.phase!=RpPcmPhase::before_prepared_replacement||
           !raw.selector_source_epoch||raw.selector_source_epoch!=prepared.selector_source_epoch||
           raw.format!=prepared.format||raw.frames!=prepared.frames||
           !raw.resource.same_resource_identity(prepared.resource)||
           !raw.resource.permissions().can_read()||!prepared.resource.permissions().can_read()||
           !rawSample||!preparedSample||preparedSample->at<=rawSample->at||
           preparedNow<rawNow)return {};
        auto first=acquire(raw,rawSample,rawNow);
        if(!first)return {};
        auto second=acquire(prepared,preparedSample,preparedNow);
        if(!second){
            first.reset();
            (void)collect();
            return {};
        }
        return ReopenPair{std::move(first),std::move(second)};
    }
    [[nodiscard]] RpPcmLease acquire_current(
        const AuditionSourceSelector::RawAllocationRequest& request,bool idle)
    {
        const auto sample=offline::current_resource_sample_unadjusted(idle);
        return acquire(request,sample,Ledger::Clock::now());
    }
    [[nodiscard]] std::size_t collect() noexcept{
        if(std::this_thread::get_id()!=owner_)return 0;
        const auto n=coordinator_.collect();publish();return n;
    }
    [[nodiscard]] std::size_t outstanding()const noexcept{return ledger_.outstanding();}
    // Owner-thread diagnostic only: reports charged envelopes, not RSS.
    [[nodiscard]] std::optional<Ledger::Envelope> charged_for_owner()const noexcept {
        if(std::this_thread::get_id()!=owner_)return {};
        return ledger_.charged();
    }
private:
    Ledger ledger_;
    RpRawAllocationCoordinator coordinator_;
    bool ready_;
    const bool publishToWorkers_;
    const std::thread::id owner_=std::this_thread::get_id();
    void publish() const noexcept {
        if(publishToWorkers_)offline::publish_product_rp_retained_margin(ledger_.charged());
    }
};
} // namespace rgsml::app::internal
