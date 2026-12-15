#pragma once
#include "declip_postfit_reference.hpp"
#include <algorithm>
#include <array>
#include <limits>

namespace rgsml::dsp::internal {
// Bounded private engineering adapter, not production eligibility or a
// new method selector. Only the already accepted insufficient-support
// Hermite branch is covered. All other LPC/fallback paths remain outside
// this slice. Independent actual prefit authority must precede fitting.
struct DeclipPrivateHermiteSpec final {
    std::span<const DeclipH10Region> records;
    std::size_t ordinal;
    std::int64_t context_cap;
    std::size_t order,support_ratio,max_repair_frames;
    DeclipReferenceInterval processing_scope;
    double amount,peak_ratio,energy_ratio;
    std::span<const DeclipEvidenceInterval> latent;
    std::span<const double> radii;
    DeclipEvidenceInterval rail;
    DeclipEvidencePremises evidence;
    DeclipPrerequisiteInput preflight;
    DeclipPostfitImpactLimits impact;
    DeclipPostfitPremises review;
    std::size_t region_cap,tap_pair_sample_cap,record_cap;
};
struct DeclipPrivateHermiteCandidate final {
    std::vector<std::vector<double>> pcm;
    std::vector<double> full_amount;
    DeclipPostfitResult postfit;
};
// No stage, lease, consent issuance, fallback on unknown or publication.
// Supplied evidence/authority is not authenticated by this mathematical
// adapter; the eventual owner must bind every premise to the actual tap.
[[nodiscard]] inline std::optional<DeclipPrivateHermiteCandidate>
declip_private_hermite_candidate(
    std::span<const std::span<const double>> tap,std::uint64_t fs,
    const DeclipPrivateHermiteSpec& s,const std::atomic<bool>* cancel=nullptr)
{
    using Gate=DeclipEvidenceGate;
    using namespace declip_evidence_detail;
    if(stopped(cancel)||(tap.size()!=1&&tap.size()!=2)||
       s.records.empty()||s.records.size()>s.record_cap||s.ordinal>=s.records.size()||
       s.context_cap<=0||!s.order||!s.support_ratio||
       s.order>(std::numeric_limits<std::size_t>::max)()/s.support_ratio||
       !std::isfinite(s.amount)||s.amount<=0.||s.amount>100.||
       s.preflight.valid_empty||s.preflight.amount_zero)return {};
    const auto frames=tap.front().size();
    if(!frames||frames>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
       frames>s.tap_pair_sample_cap/(2*tap.size())||
       s.processing_scope.start>=s.processing_scope.end||s.processing_scope.end>frames)return {};
    // Source-global validation, including the unselected channel and
    // samples outside the selected region, before any fit.
    for(const auto plane:tap){
        if(plane.size()!=frames)return {};
        for(const auto x:plane)if(stopped(cancel)||!std::isfinite(x))return {};
    }
    for(const auto g:s.preflight.preflight)if(g!=Gate::pass)return {};
    for(const auto g:{s.preflight.authorization,s.preflight.duration,s.preflight.policy,
        s.preflight.independent_evidence,s.preflight.policy_assessment})
        if(g!=Gate::pass)return {};
    // Conditional CE/CC readiness never substitutes for independent
    // actual positive prefit or private render authority.
    if(!s.review.actual_prefit_positive||!s.review.actual_private_render_authorized||
       !s.review.complete||!s.review.current||!s.review.exact_binding||
       s.review.cancelled||!s.review.review_authorized)return {};
    try{
        const auto geom=DeclipH10GeometryIndex::build(static_cast<std::int64_t>(frames),tap.size(),s.records);
        if(!geom)return {};
        // Only canonical disjoint native geometry; never reinterpret an
        // ordinal after sorting, merge records or hide known blockers.
        for(std::size_t i=0;i<s.records.size();++i){
            const auto& a=s.records[i];const auto& b=geom->regions()[i];
            if(stopped(cancel)||a.channel!=b.channel||a.begin!=b.begin||
               a.end!=b.end||a.polarity!=b.polarity)return {};
        }
        const auto& r=s.records[s.ordinal];
        const auto n=static_cast<std::size_t>(r.end-r.begin);
        if(n>s.region_cap||n>s.max_repair_frames)return {};
        const auto a=static_cast<std::size_t>(r.begin),b=static_cast<std::size_t>(r.end);
        const DeclipReferenceInterval actual{std::max(a,s.processing_scope.start),
            std::min(b,s.processing_scope.end)};
        if(actual.start>=actual.end)return {};
        const auto evidence=declip_ce2_native_reference(tap,fs,r,s.latent,s.radii,s.rail,
            s.evidence,s.region_cap,s.tap_pair_sample_cap/2,cancel);
        if(declip_cc2_prerequisites(s.preflight,evidence,cancel).status!=
           DeclipPrerequisiteStatus::conditional_prerequisites_met)return {};
        const auto context=geom->context(s.ordinal,s.context_cap);
        if(!context)return {};
        const auto left=tap[r.channel].subspan(static_cast<std::size_t>(context->left_begin),
            static_cast<std::size_t>(r.begin-context->left_begin));
        const auto right=tap[r.channel].subspan(b,static_cast<std::size_t>(context->right_end-r.end));
        const auto supported=[&](std::size_t count){
            return count>s.order&&count>=s.order*s.support_ratio;};
        // O02: insufficient support on at least one side. No forced
        // Hermite when both LPC supports qualify, no one-sided LPC.
        if(left.empty()||right.empty()||(supported(left.size())&&supported(right.size())))return {};
        const auto prediction=declip_hermite_stage_reference(left,right,n,s.peak_ratio,s.energy_ratio,cancel);
        if(!prediction||!prediction->safe_prediction)return {};
        auto z=declip_positive_amount_reference(tap[r.channel].subspan(a,n),
            *prediction->safe_prediction,s.amount,cancel);
        if(!z||stopped(cancel))return {};
        auto selected=declip_crop_staged_region_reference(tap[r.channel],{a,b},*z,
            s.processing_scope,{0,frames},cancel);
        if(!selected)return {};
        std::vector<std::vector<double>> pcm;
        pcm.reserve(tap.size());
        for(std::size_t ch=0;ch<tap.size();++ch){
            if(stopped(cancel))return {};
            if(ch==r.channel)pcm.push_back(std::move(*selected));
            else pcm.emplace_back(tap[ch].begin(),tap[ch].end());
        }
        std::array<std::span<const double>,2> planes{};
        for(std::size_t ch=0;ch<tap.size();++ch)planes[ch]=pcm[ch];
        const std::array<DeclipReferenceInterval,1> scope{actual};
        auto checked=declip_cb1_cb2_reference(tap,
            std::span<const std::span<const double>>(planes).first(tap.size()),fs,r,*z,
            s.latent,scope,s.impact,s.region_cap,s.tap_pair_sample_cap,1,cancel);
        if(!checked||declip_cb2_review_reference(*checked,DeclipPostfitRoute::explicit_intent,
           s.review)!=DeclipPostfitReview::review_required||stopped(cancel))return {};
        return DeclipPrivateHermiteCandidate{std::move(pcm),std::move(*z),std::move(*checked)};
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
