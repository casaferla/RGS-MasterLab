#pragma once
#include "l3_canonical_clean_apply_transaction.hpp"
#include "l3_canonical_project_chain_decode.hpp"
#include "l3_canonical_pcm_comparison.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A third independent execution from serialized Project carrier values,
// not the cached winning PCM or staged MasteringChainState. This is
// prepublication evidence only, not a Product or formal M13 receipt.
[[nodiscard]] inline std::optional<PcmComparison> compare_clean_project_replay_pcm(
    const CleanApplyTransaction& transaction,const project::ProjectSnapshot& readback,
    const m10_frozen::P2NativeProductWorkerScope& owners) {
    if(!transaction.project().after_matches(readback)||
       !project_owner_locators_match(readback.document(),owners.current_owner))return {};
    const auto& preview=transaction.typed().graphs().preview();
    if(!preview.render_owner_matches(owners))return {};
    const auto location=locate_project_graphs(readback.document(),
        transaction.typed().staged_ordinary().chain_id(),transaction.project().linked_id());
    if(!location)return {};
    if(location->linked&&!readback.document().chains[*location->linked].modules.empty())return {};
    const auto decoded=decode_ordinary_project_chain(readback.document().chains[location->ordinary],
        owners.frozen_registry);
    if(!decoded||decoded->graph_identity!=preview.ordinary().candidate_identity)return {};
    const auto job=NativeDraftJob::create(preview.rollback_ordinary(),preview.ordinary(),owners);
    if(!job)return {};
    const auto predicted=job->execute();
    if(!predicted||!job->result_has_expected_scope(*predicted.value()))return {};
    const auto source=owners.current_prepared->view();
    const auto request=render::RenderRequest::create(source,source.absolute_range(),decoded->chain,
        decoded->bindings,owners.maximum_block_frames);
    if(!request)return {};
    const auto actual=render::render_preview(*request.value(),*decoded->registry);
    if(!actual||!job->result_has_expected_scope(*actual.value())||!job->still_current(owners))return {};
    return compare_pcm(predicted.value()->view(),actual.value()->view());
}
} // namespace rgsml::app::l3_automatch::canonical
