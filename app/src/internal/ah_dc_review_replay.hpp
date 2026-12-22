#pragma once
#include "ah_review_history.hpp"
#include "rp_native_pcm_digest.hpp"
#include <rgsml/dsp/dc_correction.hpp>

namespace rgsml::app::ah_insight {

// Narrow offline witness for the already implemented stored DC primitive.
// Exactly one previously applied DC recipe, supplied by a trusted owner;
// never infer it from an observation or from the diagram identifier.
// Caller must hold a real RP memory lease and authenticate the current
// source and recipe before production use. No Product call site yet.
struct DcReviewRecipe {
    RunKey owner;
    Id instance{};
    Mapping mapping;
    audio::AudioFormat format;
    core::FrameRange full;
    core::FrameRange scope;
    dsp::DcCorrectionParameters parameters;
    QString raw_digest;
    QString applied_digest;
};

[[nodiscard]] inline core::Result<audio::AudioBuffer> replay_single_dc_review(
    const DcReviewRecipe& recipe,const ReviewHistory::Plan& plan,
    const Projection& projection,audio::AudioBufferView raw,
    core::FrameCount block,const std::atomic<bool>* cancellation=nullptr)
{
    using Out=core::Result<audio::AudioBuffer>;
    const auto fail=[](const char* reason) {
        return Out::failure(core::Error{core::ErrorCode::InvalidState,reason});
    };
    const auto entries=projection.review_entries(recipe.owner);
    const auto revision=projection.revision(recipe.owner);
    if(!entries || entries->size()!=1 || !revision || *revision!=plan.sequence ||
        plan.owner!=recipe.owner || projection.has_running_work(recipe.owner) ||
        plan.changes.size()!=1 || plan.changes.front().instance!=recipe.instance ||
        recipe.instance==0 || recipe.mapping.intervention.empty())
        return fail("AH_DC_REVIEW_UNSUPPORTED_OR_STALE");
    const auto& entry=entries->front().event;
    const auto& change=plan.changes.front();
    if(entry.instance!=recipe.instance || entry.mapping!=recipe.mapping ||
        !entry.region || recipe.full.begin().value()!=0 ||
        recipe.full.end().value()<=0 || recipe.scope.begin()<recipe.full.begin() ||
        recipe.scope.end()>recipe.full.end() || recipe.scope.end()<=recipe.scope.begin() ||
        entry.region->first!=static_cast<Id>(recipe.scope.begin().value()) ||
        entry.region->end!=static_cast<Id>(recipe.scope.end().value()) ||
        change.retained_before!=(entry.stage!=Stage::review_veto_committed) ||
        change.retained_before==change.retained_after)
        return fail("AH_DC_REVIEW_RECIPE_MISMATCH");
    const auto channels=recipe.format.channel_count();
    if((channels!=1 && channels!=2) || recipe.parameters.layout()!=recipe.format.channel_layout())
        return fail("AH_DC_REVIEW_FORMAT");
    Id mask=0;
    for(std::size_t channel=0;channel<channels;++channel)
        if(recipe.parameters.stored_offset(channel)!=0.0)mask|=Id{1}<<channel;
    if(mask==0 || entry.region->channel_mask!=mask ||
        raw.format()!=recipe.format || raw.absolute_range()!=recipe.full ||
        recipe.raw_digest.size()!=64 || recipe.applied_digest.size()!=64 ||
        recipe.raw_digest==recipe.applied_digest ||
        internal::rp_native_pcm_sha256_v1(raw,cancellation)!=recipe.raw_digest)
        return fail("AH_DC_REVIEW_RAW_OR_RECIPE_MISMATCH");
    const bool retain=change.retained_after;
    const auto expected=retain?std::vector<Id>{recipe.instance}:std::vector<Id>{};
    if(plan.retained_in_original_order!=expected)
        return fail("AH_DC_REVIEW_RETAINED_SET_MISMATCH");
    // Even the veto arm runs the same full-source finite preflight and
    // identity kernel. No arithmetic inverse and no PREPARED as input.
    const std::array<double,2> zeros{};
    const auto identity=dsp::DcCorrectionParameters::create(recipe.format.channel_layout(),
        std::span<const double>(zeros.data(),channels));
    if(!identity)return fail("AH_DC_REVIEW_IDENTITY_PARAMETERS");
    auto result=dsp::materialize_stored_dc_window_cancellable(
        retain?recipe.parameters:*identity.value(),recipe.scope,raw,
        recipe.full,recipe.full,block,cancellation);
    if(!result)return Out::failure(*result.error());
    if(internal::rp_native_pcm_sha256_v1(result.value()->view(),cancellation)!=
        (retain?recipe.applied_digest:recipe.raw_digest))
        return fail("AH_DC_REVIEW_OUTPUT_MISMATCH_OR_CANCELLED");
    return result;
}

} // namespace rgsml::app::ah_insight
