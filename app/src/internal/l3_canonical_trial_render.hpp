#pragma once
#include "l3_canonical_apply_preflight.hpp"
#include <rgsml/render/render_preview.hpp>
namespace rgsml::app::l3_automatch::canonical {
// Synchronous qualification seam; caller owns source view lifetime.
// No Product source authority, new cache key, project mutation or
// M10/M13 authorization. Render full resource on the actual draft.
[[nodiscard]] inline core::Result<render::RenderResult> render_draft(
    const Baseline& baseline,const CandidateDraft& candidate,
    audio::AudioBufferView source,core::FrameCount maximum_block_frames) {
    using R=core::Result<render::RenderResult>;
    if(!exact_draft_current(baseline,candidate,baseline.chain,baseline.bindings)||
       source.frame_count().value()<=0||maximum_block_frames.value()<=0)
        return R::failure(core::Error{core::ErrorCode::InvalidState,"CANONICAL_DRAFT_PREFLIGHT_FAILED"});
    auto request=render::RenderRequest::create(source,source.absolute_range(),
        candidate.chain,candidate.bindings,maximum_block_frames);
    if(!request)return R::failure(*request.error());
    return render::render_preview(*request.value(),*candidate.registry);
}
} // namespace rgsml::app::l3_automatch::canonical
