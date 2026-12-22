#pragma once
#include "l3_native_qt_search_capture.hpp"
#include "l3_m05m06_product_qt_original_pair_worker.hpp"
#include "l3_native_automatch_worker.hpp"
#include "offline_processing_profile_request.hpp"

namespace rgsml::app::l3_automatch {
struct NativeQtSearchPolicy final {
    m10_frozen::NativeDefinitionPolicy definitions;
    std::string exact_generation;
    m09_frozen::ExactBytes generation_and_policy;
    m09_frozen::ExactBytes accepted_dependencies;
    m08_frozen::AmountConfig amount;
    std::array<bool,4> requested{};
    double independent_ceiling_db_tp{};
    bool exact_current_endpoint_safety_attested{};
    bool file_based_lra_policy_attested{};
    bool exact_event_context{};
    m10_frozen::AuthoritativeCostInput constraints;
    std::optional<m09_frozen::NativeOwnedP2Seed> owned_p2{};
    bool qualify_independent_original_pair{}; // explicit test-only opt-in, default off
    bool qualify_independent_analyzers{}; // explicit test-only opt-in, default off
    std::shared_ptr<const offline::PlaybackAdmission> playback_admission;
    bool qualify_independent_candidate_pairs{}; // replay-only
    bool allow_mixed_direction_proposal{}; // candidate only; full M11/M16 unchanged
    bool allow_crest_probe{};
    std::shared_ptr<CandidateActivity> candidate_activity{};
    // Live resource preference only. Not a numerical owner identity.
    std::shared_ptr<const offline::ProcessingProfileRequest> processing_profile{};
};
struct NativeQtSearchWorkerResult final {
    std::shared_ptr<const OriginalPreparedReferenceNativeFacts> originals;
    NativeAutoMatchWorkerResult result;
    std::int64_t original_pair_ms{};
    bool original_pair_dedicated{};
    std::int64_t original_pair_overlap_us{};
    [[nodiscard]] constexpr bool authorizes_product_publication()const noexcept{return false;}
};
// Worker reads only immutable capture/policy/UUID allocator. The
// original Qt owner must revalidate the capture on return before M12.
[[nodiscard]] inline NativeQtSearchWorkerResult run_native_qt_search_worker(
    const NativeQtSearchCapture& captured,const NativeQtSearchPolicy& policy,
    m09_frozen::NativeOwnerAllocations::AllocateUuid allocate_uuid,
    std::span<const core::Uuid> protected_ids,
    const std::atomic<bool>* cancellation=nullptr,
    std::optional<m09_frozen::NativeControllerRoleContext> controller_context={})
{
    NativeQtSearchWorkerResult out;
    const auto cancelled=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(cancelled()){out.result.phase=NativeAutoMatchWorkerPhase::cancelled;return out;}
    if(!captured.execution_registry||!captured.current.job.fixed_only()||
       !m10_frozen::valid_native_definition_policy(policy.definitions)||
       policy.exact_generation.empty()||policy.generation_and_policy.empty()||
       policy.accepted_dependencies.empty())return out;
    const auto pair_start=std::chrono::steady_clock::now();
    OriginalPairQualification qualification{policy.qualify_independent_original_pair,false,0,
        policy.playback_admission};
    auto pair=[&] {
        const CandidateActivity::Scope global{policy.candidate_activity,candidate_requested_domains(policy.requested)};
        return measure_product_qt_original_pair_native_worker(captured.current,
            captured.common_spec.prepared,captured.common_spec.reference,captured.common_spec.common,
            policy.definitions.exact_density_floor,policy.file_based_lra_policy_attested,
            policy.file_based_lra_policy_attested,cancellation,&qualification);
    }();
    out.original_pair_dedicated=qualification.dedicated;
    out.original_pair_overlap_us=qualification.overlap_us;
    out.original_pair_ms=native_elapsed_ms(pair_start);
    if(cancelled()){out.result.phase=NativeAutoMatchWorkerPhase::cancelled;return out;}
    if(!pair){out.result.phase=NativeAutoMatchWorkerPhase::unavailable_fixed;return out;}
    out.originals=std::make_shared<const OriginalPreparedReferenceNativeFacts>(std::move(*pair.value()));
    const auto owners=captured.native_worker_scope();
    // A live active final P2 is AFTER the insertion point. Its output
    // cannot attest an exact pre-terminal Stereo/M-S insertion width.
    const auto manual=owners.frozen_manual.instances();
    const bool exact_fixed_stereo_insertion=std::none_of(manual.begin(),manual.end(),[](const auto& n){
        return n.active()&&n.module_type_id()=="rgsml.dsp.streaming-true-peak-limiter";
    });
    NativeAutoMatchWorkerInputs input{owners,*out.originals,captured.common_spec.prepared,
        policy.exact_generation,policy.generation_and_policy,captured.current.job.ticket_identity(),
        captured.linked_revision,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
        policy.exact_current_endpoint_safety_attested,policy.file_based_lra_policy_attested,
        policy.exact_event_context,exact_fixed_stereo_insertion,{},policy.constraints,policy.owned_p2,pair_start,true,
        policy.qualify_independent_analyzers,policy.qualify_independent_candidate_pairs,policy.allow_mixed_direction_proposal,policy.allow_crest_probe};
    input.native_spec.playback_admission=policy.playback_admission;
    input.native_spec.candidate_activity=policy.candidate_activity;
    out.result=run_native_automatch_with_owner_allocations(std::move(input),policy.definitions,
        std::move(allocate_uuid),protected_ids,policy.accepted_dependencies,cancellation,
        std::move(controller_context));
    return out;
}
} // namespace rgsml::app::l3_automatch
