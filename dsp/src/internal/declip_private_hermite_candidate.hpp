#pragma once
#include "declip_postfit_reference.hpp"
#include "declip_checked_rn.hpp"
#include <algorithm>
#include <array>
#include <limits>

namespace rgsml::dsp::internal {
// Bounded private engineering adapter, not production eligibility or a
// new production method selector. Covers insufficient-support Hermite
// and successful bilateral Burg with independently supplied cos64.
// Explicitly opted-in fallback requires positive local failure evidence.
// Independent actual prefit authority must precede fitting.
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
struct DeclipPrivateBurgSpec final {
    double ridge_relative,energy_floor,reflection_limit;
    DeclipCos64Reference cos64;
};
// Separate caller-supplied O09 ratios; never silently reuse the LPC
// guard thresholds as Hermite parameters.
struct DeclipPrivateFallbackSpec final {
    double peak_ratio,energy_ratio;
};
enum class DeclipPrivateRoute { hermite_support, burg_bilateral, hermite_local_fit, hermite_lpc_guard };
struct DeclipPrivateHermiteCandidate final {
    std::vector<std::vector<double>> pcm;
    std::vector<double> full_amount;
    DeclipPostfitResult postfit;
    DeclipPrivateRoute route;
    DeclipBurgLocalFailure local_failure=DeclipBurgLocalFailure::none;
};
// No stage, lease, consent issuance, fallback on unknown or publication.
// Supplied evidence/authority is not authenticated by this mathematical
// adapter; the eventual owner must bind every premise to the actual tap.
[[nodiscard]] inline std::optional<DeclipPrivateHermiteCandidate>
declip_private_full_region_candidate(
    std::span<const std::span<const double>> tap,std::uint64_t fs,
    const DeclipPrivateHermiteSpec& s,const DeclipPrivateBurgSpec* burg,
    const std::atomic<bool>* cancel=nullptr,const DeclipPrivateFallbackSpec* fallback=nullptr)
{
    using Gate=DeclipEvidenceGate;
    using namespace declip_evidence_detail;
    if(stopped(cancel)||(tap.size()!=1&&tap.size()!=2)||
       s.records.empty()||s.records.size()>s.record_cap||s.ordinal>=s.records.size()||
       s.context_cap<=0||!s.order||!s.support_ratio||
       s.order>(std::numeric_limits<std::size_t>::max)()/s.support_ratio||
       !std::isfinite(s.amount)||s.amount<=0.||s.amount>100.||
       s.preflight.valid_empty||s.preflight.amount_zero||
       !std::isfinite(s.peak_ratio)||s.peak_ratio<0.||
       !std::isfinite(s.energy_ratio)||s.energy_ratio<0.||
       !declip_reference_rn_environment())return {};
    if(fallback&&(!burg||!std::isfinite(fallback->peak_ratio)||fallback->peak_ratio<0.||
        !std::isfinite(fallback->energy_ratio)||fallback->energy_ratio<0.))return {};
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
        if(left.empty()||right.empty())return {};
        const bool bilateral=supported(left.size())&&supported(right.size());
        std::optional<std::vector<double>> repair;
        auto route=DeclipPrivateRoute::hermite_support;
        auto failure=DeclipBurgLocalFailure::none;
        const auto hermite=[&](double peak,double energy)->std::optional<std::vector<double>>{
            if(stopped(cancel)||!declip_reference_rn_environment())return {};
            auto prediction=declip_hermite_stage_reference(left,right,n,peak,energy,cancel);
            if(!prediction||!prediction->safe_prediction)return {};
            return std::move(prediction->safe_prediction);
        };
        if(!burg){
            if(bilateral)return {};
            repair=hermite(s.peak_ratio,s.energy_ratio);
        }else{
            // Configuration/provider errors must not masquerade as an LPC
            // failure. Missing cosine is withheld even on this fallback route.
            if(!burg->cos64||!std::isfinite(burg->ridge_relative)||burg->ridge_relative<0.||
                !std::isfinite(burg->energy_floor)||burg->energy_floor<0.||
                !std::isfinite(burg->reflection_limit)||burg->reflection_limit<=0.||
                burg->reflection_limit>1.||stopped(cancel))return {};
            if(!bilateral){
                if(!fallback)return {};
                repair=hermite(fallback->peak_ratio,fallback->energy_ratio);
            }else{
                route=DeclipPrivateRoute::burg_bilateral;
                // Evaluate each side only while its dependencies are valid.
                const auto f=declip_burg_side_reference(left,s.order,s.support_ratio,
                    burg->ridge_relative,burg->energy_floor,burg->reflection_limit,false,cancel,&failure);
                if(!f&&failure==DeclipBurgLocalFailure::none)return {};
                std::optional<DeclipBurgReference> bmodel;
                if(f)bmodel=declip_burg_side_reference(right,s.order,s.support_ratio,
                    burg->ridge_relative,burg->energy_floor,burg->reflection_limit,true,cancel,&failure);
                if(f&&!bmodel&&failure==DeclipBurgLocalFailure::none)return {};
                if(f&&bmodel){
                    std::vector<double> reverse_right(right.rbegin(),right.rend());
                    const auto forward=declip_burg_predict_reference(left,*f,n,cancel,&failure);
                    if(!forward&&failure==DeclipBurgLocalFailure::none)return {};
                    std::optional<std::vector<double>> backward;
                    if(forward)backward=declip_burg_predict_reference(reverse_right,*bmodel,n,cancel,&failure);
                    if(forward&&!backward&&failure==DeclipBurgLocalFailure::none)return {};
                    if(forward&&backward){
                        const auto fg=declip_lpc_raw_guard_reference(left,*forward,s.peak_ratio,s.energy_ratio,cancel);
                        const auto bg=declip_lpc_raw_guard_reference(right,*backward,s.peak_ratio,s.energy_ratio,cancel);
                        // Unassessable guards are not evaluated rejections.
                        if(!fg||!bg||stopped(cancel))return {};
                        if(!fg->peak_pass||!fg->energy_pass||!bg->peak_pass||!bg->energy_pass){
                            if(!fallback)return {};
                            route=DeclipPrivateRoute::hermite_lpc_guard;
                            repair=hermite(fallback->peak_ratio,fallback->energy_ratio);
                        }else{
                            repair=declip_fusion_reference(*forward,*backward,burg->cos64,cancel);
                            // Provider refusal or fusion error is never a
                            // receipt for a local model failure.
                            if(!repair)return {};
                        }
                    }
                }
                if(failure!=DeclipBurgLocalFailure::none){
                    if(!fallback||stopped(cancel))return {};
                    route=DeclipPrivateRoute::hermite_local_fit;
                    repair=hermite(fallback->peak_ratio,fallback->energy_ratio);
                }
            }
        }
        if(!repair||stopped(cancel))return {};
        auto z=declip_positive_amount_reference(tap[r.channel].subspan(a,n),
            *repair,s.amount,cancel);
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
        return DeclipPrivateHermiteCandidate{std::move(pcm),std::move(*z),std::move(*checked),route,failure};
    }catch(...){return {};}
}
[[nodiscard]] inline std::optional<DeclipPrivateHermiteCandidate>
declip_private_hermite_candidate(
    std::span<const std::span<const double>> tap,std::uint64_t fs,
    const DeclipPrivateHermiteSpec& s,const std::atomic<bool>* cancel=nullptr)
{
    return declip_private_full_region_candidate(tap,fs,s,nullptr,cancel);
}
[[nodiscard]] inline std::optional<DeclipPrivateHermiteCandidate>
declip_private_burg_candidate(
    std::span<const std::span<const double>> tap,std::uint64_t fs,
    const DeclipPrivateHermiteSpec& s,const DeclipPrivateBurgSpec& burg,
    const std::atomic<bool>* cancel=nullptr)
{
    return declip_private_full_region_candidate(tap,fs,s,&burg,cancel);
}
[[nodiscard]] inline std::optional<DeclipPrivateHermiteCandidate>
declip_private_burg_or_hermite_candidate(
    std::span<const std::span<const double>> tap,std::uint64_t fs,
    const DeclipPrivateHermiteSpec& s,const DeclipPrivateBurgSpec& burg,
    const DeclipPrivateFallbackSpec& fallback,const std::atomic<bool>* cancel=nullptr)
{
    return declip_private_full_region_candidate(tap,fs,s,&burg,cancel,&fallback);
}
} // namespace rgsml::dsp::internal
