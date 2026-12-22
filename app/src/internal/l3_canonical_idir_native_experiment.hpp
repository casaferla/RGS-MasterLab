#pragma once
#include "l3_canonical_idir_experiment.hpp"

namespace rgsml::app::l3_automatch::canonical {
// One initial full qualification, then an explicitly bounded additional
// trial budget. No second solver on the live Product path. Every callback
// creates a fresh exact canonical job; stale ownership refuses the trial.
[[nodiscard]] inline std::optional<IDIRExperimentResult> run_native_idir_experiment(
    const Baseline& baseline,const CandidateDraft& initial,const CoordinateInventory& inventory,
    const m10_frozen::P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const IDIRPolicy& policy,
    const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_idir_policy(policy)||!file_based_lra_policy_attested||
       (cancellation&&cancellation->load(std::memory_order_acquire)))return {};
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!assessment.valid_current||assessment.all_requested_targets_met)return {};
    const auto fixed_target=m10_frozen::diagnostic_native_target_loss(
        fixed,fixed.measured_fixed,amount,assessment.corrective);
    if(!fixed_target.valid_measured())return {};
    const auto evaluate=[&](const CandidateDraft& trial)->std::optional<NativeDraftQualification> {
        if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
        const auto job=NativeDraftJob::create(baseline,trial,owners);
        if(!job)return {};
        auto observed=qualify_native_draft(*job,owners,originals,fixed,spec,generation,
            amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
        const auto ticket=qualification_ticket(*job,owners,generation,fixed.exact_fixed_ticket);
        if(!observed||!ticket||observed->ticket!=*ticket||!job->still_current(owners))return {};
        return observed;
    };
    const auto first=evaluate(initial);
    if(!first)return {};
    return run_idir_experiment(baseline,initial,*first,fixed_target,inventory,policy,evaluate,cancellation);
}
} // namespace rgsml::app::l3_automatch::canonical
