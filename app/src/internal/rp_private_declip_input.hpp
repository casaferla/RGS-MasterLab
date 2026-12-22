#pragma once
#include "rp_private_serial_plan.hpp"
#include "rp_native_pcm_digest.hpp"
#include <rgsml/render/render_result.hpp>
#include "../../../dsp/src/internal/declip_private_hermite_candidate.hpp"

namespace rgsml::app::internal {
// Owned, explicitly supplied study evidence. No detector, confidence
// threshold, H10 production schema or eligibility provider.
struct RpPrivateDeclipStudy final {
    std::vector<dsp::DeclipH10Region> records;
    std::vector<dsp::internal::DeclipEvidenceInterval> latent;
    std::vector<double> radii;
    std::size_t ordinal;
    std::int64_t context_cap;
    std::size_t order,support_ratio,max_repair_frames;
    dsp::internal::DeclipReferenceInterval scope;
    double amount,peak_ratio,energy_ratio;
    dsp::internal::DeclipEvidenceInterval rail;
    dsp::internal::DeclipEvidencePremises evidence;
    dsp::internal::DeclipPrerequisiteInput preflight;
    dsp::internal::DeclipPostfitImpactLimits impact;
    dsp::internal::DeclipPostfitPremises review;
    std::optional<dsp::internal::DeclipPrivateBurgSpec> burg;
    std::optional<dsp::internal::DeclipPrivateFallbackSpec> fallback;
    std::size_t work_cap;
};
struct RpPrivateDeclipInput final {
    std::shared_ptr<const RpPrivateSerialPlan> plan;
    RpPrivateSerialPlan::Intent intent;
    std::size_t ordinal;
    std::shared_ptr<const render::RenderResult> predecessor;
    RpNativePcmDigest digest;
    std::weak_ptr<const void> prefix_generation;
    std::shared_ptr<const RpPrivateDeclipStudy> study;
};
[[nodiscard]] inline dsp::internal::DeclipPrivateHermiteSpec rp_private_declip_spec(
    const RpPrivateDeclipStudy& s,std::size_t sampleCap,std::size_t recordCap) noexcept {
    return {s.records,s.ordinal,s.context_cap,s.order,s.support_ratio,s.max_repair_frames,
        s.scope,s.amount,s.peak_ratio,s.energy_ratio,s.latent,s.radii,s.rail,s.evidence,
        s.preflight,s.impact,s.review,s.max_repair_frames,sampleCap*2,recordCap};
}
[[nodiscard]] inline bool rp_private_declip_input_valid(const RpPrivateDeclipInput& input,
    std::size_t sampleCap,std::size_t recordCap,const std::atomic<bool>* cancel=nullptr)
{
    using namespace dsp::internal;
    using Gate=DeclipEvidenceGate;
    if(declip_evidence_detail::stopped(cancel)||!input.plan||!input.study||!input.predecessor||
       !input.ordinal||input.prefix_generation.expired()||!input.predecessor->runtime_restore_candidate()||
       !input.predecessor->signatures().empty()||sampleCap>(std::numeric_limits<std::size_t>::max)()/2)return false;
    const auto* expected=input.plan->at(input.ordinal);
    if(!expected||!RpPrivateSerialPlan::same_intent(*expected,input.intent))return false;
    const auto view=input.predecessor->view();
    const auto channels=view.format().channel_count();
    const auto frames=view.frame_count().value();
    const auto fs=view.format().sample_rate().value();
    if((channels!=1&&channels!=2)||frames<=0||static_cast<std::uint64_t>(frames)>sampleCap/channels||
       view.absolute_start_frame().value()!=0||
       view.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       (fs!=44100&&fs!=48000&&fs!=88200&&fs!=96000&&fs!=176400&&fs!=192000))return false;
    const auto& s=*input.study;
    if(s.records.empty()||s.records.size()>recordCap||s.ordinal>=s.records.size()||
       s.context_cap<=0||s.context_cap>frames||!s.order||s.order>static_cast<std::uint64_t>(frames)||
       !s.support_ratio||!s.max_repair_frames||s.max_repair_frames>static_cast<std::uint64_t>(frames)||
       s.scope.start>=s.scope.end||s.scope.end>static_cast<std::uint64_t>(frames)||
       !std::isfinite(s.amount)||s.amount<=0.||s.amount>100.||
       !std::isfinite(s.peak_ratio)||s.peak_ratio<0.||!std::isfinite(s.energy_ratio)||s.energy_ratio<0.||
       s.preflight.valid_empty||s.preflight.amount_zero||!s.work_cap||
       (s.fallback&&!s.burg))return false;
    // Reject malformed/noncanonical geometry before allocating a lease
    // or asking an authority to authenticate a purported study.
    for(std::size_t i=0;i<s.records.size();++i){
        if(declip_evidence_detail::stopped(cancel))return false;
        const auto& r=s.records[i];
        if(r.channel>=channels||r.begin<0||r.begin>=r.end||r.end>frames||
           (r.polarity!=dsp::DeclipH10Polarity::positive&&r.polarity!=dsp::DeclipH10Polarity::negative))return false;
        if(i){
            const auto& prev=s.records[i-1];
            if(prev.channel>r.channel||(prev.channel==r.channel&&prev.end>r.begin))return false;
        }
    }
    if(s.order>(std::numeric_limits<std::size_t>::max)()/s.support_ratio)return false;
    const auto finite_interval=[](DeclipEvidenceInterval v){
        return std::isfinite(v.lower)&&std::isfinite(v.upper)&&v.lower<=v.upper;};
    if(!finite_interval(s.rail)||s.rail.lower<=0.)return false;
    if(s.burg&&(!s.burg->cos64||!std::isfinite(s.burg->ridge_relative)||s.burg->ridge_relative<0.||
        !std::isfinite(s.burg->energy_floor)||s.burg->energy_floor<0.||
        !std::isfinite(s.burg->reflection_limit)||s.burg->reflection_limit<=0.||s.burg->reflection_limit>1.))return false;
    if(s.fallback&&(!std::isfinite(s.fallback->peak_ratio)||s.fallback->peak_ratio<0.||
        !std::isfinite(s.fallback->energy_ratio)||s.fallback->energy_ratio<0.))return false;
    const auto& region=s.records[s.ordinal];
    if(region.channel>=channels||region.begin<0||region.end<=region.begin||region.end>frames)return false;
    const auto length=static_cast<std::size_t>(region.end-region.begin);
    if(length>s.max_repair_frames||s.latent.size()!=length||s.radii.size()!=length||
       std::max(static_cast<std::size_t>(region.begin),s.scope.start)>=
       std::min(static_cast<std::size_t>(region.end),s.scope.end))return false;
    for(std::size_t i=0;i<length;++i){
        if(declip_evidence_detail::stopped(cancel)||!finite_interval(s.latent[i])||
           !std::isfinite(s.radii[i])||s.radii[i]<0.)return false;
    }
    // Bound the fit O(p*N+p^2+p*R) and exact evidence/PCM scans
    // using division before multiplication.
    const auto n=static_cast<std::size_t>(frames);
    if(n>s.work_cap/64U||s.records.size()>s.work_cap/64U||
       s.order>s.work_cap/n/16U)return false;
    for(const auto g:s.preflight.preflight)if(g!=Gate::pass)return false;
    for(const auto g:{s.preflight.authorization,s.preflight.duration,s.preflight.policy,
        s.preflight.independent_evidence,s.preflight.policy_assessment})
        if(g!=Gate::pass)return false;
    if(!s.review.actual_prefit_positive||!s.review.actual_private_render_authorized||
       !s.review.complete||!s.review.current||!s.review.exact_binding||
       s.review.cancelled||!s.review.review_authorized)return false;
    return !declip_evidence_detail::stopped(cancel);
}
}
