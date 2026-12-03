#pragma once
#include "l3_legacy_correction_ordinary_bridge.hpp"
#include "l3_canonical_apply_preview.hpp"
#include "l3_canonical_live_registry_scope.hpp"
#include "l3_native_qt_product_session.hpp"

namespace rgsml::app::l3_automatch::canonical {
[[nodiscard]] inline std::optional<Baseline> capture_legacy_ordinary_baseline(
    const NativeQtProductSession& session,const m10_frozen::P2NativeProductWorkerScope& owners) {
    const auto primary=read_ordinary_primary_identity(session.baseline.document().extensions);
    if(!primary)return {};
    if(!primary.value()->has_value())
        return capture(owners.frozen_registry,owners.frozen_manual,owners.frozen_manual_bindings);
    const auto& identity=primary.value()->value();
    if(session.baseline.document().pipeline.masteringChainId!=identity.chain_id)return {};
    const auto& ids=identity.ids;
    return capture_additive_baseline(owners.frozen_registry,owners.frozen_manual,owners.frozen_manual_bindings,
        {ids.gain,ids.eq,ids.dynamic_eq,ids.transient,ids.compressor,ids.stereo,ids.p2});
}
[[nodiscard]] inline std::optional<m10_frozen::P2NativeProductWorkerScope> capture_legacy_ordinary_scope(
    const NativeQtProductSession& session) {
    const auto primary=read_ordinary_primary_identity(session.baseline.document().extensions);
    if(!primary)return {};
    if(primary.value()->has_value()&&
       session.baseline.document().pipeline.masteringChainId!=primary.value()->value().chain_id)return {};
    return capture_canonical_live_registry_scope(session.capture,
        primary.value()->has_value()?&primary.value()->value():nullptr);
}

// Reuse the already measured legacy winner, original P/G observations and
// Fixed. No second optimization, no projection into singleton slots, no
// claim that an accepted legacy receipt verifies a different ordinary graph.
struct LegacyOrdinaryRecovery final {
    CandidateDraft candidate;
    NativeDraftQualification measured;
    FreshNativeReplay fresh;
    ApplyPreview preview;
    std::shared_ptr<const m11_frozen::NativeFixedPopulation> fixed;
    [[nodiscard]] constexpr bool authorizes_publication()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<LegacyOrdinaryRecovery> qualify_legacy_winner_as_ordinary(
    const NativeQtProductSession& session,const NativeQtSearchWorkerResult& completed,
    const SeedPermissions& permissions,m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,
    const std::atomic<bool>* cancellation=nullptr) {
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!allocate||!permissions.allow_ordinary_additions||
       !completed.originals||!completed.result.fixed||
       session.expected.exact_existing_linked_snapshot||
       session.baseline.document().referenceMatch!=project::OpaqueJsonValue::empty_object())return {};
    const auto& policy=session.policy;
    const auto legacyOwners=session.capture.native_worker_scope();
    const auto owners=capture_legacy_ordinary_scope(session);
    if(!owners)return {};
    const auto base=capture_legacy_ordinary_baseline(session,*owners);
    const auto accepted=build_native_qt_measured_plan(session.capture,policy,completed,session.plan_id,session.controller_id);
    if(!base||!accepted)return {};
    const auto staged=m12_frozen::stage_current_native_search_winner(*accepted,completed.result.search,
        legacyOwners,policy.exact_generation);
    if(!staged||stopped())return {};
    std::vector<dsp::ModuleInstanceId> ids;
    const auto node_count=staged.value()->chain.instances().size();
    ids.reserve(node_count);
    for(std::size_t i=0;i<node_count;++i){
        if(stopped())return {};
        const auto id=dsp::ModuleInstanceId::from_uuid(allocate());
        if(!id)return {};
        ids.push_back(*id.value());
    }
    const auto bridge=stage_legacy_correction_as_ordinary(base->registry,base->chain,base->bindings,
        staged.value()->chain,staged.value()->exact_bindings,ids,session.protected_ids);
    if(!bridge)return {};
    const auto job=NativeDraftJob::create_additions(*base,bridge->additions,*owners,session.protected_ids);
    if(!job||job->candidate().candidate_identity!=bridge->staged.after_identity||
       !delta_permitted(*base,job->candidate(),permissions)||
       !protected_product_p2_unchanged(*base,job->candidate()))return {};
    const auto& fixed=*completed.result.fixed;
    auto spec=session.capture.common_spec.prepared;
    spec.candidate_activity=policy.candidate_activity;
    auto measured=qualify_native_draft(*job,*owners,*completed.originals,fixed,spec,policy.exact_generation,
        policy.amount,policy.requested,policy.independent_ceiling_db_tp,policy.file_based_lra_policy_attested,cancellation);
    if(!measured||!measured->admissible_diagnostic()||stopped())return {};
    // Reconcile all 27 native bindings and M08 with the exact legacy winner
    // before accepting the translated graph. These are not interchangeable
    // identities: the new ordinary graph has its own independent ticket.
    const auto& search=completed.result.search;
    const auto& winner=search.refinement->candidate_refinements[*search.refinement->winning_refinement_index].numerical.winner;
    const m13_frozen::M13FreshNativePopulation actual{{},measured->native_population};
    if(!winner.native_prediction||
       !m13_frozen::compare_m13_accepted_and_fresh_native_bindings(winner.native_prediction->native_population,actual,true).complete_passing_evidence()||
       !m13_frozen::compare_m13_accepted_and_fresh_native_proximity(winner.native_prediction->native_population,
           actual,policy.requested,true).conformance.all_required_pass())return {};
    auto fresh=FreshNativeReplay::execute(*base,job->candidate(),*measured,*owners,*completed.originals,fixed,spec,
        policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
        policy.file_based_lra_policy_attested,cancellation);
    if(!fresh||!fresh->conformance().native_numerical_evidence_passed()||stopped())return {};
    const auto empty=dsp::ProcessingChain::restore(*base->registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},session.capture.linked_revision,{});
    if(!empty)return {};
    auto preview=ApplyPreview::stage(*base,job->candidate(),*measured,*fresh,*owners,fixed,
        policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
        *empty.value(),{},permissions,false);
    if(!preview)return {};
    return LegacyOrdinaryRecovery{job->candidate(),std::move(*measured),std::move(*fresh),std::move(*preview),
        std::make_shared<const m11_frozen::NativeFixedPopulation>(fixed)};
}
} // namespace rgsml::app::l3_automatch::canonical
