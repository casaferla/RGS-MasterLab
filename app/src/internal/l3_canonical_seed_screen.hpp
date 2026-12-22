#pragma once
#include "l3_canonical_seed_screen_plan.hpp"
#include "l3_canonical_incumbent_preview.hpp"
#include <atomic>
#include <chrono>
#include <functional>
namespace rgsml::app::l3_automatch::canonical {
// Diagnostic seed comparison only, not authoritative M10 ranking.
template<class Evaluate>
[[nodiscard]] inline std::optional<SeedScreenResult> screen_canonical_seeds(
    const std::vector<SeedStreamEntry>& stream,const m10_frozen::TargetCost& fixed,
    std::size_t limit,Evaluate&& evaluate,const std::atomic<bool>* cancellation=nullptr,
    IncumbentPreview* preview=nullptr) {
    const auto plan=plan_seed_screen(stream,fixed,limit);
    if(!plan)return {};
    SeedScreenResult out;out.budget_exhausted=plan->budget_exhausted;
    using Clock=std::chrono::steady_clock;
    const auto started=Clock::now();
    const auto cancelled=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    for(const auto i:plan->indices) {
        if(cancelled()){out.cancelled=true;out.winner.reset();out.evidence.reset();return out;}
        const auto& draft=*stream[i].candidate;
        SeedScreenEntry trial{i,false,false,{}};
        const auto trial_started=Clock::now();
        auto evidence=std::invoke(evaluate,draft);
        trial.elapsed_us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-trial_started).count();
        if(cancelled()){out.trials.push_back(trial);out.cancelled=true;out.winner.reset();out.evidence.reset();return out;}
        reduce_seed_observation(out,draft,fixed,std::move(trial),std::move(evidence),
            std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count());
        if(preview&&out.evidence&&!cancelled())preview->publish(*out.evidence,fixed,PreviewPhase::seed);
    }
    if(cancelled()){out.cancelled=true;out.winner.reset();out.evidence.reset();}
    out.wall_elapsed_us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count();
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
