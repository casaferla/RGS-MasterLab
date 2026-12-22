#pragma once
#include "l3_canonical_seed_screen.hpp"
namespace rgsml::app::l3_automatch::canonical {
[[nodiscard]] inline std::optional<SeedScreenResult> screen_native_canonical_seeds(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const m10_frozen::P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,std::size_t limit,const std::atomic<bool>* cancellation=nullptr) {
    if(!file_based_lra_policy_attested)return {};
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!assessment.valid_current||assessment.all_requested_targets_met)return {};
    const auto fixed_target=m10_frozen::diagnostic_native_target_loss(
        fixed,fixed.measured_fixed,amount,assessment.corrective);
    return screen_canonical_seeds(stream,fixed_target,limit,[&](const CandidateDraft& trial)
        ->std::optional<NativeDraftQualification> {
        const auto job=NativeDraftJob::create(baseline,trial,owners);
        if(!job)return {};
        auto observed=qualify_native_draft(*job,owners,originals,fixed,spec,generation,
            amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
        const auto ticket=qualification_ticket(*job,owners,generation,fixed.exact_fixed_ticket);
        if(!observed||!ticket||observed->ticket!=*ticket||!job->still_current(owners))return {};
        return observed;
    },cancellation);
}
} // namespace rgsml::app::l3_automatch::canonical
