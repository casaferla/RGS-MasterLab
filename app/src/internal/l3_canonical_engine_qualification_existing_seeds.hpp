#pragma once
#include "l3_canonical_engine_seed_contract.hpp"

namespace rgsml::app::l3_automatch::canonical {
// QualificationSeed uses only existing active instances; it deliberately
// never calls the V1 analytical bank or requests a new graph identity.
// All probes still enter the same host's native evaluator.
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> build_qualification_existing_seeds(
    const EngineSeedRequest& request,const std::atomic<bool>* cancellation=nullptr) {
    if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
    if(!valid_search_budget(request.budget))return {};
    const auto existing=existing_instance_seeds(request.baseline,request.sample_rate,
        request.permissions,request.corrective,request.budget.refinement.step,
        request.budget.seed_attempts,request.p2_policy);
    if(!existing||(cancellation&&cancellation->load(std::memory_order_acquire)))return {};
    return merge_ordinary_seed_streams(request.baseline,*existing,
        std::span<const AnchoredOrdinarySeed>{},request.sample_rate,request.permissions,
        request.corrective,request.budget.seed_attempts,request.p2_policy);
}
} // namespace rgsml::app::l3_automatch::canonical
