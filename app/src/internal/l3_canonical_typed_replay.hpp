#pragma once
#include "l3_canonical_typed_transition.hpp"
#include "l3_canonical_pcm_comparison.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Independent renderer invocation over the typed staged state. This is
// not the Product's published MASTER, playback or actual M13 receipt.
[[nodiscard]] inline std::optional<PcmComparison> compare_typed_staged_pcm(
    const TypedTransition& transaction,const MasteringChainState& typed_after,
    const dsp::ProcessingChain& linked_after,std::span<const dsp::ModuleExecutionBinding> linked_bindings,
    const m10_frozen::P2NativeProductWorkerScope& owners) {
    if(!transaction.after_matches(typed_after,linked_after,linked_bindings))return {};
    const auto& preview=transaction.graphs().preview();
    if(!preview.render_owner_matches(owners))return {};
    const auto job=NativeDraftJob::create(preview.rollback_ordinary(),preview.ordinary(),owners);
    if(!job)return {};
    const auto predicted=job->execute();
    if(!predicted||!job->result_has_expected_scope(*predicted.value()))return {};
    const auto bindings=typed_after.execution_bindings();
    const auto src=owners.current_prepared->view();
    const auto request=render::RenderRequest::create(src,src.absolute_range(),typed_after.chain(),
        bindings,owners.maximum_block_frames);
    if(!request)return {};
    const auto actual=render::render_preview(*request.value(),*typed_after.registry_snapshot());
    if(!actual||!job->result_has_expected_scope(*actual.value())||!job->still_current(owners))return {};
    return compare_pcm(predicted.value()->view(),actual.value()->view());
}
} // namespace rgsml::app::l3_automatch::canonical
