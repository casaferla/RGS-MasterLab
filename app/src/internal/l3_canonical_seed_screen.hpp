#pragma once
#include "l3_canonical_seed_stream.hpp"
#include "l3_canonical_attempt_observation.hpp"
#include "l3_native_residual_reconcile.hpp"
#include <atomic>
#include <chrono>
#include <functional>
namespace rgsml::app::l3_automatch::canonical {
struct SeedScreenEntry final {
    std::size_t stream_index{};
    bool measured{},admissible{};
    std::optional<double> balanced_target;
    std::optional<AttemptObservation> observation{};
    std::int64_t elapsed_us{};
};
struct SeedScreenResult final {
    std::vector<SeedScreenEntry> trials;
    std::optional<std::size_t> winner;
    std::optional<NativeDraftQualification> evidence;
    bool cancelled{},budget_exhausted{};
    std::optional<std::int64_t> first_admissible_us;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Diagnostic seed comparison only, not authoritative M10 ranking.
template<class Evaluate>
[[nodiscard]] inline std::optional<SeedScreenResult> screen_canonical_seeds(
    const std::vector<SeedStreamEntry>& stream,const m10_frozen::TargetCost& fixed,
    std::size_t limit,Evaluate&& evaluate,const std::atomic<bool>* cancellation=nullptr) {
    if(!fixed.valid_measured()||stream.empty()||limit==0U||limit>32U)return {};
    SeedScreenResult out;
    using Clock=std::chrono::steady_clock;
    const auto started=Clock::now();
    const auto cancelled=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    std::vector<m10_frozen::ExactCacheBytes> seen;
    std::optional<double> best;
    for(std::size_t i=0;i<stream.size();++i) {
        if(cancelled()){out.cancelled=true;out.winner.reset();out.evidence.reset();return out;}
        const auto& item=stream[i];
        if((item.disposition==SeedDisposition::ready)!=item.candidate.has_value())return {};
        if(!item.candidate)continue;
        if(out.trials.size()>=limit){out.budget_exhausted=true;break;}
        const auto& draft=*item.candidate;
        if(draft.candidate_identity.empty()||
           std::find(seen.begin(),seen.end(),draft.candidate_identity)!=seen.end())return {};
        seen.push_back(draft.candidate_identity);
        SeedScreenEntry trial{i,false,false,{}};
        const auto trial_started=Clock::now();
        auto evidence=std::invoke(evaluate,draft);
        trial.elapsed_us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-trial_started).count();
        if(cancelled()){out.trials.push_back(trial);out.cancelled=true;out.winner.reset();out.evidence.reset();return out;}
        if(evidence&&evidence->candidate_identity==draft.candidate_identity&&!evidence->ticket.empty()) {
            trial.measured=evidence->target.valid_measured();
            trial.observation=summarize_attempt(*evidence);
            if(evidence->admissible_diagnostic()&&evidence->target.effective_coverage==fixed.effective_coverage&&
               reconcile_binding_residuals(evidence->residuals,evidence->target)) {
                trial.balanced_target=m10_frozen::balanced_native_target_loss(fixed,evidence->target);
                trial.admissible=trial.balanced_target.has_value();
                if(trial.admissible&&!out.first_admissible_us)
                    out.first_admissible_us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count();
                if(trial.admissible&&(!best||*trial.balanced_target<*best)) {
                    best=trial.balanced_target;out.winner=i;out.evidence=std::move(evidence);
                }
            }
        }
        out.trials.push_back(trial);
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
