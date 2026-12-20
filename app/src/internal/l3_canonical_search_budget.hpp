#pragma once
#include "l3_canonical_idir_policy.hpp"
#include <algorithm>
#include <optional>

namespace rgsml::app::l3_automatch::canonical {
// Counts attempted candidate qualifications, including failures. Fixed
// and original measurements are prerequisite costs, not charged here.
struct SearchBudget final {
    std::uint32_t total_attempts{32U};
    std::uint32_t seed_attempts{8U};
    std::uint32_t reserved_fresh_attempts{1U};
    IDIRPolicy refinement{};
    std::uint32_t complement_attempts{}; // opt-in, within total cap
    std::uint32_t peak_repair_attempts{}; // mutually exclusive experimental round
    std::uint32_t tonal_gain_attempts{}; // separate measured post-PEQ experiment
    std::uint32_t mbeq_repair_attempts{}; // V2 measured-veto backoff, within same cap
};
// Same host ceiling and fresh reservation as V1; the qualification
// arm changes the exploration allocation, not the measurement contract.
[[nodiscard]] inline SearchBudget v2_seed_budget(SearchBudget baseline={}) noexcept {
    baseline.seed_attempts=16U;
    return baseline;
}
[[nodiscard]] inline bool valid_search_budget(const SearchBudget& budget) noexcept {
    return budget.total_attempts>0U&&budget.total_attempts<=m10_frozen::kMaxRenderAnalyzeAttempts&&
        budget.seed_attempts>0U&&budget.seed_attempts<=32U&&budget.seed_attempts<budget.total_attempts&&
        budget.reserved_fresh_attempts==1U&&
        budget.complement_attempts<=3U&&budget.peak_repair_attempts<=2U&&budget.tonal_gain_attempts<=2U&&
        (static_cast<unsigned>(budget.complement_attempts>0U)+static_cast<unsigned>(budget.peak_repair_attempts>0U)+
         static_cast<unsigned>(budget.tonal_gain_attempts>0U)<=1U)&&
        budget.mbeq_repair_attempts<=2U&&
        (!budget.mbeq_repair_attempts||(!budget.peak_repair_attempts&&!budget.tonal_gain_attempts))&&
        budget.seed_attempts+budget.complement_attempts+budget.peak_repair_attempts+budget.tonal_gain_attempts+budget.mbeq_repair_attempts+
            budget.reserved_fresh_attempts<budget.total_attempts&&
        valid_idir_policy(budget.refinement);
}
// A bounded V2 Joint complement phase is charged to the same host cap.
// Leave the original policy intact when no legal reserve fits.
[[nodiscard]] inline SearchBudget v2_joint_complement_budget(SearchBudget budget,bool spectral_coexistence=false) noexcept {
    if(!valid_search_budget(budget)||budget.complement_attempts||budget.peak_repair_attempts||budget.tonal_gain_attempts)
        return budget;
    for(std::uint32_t count=spectral_coexistence?3U:2U;count>0U;--count){
        auto proposed=budget;proposed.complement_attempts=count;
        if(valid_search_budget(proposed))return proposed;
    }
    return budget;
}
// Reserve one extra native screening slot only when the caller has a
// full mixed pool and no legal redundant tonal replacement. This trades
// one possible IDIR attempt for an MBEQ observation; never another render
// above the same host cap, and never the independent fresh replay.
[[nodiscard]] inline std::optional<SearchBudget> v2_mbeq_extra_seed_budget(
    const SearchBudget& budget) noexcept {
    if(!valid_search_budget(budget)||budget.seed_attempts>=32U)return {};
    auto proposed=budget;
    ++proposed.seed_attempts;
    if(!valid_search_budget(proposed))return {};
    return proposed;
}
[[nodiscard]] inline std::optional<IDIRPolicy> remaining_refinement_budget(
    const SearchBudget& budget,std::size_t attempted_seeds,std::size_t attempted_complements=0U,
    std::size_t attempted_repairs=0U,std::size_t attempted_tonal_gain=0U,std::size_t attempted_mbeq_repairs=0U) {
    if(!valid_search_budget(budget)||attempted_seeds>budget.seed_attempts||
       attempted_complements>budget.complement_attempts||attempted_repairs>budget.peak_repair_attempts||attempted_tonal_gain>budget.tonal_gain_attempts)return {};
    if(attempted_mbeq_repairs>budget.mbeq_repair_attempts)return {};
    const auto remaining=budget.total_attempts-budget.reserved_fresh_attempts-attempted_seeds-attempted_complements-attempted_repairs-attempted_tonal_gain-attempted_mbeq_repairs;
    auto policy=budget.refinement;
    policy.max_attempts=static_cast<std::uint32_t>((std::min)(remaining,
        static_cast<std::size_t>(policy.max_attempts)));
    if(!valid_idir_policy(policy))return {};
    return policy;
}
} // namespace rgsml::app::l3_automatch::canonical
