#pragma once
#include "l3_canonical_idir_experiment.hpp"
namespace rgsml::app::l3_automatch::canonical {
struct IDIRComparison final {
    IDIRExperimentResult whole_block;
    IDIRExperimentResult coordinate_pair;
    bool same_attempt_count{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Comparison only. Equal cap is not equal actual work; record both.
// No cross-arm cache sharing or reuse of the first arm's final center.
template<class Evaluate>
[[nodiscard]] inline std::optional<IDIRComparison> compare_idir_schedules(
    const Baseline& baseline,const CandidateDraft& initial,const NativeDraftQualification& measured,
    const m10_frozen::TargetCost& fixed,const CoordinateInventory& inventory,
    IDIRPolicy policy,Evaluate&& evaluate,bool pair_first=false,
    const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_idir_policy(policy))return {};
    const auto cancelled=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(cancelled())return {};
    auto whole=policy,pairs=policy;
    whole.balanced_residual_priority=false;whole.coordinate_pair_blocks=false;
    pairs.balanced_residual_priority=true;pairs.coordinate_pair_blocks=true;
    const auto run=[&](const IDIRPolicy& p) {
        return run_idir_experiment(baseline,initial,measured,fixed,inventory,p,evaluate,cancellation);
    };
    auto first=run(pair_first?pairs:whole);
    if(!first||cancelled()||first->ledger.stop==IDIRStop::cancelled)return {};
    auto second=run(pair_first?whole:pairs);
    if(!second||cancelled()||second->ledger.stop==IDIRStop::cancelled)return {};
    if(!first->ledger.reconciled()||!second->ledger.reconciled())return {};
    const bool equal=first->ledger.attempts.size()==second->ledger.attempts.size();
    if(pair_first)return IDIRComparison{std::move(*second),std::move(*first),equal};
    return IDIRComparison{std::move(*first),std::move(*second),equal};
}
} // namespace rgsml::app::l3_automatch::canonical
