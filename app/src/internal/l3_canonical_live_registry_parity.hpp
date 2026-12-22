#pragma once
#include "l3_canonical_apply_preflight.hpp"
#include "l3_canonical_native_job.hpp"
#include "l3_canonical_pcm_comparison.hpp"
#include "../mastering_chain_state.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Diagnostic bridge for the distinct immutable offline execution
// registry and actual MANUAL Product registry. Version/codec equality
// is necessary, never sufficient to establish identical PCM.
[[nodiscard]] inline std::optional<PcmComparison> compare_live_registry_candidate_pcm(
    const Baseline& baseline,const CandidateDraft& candidate,const MasteringChainState& live,
    const m10_frozen::P2NativeProductWorkerScope& owners) {
    const auto registry=live.registry_snapshot();
    if(!registry||!exact_draft_current(baseline,candidate,live.chain(),live.execution_bindings()))return {};
    const auto actual_before=m10_frozen::exact_native_graph_content(live.chain(),live.execution_bindings(),*registry);
    if(!actual_before||*actual_before!=baseline.graph_identity)return {};
    const auto nodes=candidate.chain.instances();
    auto graph=dsp::ProcessingChain::restore(*registry,candidate.chain.context(),candidate.chain.revision(),
        {nodes.begin(),nodes.end()});
    if(!graph)return {};
    const auto actual_after=m10_frozen::exact_native_graph_content(*graph.value(),candidate.bindings,*registry);
    if(!actual_after||*actual_after!=candidate.candidate_identity)return {};
    for(std::size_t i=0;i<nodes.size();++i)
        if(!registry->create_module(nodes[i].module_type_id(),candidate.bindings[i].parameters))return {};
    auto typed=live.prepare_explicit_manual_preset_state(*graph.value(),candidate.bindings);
    if(!typed||typed.value()->registry_snapshot()!=registry||typed.value()->chain_id()!=live.chain_id())return {};
    const auto bindings=typed.value()->execution_bindings();
    const auto exact=m10_frozen::exact_native_graph_content(typed.value()->chain(),bindings,*registry);
    if(!exact||*exact!=candidate.candidate_identity)return {};
    const auto job=NativeDraftJob::create(baseline,candidate,owners);
    if(!job)return {};
    const auto expected=job->execute();
    if(!expected||!job->result_has_expected_scope(*expected.value()))return {};
    const auto source=owners.current_prepared->view();
    const auto request=render::RenderRequest::create(source,source.absolute_range(),
        typed.value()->chain(),bindings,owners.maximum_block_frames);
    if(!request)return {};
    const auto actual=render::render_preview(*request.value(),*registry);
    if(!actual||!job->result_has_expected_scope(*actual.value())||!job->still_current(owners))return {};
    return compare_pcm(expected.value()->view(),actual.value()->view());
}
} // namespace rgsml::app::l3_automatch::canonical
