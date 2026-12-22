#pragma once
#include "rp_raw_allocation_coordinator.hpp"
#include "offline_processing_profile.hpp"
#include <rgsml/audio/source_resource.hpp>

namespace rgsml::app::internal {
// Guarded native Product RAW retention, including the ordinary EXE path.
// NOT global allocation or correction authority. M18 owns SOURCE mutation. Fresh OS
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
    // Explicit H1 scratch estimate; charge all simultaneous channel FFTs
    // and retained result bins to the same RP ledger. No new PCM owner.
    // 64 MiB per lane is the existing provisional non-payload margin,
    // not a measured OS allocation guarantee.
    [[nodiscard]] RpPcmLease acquire_dehum_h1_scratch(std::size_t support,
        std::size_t fftSize,std::size_t frequencies,std::size_t channels,
        bool companion,std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!ready_||support<3||
           fftSize<support||(fftSize&(fftSize-1))!=0||
           !frequencies||channels<1||channels>2)return {};
        using B=Ledger::Bytes;
        constexpr B max=(std::numeric_limits<B>::max)();
        // Window + windowed PCM, bit reversal, twiddles, complex output.
        constexpr B perFft=sizeof(std::size_t)+3*sizeof(double);
        if(fftSize>max/perFft||support>max/(2*sizeof(double))||
           frequencies>max/(sizeof(double)*(3*channels+1)))return {};
        const B fftBytes=static_cast<B>(fftSize)*perFft;
        const B windowBytes=static_cast<B>(support)*2*sizeof(double);
        const B resultBytes=static_cast<B>(frequencies)*sizeof(double)*(3*channels+1);
        const B lanes=companion?static_cast<B>(channels):1U;
        if(fftBytes>max-windowBytes||fftBytes+windowBytes>max-phase_extra_margin)return {};
        const B laneBytes=fftBytes+windowBytes+phase_extra_margin;
        if(laneBytes>(max-resultBytes)/lanes)return {};
        const B total=laneBytes*lanes+resultBytes;
        auto lease=coordinator_.acquire_diagnostic_scratch({total,total},observation,now);
        publish();
        return lease;
    }
    // GQ2 scratch reservation on the existing RP ledger. The input tap
    // and plan/profile owners are already retained by the caller. Count
    // two full planar buffers per simultaneous lane (including the
    // vector fill temporary), explicit gate scratch, retained receipts
    // and the existing provisional per-lane margin. Not measured RSS.
    class DehumGQScratch final {
    public:
        DehumGQScratch(const DehumGQScratch&)=delete;
        DehumGQScratch& operator=(const DehumGQScratch&)=delete;
        DehumGQScratch(DehumGQScratch&&) noexcept=default;
        DehumGQScratch& operator=(DehumGQScratch&&) noexcept=default;
        [[nodiscard]] bool covers(std::size_t frames,std::size_t channels,
            std::size_t plans,std::size_t lanes) const noexcept {
            return lease_&&frames==frames_&&channels==channels_&&plans==plans_&&
                lanes>0&&lanes<=lanes_;
        }
        [[nodiscard]] const RpPcmLease& lifetime()const noexcept{return lease_;}
        [[nodiscard]] Ledger::Bytes bytes()const noexcept{return bytes_;}
        [[nodiscard]] Ledger::Bytes retained_receipt_bytes()const noexcept{return retained_;}
    private:
        friend class RpProductRawSession;
        DehumGQScratch(RpPcmLease lease,std::size_t frames,std::size_t channels,
            std::size_t plans,std::size_t lanes,Ledger::Bytes bytes,Ledger::Bytes retained)
            :lease_(std::move(lease)),frames_(frames),channels_(channels),plans_(plans),
             lanes_(lanes),bytes_(bytes),retained_(retained){}
        RpPcmLease lease_;
        std::size_t frames_,channels_,plans_,lanes_;
        Ledger::Bytes bytes_,retained_;
    };
    [[nodiscard]] std::optional<DehumGQScratch> acquire_dehum_gq_scratch(
        std::size_t frames,std::size_t channels,std::size_t plans,std::size_t lanes,
        Ledger::Bytes gateScratchPerLane,Ledger::Bytes retainedReceiptBytes,
        std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!ready_||frames==0||
           channels<1||channels>2||plans==0||lanes==0||lanes>plans||
           lanes>offline::max_offline_lanes||retainedReceiptBytes==0)return {};
        using B=Ledger::Bytes;
        constexpr B max=(std::numeric_limits<B>::max)();
        const B perFrame=2*sizeof(double)*static_cast<B>(channels);
        if(frames>max/perFrame||gateScratchPerLane>max-phase_extra_margin)return {};
        const B payload=static_cast<B>(frames)*perFrame;
        const B extra=gateScratchPerLane+phase_extra_margin;
        if(payload>max-extra)return {};
        const B perLane=payload+extra;
        if(perLane>(max-retainedReceiptBytes)/lanes)return {};
        const B total=perLane*lanes+retainedReceiptBytes;
        auto lease=coordinator_.acquire_diagnostic_scratch({total,total},observation,now);
        publish();
        if(!lease)return {};
        return DehumGQScratch{std::move(lease),frames,channels,plans,lanes,total,retainedReceiptBytes};
    }
    // Separate AP2 charge: one full-origin candidate, its allocation
    // temporary and both monitoring arms. Already retained input and
    // GQ2 receipts are not charged twice. Conservative per-job margin.
    class DehumAP2Scratch final {
    public:
        DehumAP2Scratch(const DehumAP2Scratch&)=delete;
        DehumAP2Scratch& operator=(const DehumAP2Scratch&)=delete;
        DehumAP2Scratch(DehumAP2Scratch&&) noexcept=default;
        DehumAP2Scratch& operator=(DehumAP2Scratch&&)=delete;
        [[nodiscard]] bool covers(std::size_t frames,std::size_t channels,
            std::size_t listeningFrames)const noexcept{
            return lease_&&frames==frames_&&channels==channels_&&
                listeningFrames>0&&listeningFrames<=listening_;
        }
        [[nodiscard]] Ledger::Bytes bytes()const noexcept{return bytes_;}
        [[nodiscard]] Ledger::Bytes other_scratch_bytes()const noexcept{return other_;}
    private:
        friend class RpProductRawSession;
        DehumAP2Scratch(RpPcmLease lease,std::size_t frames,std::size_t channels,
            std::size_t listening,Ledger::Bytes bytes,Ledger::Bytes other)
            :lease_(std::move(lease)),frames_(frames),channels_(channels),
             listening_(listening),bytes_(bytes),other_(other){}
        RpPcmLease lease_;
        std::size_t frames_,channels_,listening_;
        Ledger::Bytes bytes_,other_;
    };
    [[nodiscard]] std::optional<DehumAP2Scratch> acquire_dehum_ap2_scratch(
        std::size_t frames,std::size_t channels,std::size_t listeningFrames,
        Ledger::Bytes otherScratch,std::optional<Ledger::Sample> observation,
        Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!ready_||frames==0||
           channels<1||channels>2||listeningFrames==0||listeningFrames>frames)return {};
        using B=Ledger::Bytes;
        constexpr B max=(std::numeric_limits<B>::max)();
        const B perFrame=2*sizeof(double)*static_cast<B>(channels);
        if(frames>max/perFrame||listeningFrames>max/perFrame||
           otherScratch>max-phase_extra_margin)return {};
        const B full=static_cast<B>(frames)*perFrame;
        const B pair=static_cast<B>(listeningFrames)*perFrame;
        const B extra=otherScratch+phase_extra_margin;
        if(full>max-pair||full+pair>max-extra)return {};
        const B total=full+pair+extra;
        auto lease=coordinator_.acquire_diagnostic_scratch({total,total},observation,now);
        publish();
        if(!lease)return {};
        return DehumAP2Scratch{std::move(lease),frames,channels,listeningFrames,total,otherScratch};
    }
    // Common private stage reservation: canonical output, temporary
    // render payload and copy/construct peak, charged before dispatch.
    // Conservative retained charge, not measured RSS or stage authority.
    class StageScratch final {
    public:
        StageScratch(const StageScratch&)=delete;
        StageScratch& operator=(const StageScratch&)=delete;
        StageScratch(StageScratch&&) noexcept=default;
        StageScratch& operator=(StageScratch&&)=delete;
        [[nodiscard]] bool covers(std::size_t frames,std::size_t channels)const noexcept{
            return lease_&&frames==frames_&&channels==channels_;
        }
        [[nodiscard]] Ledger::Bytes bytes()const noexcept{return bytes_;}
        [[nodiscard]] const RpPcmLease& lease()const noexcept{return lease_;}
    private:
        friend class RpProductRawSession;
        StageScratch(RpPcmLease lease,std::size_t frames,std::size_t channels,Ledger::Bytes bytes)
            :lease_(std::move(lease)),frames_(frames),channels_(channels),bytes_(bytes){}
        RpPcmLease lease_;
        std::size_t frames_,channels_;
        Ledger::Bytes bytes_;
    };
    [[nodiscard]] static std::optional<Ledger::Bytes> stage_scratch_bytes(
        std::size_t frames,std::size_t channels,Ledger::Bytes extra)noexcept{
        using B=Ledger::Bytes;
        constexpr B max=(std::numeric_limits<B>::max)();
        if(!frames||(channels!=1&&channels!=2)||extra>max-phase_extra_margin)return {};
        const B perFrame=3*sizeof(double)*static_cast<B>(channels);
        const B reserve=extra+phase_extra_margin;
        if(frames>(max-reserve)/perFrame)return {};
        return static_cast<B>(frames)*perFrame+reserve;
    }
    [[nodiscard]] std::optional<StageScratch> acquire_stage_scratch(
        std::size_t frames,std::size_t channels,Ledger::Bytes extra,
        std::optional<Ledger::Sample> observation,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_||!ready_)return {};
        const auto bytes=stage_scratch_bytes(frames,channels,extra);
        if(!bytes)return {};
        auto lease=coordinator_.acquire_diagnostic_scratch({*bytes,*bytes},observation,now);
        publish();
        if(!lease)return {};
        return StageScratch{std::move(lease),frames,channels,*bytes};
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
