#pragma once
#include "rp_dehum_gq_classified_pair.hpp"

namespace rgsml::app::internal {
// TR2/AP1 private measured impact on the same full native A/B pair.
// The explicit limits and their independent policy binding are supplied
// by the study caller; a measurement cannot authorize risk or playback.
struct DehumGQIntentImpactResult final {
    dsp::internal::DehumReferenceImpactResult impact;
    std::optional<DehumGQReviewPair> pair;
};
[[nodiscard]] inline std::optional<DehumGQIntentImpactResult>
dehum_gq_reference_intent_impact_pair(
    const dsp::internal::DehumReferenceIntegratedSearch& search,
    const DehumGQConditionalStudy& study,std::size_t ordinal,
    dsp::internal::DehumReferenceReviewPremises premises,
    std::span<const std::span<const double>> source,
    std::span<const std::span<const double>> candidate,std::uint64_t fs,
    bool exact_current_pair_binding,bool actual_private_render_authorized,
    bool independent_exact_impact_limits,
    std::span<const dsp::internal::DehumReferenceImpactScale> scales,
    double global_peak,std::size_t window_cap,std::size_t impact_sample_cap,
    std::size_t left_context,std::size_t right_context,double common_gain,
    std::size_t pair_sample_cap,const std::atomic<bool>* cancel=nullptr)
{
    using namespace dsp::internal;
    const auto stopped=[&]{return premises.cancelled||
        (cancel&&cancel->load(std::memory_order_acquire));};
    // An externally denied or unknown independent gate is never
    // upgraded by a numerical PASS. No CERTIFIED fallback.
    if(stopped()||!independent_exact_impact_limits||!premises.independent_impact_policy||
       premises.impact!=true)return {};
    auto pair=dehum_gq_reference_classified_pair(search,study,ordinal,
        DehumReferenceReviewRoute::explicit_intent,premises,source,candidate,fs,
        exact_current_pair_binding,actual_private_render_authorized,left_context,right_context,
        common_gain,pair_sample_cap,cancel);
    if(!pair||stopped())return {};
    auto impact=dehum_reference_impact(source,candidate,scales,global_peak,
        window_cap,impact_sample_cap,cancel);
    if(!impact||stopped())return {};
    // A valid measured FAIL is retained as a descriptive result, not a
    // classified pair or permission. No limits are picked here.
    if(!impact->all_pass)pair.reset();
    return DehumGQIntentImpactResult{std::move(*impact),std::move(pair)};
}

struct DehumGQClassifiedMonitoring final {
    std::size_t ordinal;
    dsp::internal::DehumReferenceReviewRoute route;
    RpNativePcmDigest source_digest,candidate_digest;
    RpNativePcmDigest monitor_a_digest,monitor_b_digest;
    dsp::internal::DehumReferenceMonitoringPair monitoring;
};
// Monitoring-only projection of a freshly classified, exact native pair.
// Does not accept a detached mutable crop as authority. No device action,
// owner/session identity, consent, repair or publication.
[[nodiscard]] inline std::optional<DehumGQClassifiedMonitoring>
dehum_gq_reference_classified_monitoring(
    const dsp::internal::DehumReferenceIntegratedSearch& search,
    const DehumGQConditionalStudy& study,std::size_t ordinal,
    dsp::internal::DehumReferenceReviewRoute route,
    dsp::internal::DehumReferenceReviewPremises premises,
    std::span<const std::span<const double>> source,
    std::span<const std::span<const double>> candidate,std::uint64_t fs,
    bool exact_current_pair_binding,bool actual_private_render_authorized,
    bool private_monitor_projection_authorized,
    bool independent_exact_impact_limits,
    std::span<const dsp::internal::DehumReferenceImpactScale> scales,
    double global_peak,std::size_t window_cap,std::size_t impact_sample_cap,
    std::size_t left_context,std::size_t right_context,double common_gain,
    std::size_t pair_sample_cap,std::size_t projection_cap,
    const std::atomic<bool>* cancel=nullptr)
{
    using namespace dsp::internal;
    const auto stopped=[&]{return premises.cancelled||
        (cancel&&cancel->load(std::memory_order_acquire));};
    // CERTIFIED retains RE2. INTENT requires the measured AP1 result
    // from this exact pair, in addition to independent external gates.
    if(stopped()||!private_monitor_projection_authorized||!projection_cap||
       (source.size()!=1&&source.size()!=2)||source.front().empty()||
       ordinal>=search.plans.size())return {};
    const auto& region=search.plans[ordinal].plan.region;
    if(!dsp::dehum_t1_geometry_valid(region)||
       static_cast<std::uint64_t>(region.source_frames)!=source.front().size())return {};
    const auto n=source.front().size(),b=static_cast<std::size_t>(region.begin),
        e=static_cast<std::size_t>(region.end);
    const auto begin=left_context>b?std::size_t{0}:b-left_context;
    const auto end=right_context>n-e?n:e+right_context;
    if(end-begin>projection_cap/(2*source.size()))return {};
    std::optional<DehumGQReviewPair> bound;
    if(route==DehumReferenceReviewRoute::explicit_intent){
        auto measured=dehum_gq_reference_intent_impact_pair(search,study,ordinal,premises,
            source,candidate,fs,exact_current_pair_binding,actual_private_render_authorized,
            independent_exact_impact_limits,scales,global_peak,window_cap,impact_sample_cap,
            left_context,right_context,common_gain,pair_sample_cap,cancel);
        if(!measured||!measured->impact.all_pass||!measured->pair)return {};
        bound=std::move(measured->pair);
    }else if(route==DehumReferenceReviewRoute::certified){
        bound=dehum_gq_reference_classified_pair(search,study,ordinal,route,premises,
            source,candidate,fs,exact_current_pair_binding,actual_private_render_authorized,
            left_context,right_context,common_gain,pair_sample_cap,cancel);
    }else return {};
    if(!bound||stopped())return {};
    auto& crop=bound->pair;
    if(crop.begin!=begin||crop.end!=end)return {};
    // Reuse the qualified exact once-rounded arithmetic; scale only
    // the private owned copy, never either actual native input.
    for(auto* arm:{&crop.a,&crop.b})
        for(auto& channel:*arm)
            for(auto& sample:channel){
                if(stopped())return {};
                const auto projected=dehum_audition_detail::project_sample(sample,common_gain);
                if(!projected)return {};
                sample=*projected;
            }
    std::array<std::span<const double>,2> a{},bplanes{};
    for(std::size_t ch=0;ch<source.size();++ch){a[ch]=crop.a[ch];bplanes[ch]=crop.b[ch];}
    const auto ah=rp_native_planar_pcm_sha256_v1(
        std::span<const std::span<const double>>(a).first(source.size()),cancel);
    const auto bh=rp_native_planar_pcm_sha256_v1(
        std::span<const std::span<const double>>(bplanes).first(source.size()),cancel);
    if(stopped()||!ah||!bh)return {};
    return DehumGQClassifiedMonitoring{ordinal,route,bound->source_digest,bound->candidate_digest,
        *ah,*bh,DehumReferenceMonitoringPair{begin,end,fs,common_gain,
            std::move(crop.a),std::move(crop.b)}};
}
} // namespace rgsml::app::internal
