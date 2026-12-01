#pragma once
#include "l3_canonical_seed_screen_reduce.hpp"
#include <atomic>
#include <chrono>
#include <functional>
namespace rgsml::app::l3_automatch::canonical {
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
        reduce_seed_observation(out,draft,fixed,std::move(trial),std::move(evidence),
            std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count());
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
