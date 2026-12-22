#pragma once
#include "rp_dehum_gq_review_receipt.hpp"
#include "../../../dsp/src/internal/dehum_reference_audition.hpp"

namespace rgsml::app::internal {
// AP2 private classified pair only. The caller supplies the actual
// immutable rendered candidate, never a new render or a normalized
// substitute. Digests bind bytes, not owner identity or authorization.
struct DehumGQReviewPair final {
    std::size_t ordinal;
    dsp::internal::DehumReferenceReviewRoute route;
    RpNativePcmDigest source_digest,candidate_digest;
    dsp::internal::DehumReferenceAudition pair;
};
[[nodiscard]] inline std::optional<DehumGQReviewPair>
dehum_gq_reference_classified_pair(
    const dsp::internal::DehumReferenceIntegratedSearch& search,
    const DehumGQConditionalStudy& study,std::size_t ordinal,
    dsp::internal::DehumReferenceReviewRoute route,
    dsp::internal::DehumReferenceReviewPremises premises,
    std::span<const std::span<const double>> source,
    std::span<const std::span<const double>> candidate,std::uint64_t fs,
    bool exact_current_pair_binding,bool actual_private_render_authorized,
    std::size_t left_context,std::size_t right_context,double common_gain,
    std::size_t pair_sample_cap,const std::atomic<bool>* cancel=nullptr)
{
    using namespace dsp::internal;
    const auto stopped=[&]{return premises.cancelled||
        (cancel&&cancel->load(std::memory_order_acquire));};
    if(stopped()||!exact_current_pair_binding||!actual_private_render_authorized||
       !premises.candidate_present||!premises.private_render_verified||
       (source.size()!=1&&source.size()!=2)||candidate.size()!=source.size()||
       source.size()!=study.channels||source.front().empty()||
       source.front().size()!=study.frames||study.native_rate!=fs||
       study.frames>pair_sample_cap/(2*source.size())||
       ordinal>=search.plans.size()||ordinal>=study.candidate_digests.size())return {};
    if(dehum_gq_reference_review_receipt(search,study,ordinal,route,premises,cancel)
       !=DehumReferenceReviewState::review_required)return {};
    const auto& region=search.plans[ordinal].plan.region;
    if(!dsp::dehum_t1_geometry_valid(region)||
       static_cast<std::uint64_t>(region.source_frames)!=study.frames)return {};
    const auto begin=static_cast<std::size_t>(region.begin);
    const auto end=static_cast<std::size_t>(region.end);
    for(std::size_t ch=0;ch<source.size();++ch){
        if(source[ch].size()!=study.frames||candidate[ch].size()!=study.frames)return {};
        for(std::size_t i=0;i<study.frames;++i){
            if(stopped()||!std::isfinite(source[ch][i])||!std::isfinite(candidate[ch][i]))return {};
            if((i<begin||i>=end)&&std::bit_cast<std::uint64_t>(source[ch][i])!=
                std::bit_cast<std::uint64_t>(candidate[ch][i]))return {};
        }
    }
    const auto a=rp_native_planar_pcm_sha256_v1(source,cancel);
    const auto b=rp_native_planar_pcm_sha256_v1(candidate,cancel);
    if(stopped()||!a||!b||*a!=study.input_digest||*b!=study.candidate_digests[ordinal])return {};
    // Full affected region is mandatory; context is explicit, cropped
    // from the supplied pair. The gain is monitoring metadata only.
    auto pair=dehum_reference_audition(source,candidate,fs,begin,end,
        left_context,right_context,common_gain,premises.review_authorized,pair_sample_cap,cancel);
    if(stopped()||!pair)return {};
    return DehumGQReviewPair{ordinal,route,*a,*b,std::move(*pair)};
}
} // namespace rgsml::app::internal
