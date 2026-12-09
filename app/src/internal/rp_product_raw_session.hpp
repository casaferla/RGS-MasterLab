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
    RpProductRawSession():coordinator_(ledger_),ready_(ledger_.begin(1)){}
    [[nodiscard]] core::Status preflight(const audio::SourceResource& source,
        std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        const auto& info=source.wav_info();
        constexpr auto scratch=2*phase_extra_margin+max_decode_payload;
        if(!ready_||!coordinator_.preflight(info.frame_count(),info.audio_format().channel_layout(),
                {scratch,scratch},observation,now))
            return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_RAW_SOURCE_PREFLIGHT_REFUSED"});
        return core::Status::success();
    }
    [[nodiscard]] core::Status preflight_current(const audio::SourceResource& source,bool idle)
    {
        const auto sample=offline::current_resource_sample(idle);
        return preflight(source,sample,Ledger::Clock::now());
    }
    [[nodiscard]] RpPcmLease acquire(
        const AuditionSourceSelector::RawAllocationRequest& request,
        std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(!ready_)return {};
        return coordinator_.acquire(request,Ledger::Envelope{phase_extra_margin,phase_extra_margin},
            observation,now);
    }
    [[nodiscard]] RpPcmLease acquire_current(
        const AuditionSourceSelector::RawAllocationRequest& request,bool idle)
    {
        const auto sample=offline::current_resource_sample(idle);
        return acquire(request,sample,Ledger::Clock::now());
    }
    [[nodiscard]] std::size_t collect() noexcept{return coordinator_.collect();}
    [[nodiscard]] std::size_t outstanding()const noexcept{return ledger_.outstanding();}
private:
    Ledger ledger_;
    RpRawAllocationCoordinator coordinator_;
    bool ready_;
};
} // namespace rgsml::app::internal
