#pragma once
#include "l3_canonical_native_qualification.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Host-owned trial qualification. No selection policy, no live Apply authority.
// The caller supplies the authenticated context established before search.
// This extraction preserves the V1 trial checks and their order exactly.
[[nodiscard]] inline std::optional<NativeDraftQualification> evaluate_host_native_trial(
    const Baseline& baseline,const CandidateDraft& trial,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const QualificationContext& context,
    const std::atomic<bool>* cancellation=nullptr,
    NativeTonalRetention retention=NativeTonalRetention::none) {
    if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
    const auto job=NativeDraftJob::recreate(baseline,trial,owners);
    if(!job)return {};
    auto observed=qualify_native_draft(*job,owners,originals,fixed,spec,generation,
        amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation,QualificationPass::candidate,nullptr,retention);
    const auto ticket=qualification_ticket(*job,owners,generation,fixed.exact_fixed_ticket);
    if(!observed||!ticket||observed->ticket!=*ticket||!observed->context||
       !observed->context->matches(context)||!job->still_current(owners))return {};
    return observed;
}
} // namespace rgsml::app::l3_automatch::canonical
