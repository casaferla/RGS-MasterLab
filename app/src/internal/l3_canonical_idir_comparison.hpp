#pragma once
#include "l3_canonical_idir_experiment.hpp"
#include <chrono>
namespace rgsml::app::l3_automatch::canonical {
struct IDIRComparison final {
    IDIRExperimentResult whole_block;
    IDIRExperimentResult coordinate_pair;
    bool same_attempt_count{};
    std::int64_t whole_block_elapsed_us{},coordinate_pair_elapsed_us{};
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
    const auto first_start=std::chrono::steady_clock::now();
    auto first=run(pair_first?pairs:whole);
    const auto first_elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now()-first_start).count();
    if(!first||cancelled()||first->ledger.stop==IDIRStop::cancelled)return {};
    const auto second_start=std::chrono::steady_clock::now();
    auto second=run(pair_first?whole:pairs);
    const auto second_elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now()-second_start).count();
    if(!second||cancelled()||second->ledger.stop==IDIRStop::cancelled)return {};
    if(!first->ledger.reconciled()||!second->ledger.reconciled())return {};
    const bool equal=first->ledger.attempts.size()==second->ledger.attempts.size();
    if(pair_first)return IDIRComparison{std::move(*second),std::move(*first),equal,second_elapsed,first_elapsed};
    return IDIRComparison{std::move(*first),std::move(*second),equal,first_elapsed,second_elapsed};
}
} // namespace rgsml::app::l3_automatch::canonical
