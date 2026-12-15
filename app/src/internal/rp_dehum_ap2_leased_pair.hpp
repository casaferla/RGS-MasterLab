#pragma once
#include "rp_dehum_gq_leased_study.hpp"
#include "rp_dehum_ap2_impact_policy.hpp"
#include "../../../dsp/src/internal/dehum_reference_audition.hpp"

namespace rgsml::app::internal {
// Private AP2 construction only: explicit review authorization is
// independent of GQ2 selection and supplied by the caller. The entire
// affected T1 scope is available, with identical bounded context on
// both arms. No playback, consent, normalization or candidate mutation.
class DehumAP2LeasedPair final {
public:
    DehumAP2LeasedPair(const DehumAP2LeasedPair&)=delete;
    DehumAP2LeasedPair& operator=(const DehumAP2LeasedPair&)=delete;
    DehumAP2LeasedPair(DehumAP2LeasedPair&&) noexcept=default;
    DehumAP2LeasedPair& operator=(DehumAP2LeasedPair&&)=delete;
    [[nodiscard]] const dsp::internal::DehumReferenceMonitoringPair& monitoring()const noexcept{return pair_;}
    [[nodiscard]] std::size_t ordinal()const noexcept{return ordinal_;}
    [[nodiscard]] static std::optional<DehumAP2LeasedPair> build(
        RpProductRawSession::DehumAP2Scratch scratch,
        const dsp::internal::DehumReferenceIntegratedSearch& search,
        const DehumGQConditionalStudy& study,std::size_t ordinal,
        std::span<const std::span<const double>> input,std::uint64_t fs,
        std::size_t leftContext,std::size_t rightContext,double commonGain,
        bool exactCurrentBinding,bool privateRenderAuthorized,bool privateReviewAuthorized,
        std::size_t renderCap,std::size_t validationCap,std::size_t projectionCap,
        const std::atomic<bool>* cancellation=nullptr,
        const DehumAP2ImpactPolicy* impactPolicy=nullptr)
    {
        using namespace dsp::internal;
        const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
        if(stopped()||!exactCurrentBinding||!privateRenderAuthorized||!privateReviewAuthorized||
           ordinal>=search.plans.size()||(input.size()!=1&&input.size()!=2)||
           !std::isfinite(commonGain)||commonGain<=0.||commonGain>1.)return {};
        const auto& region=search.plans[ordinal].plan.region;
        const auto frames=input.front().size();
        if(!dehum_t1_geometry_valid(region)||
           static_cast<std::uint64_t>(region.source_frames)!=frames)return {};
        const auto begin=static_cast<std::size_t>(region.begin);
        const auto end=static_cast<std::size_t>(region.end);
        const auto lo=leftContext>begin?std::size_t{0}:begin-leftContext;
        const auto hi=rightContext>frames-end?frames:end+rightContext;
        if(!scratch.covers(frames,input.size(),hi-lo)||
           frames>renderCap/input.size()||frames>validationCap/(2*input.size())||
           hi-lo>projectionCap/(2*input.size()))return {};
        if(impactPolicy){
            const auto need=impactPolicy->scratch_bytes(frames,input.size());
            if(!need||*need>scratch.other_scratch_bytes())return {};
        }
        auto candidate=dehum_gq_reference_rematerialize(search,study,ordinal,input,fs,
            exactCurrentBinding,privateRenderAuthorized,renderCap,cancellation);
        if(!candidate||stopped()||candidate->size()!=input.size())return {};
        std::array<std::span<const double>,2> planes{};
        for(std::size_t ch=0;ch<input.size();++ch)planes[ch]=(*candidate)[ch];
        if(impactPolicy){
            const auto measured=dehum_reference_impact(input,
                std::span<const std::span<const double>>(planes).first(input.size()),
                impactPolicy->scales,impactPolicy->global_peak,impactPolicy->window_cap,
                impactPolicy->sample_cap,cancellation);
            if(!measured||!measured->all_pass||stopped())return {};
        }
        auto pair=dehum_reference_monitoring_pair(input,
            std::span<const std::span<const double>>(planes).first(input.size()),fs,
            begin,end,leftContext,rightContext,commonGain,privateReviewAuthorized,
            validationCap,projectionCap,cancellation);
        if(!pair||stopped()||pair->begin!=lo||pair->end!=hi)return {};
        // Release full candidate before transferring the remaining charge.
        candidate.reset();
        return DehumAP2LeasedPair{std::move(scratch),std::move(*pair),ordinal};
    }
private:
    DehumAP2LeasedPair(RpProductRawSession::DehumAP2Scratch scratch,
        dsp::internal::DehumReferenceMonitoringPair pair,std::size_t ordinal)
        :scratch_(std::move(scratch)),pair_(std::move(pair)),ordinal_(ordinal){}
    RpProductRawSession::DehumAP2Scratch scratch_;
    dsp::internal::DehumReferenceMonitoringPair pair_;
    std::size_t ordinal_;
};
}
