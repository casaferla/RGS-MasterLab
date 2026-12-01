#pragma once
#include "l3_canonical_search_budget.hpp"
#include "l3_canonical_search_coordinates.hpp"
#include "l3_canonical_seed_screen.hpp"
#include "l3_canonical_parallel_seed_screen.hpp"
#include "l3_canonical_idir_experiment.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct SearchExperiment final {
    SeedScreenResult screen;
    std::optional<IDIRExperimentResult> refinement;
    std::optional<CoordinateInventory> original_anchor;
    std::size_t qualification_attempts{};
    bool cancelled{},no_improvement{},refinement_unavailable{};
    bool parallel_seeds_requested{};
    std::size_t companion_seed_completions{},serial_seed_fallbacks{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Experimental search, not an authoritative M10 solver. A single measured
// seed is reused as the initial IDIR observation, never rendered twice.
// The final fresh replay is reserved but performed by the native wrapper.
template<class Evaluate,class Coordinates>
[[nodiscard]] inline std::optional<SearchExperiment> run_search_experiment(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const m10_frozen::TargetCost& fixed,const SearchBudget& budget,
    const SeedPermissions& permissions,Evaluate&& evaluate,Coordinates&& coordinates,
    const std::atomic<bool>* cancellation=nullptr,SeedParallelContext* parallel=nullptr) {
    if(!valid_search_budget(budget)||!fixed.valid_measured()||
       (parallel&&parallel->controls.cancellation!=cancellation))return {};
    SearchExperiment out;
    const auto stopped=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    for(const auto& entry:stream)
        if(entry.candidate&&!delta_permitted(baseline,*entry.candidate,permissions))return {};
    const auto measure=[&](const CandidateDraft& draft)->std::optional<NativeDraftQualification> {
        if(stopped()||!delta_permitted(baseline,draft,permissions)||
           out.qualification_attempts>=budget.total_attempts-budget.reserved_fresh_attempts)return {};
        ++out.qualification_attempts;
        return std::invoke(evaluate,draft);
    };
    if(parallel) {
        // All stream permissions checked on the owner above. The seed
        // plan caps dispatch; workers never touch the shared serial
        // budget counter or incumbent. Count actual joined invocations
        // before any dependent IDIR qualification is allowed.
        out.parallel_seeds_requested=true;
        auto batch=screen_canonical_seeds_parallel(stream,fixed,budget.seed_attempts,evaluate,*parallel);
        if(!batch||batch->invocations>budget.seed_attempts)return {};
        out.qualification_attempts=batch->invocations;
        out.companion_seed_completions=batch->companion_completed;
        out.serial_seed_fallbacks=batch->serial_fallbacks;
        out.screen=std::move(batch->screen);
    }else{
        auto screen=screen_canonical_seeds(stream,fixed,budget.seed_attempts,measure,cancellation);
        if(!screen)return {};
        out.screen=std::move(*screen);
    }
    if(stopped()||out.screen.cancelled){out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();return out;}
    if(!out.screen.winner||!out.screen.evidence)return out;
    if(*out.screen.winner>=stream.size()||!stream[*out.screen.winner].candidate)return {};
    const auto& seed=*stream[*out.screen.winner].candidate;
    const auto anchor=std::invoke(coordinates,seed);
    const auto policy=remaining_refinement_budget(budget,out.screen.trials.size());
    if(!policy)return {};
    if(!anchor){out.refinement_unavailable=true;return out;}
    if(anchor->center_identity!=seed.candidate_identity)return {};
    std::vector<CoordinateRequest> requests;
    for(const auto& item:anchor->bindings)requests.push_back(item.request);
    const auto approved=search_coordinates(baseline,seed,requests,anchor->sample_rate,permissions);
    if(!approved||approved->bindings.size()!=anchor->bindings.size())return {};
    for(std::size_t i=0;i<approved->bindings.size();++i) {
        const auto& a=anchor->bindings[i];const auto& b=approved->bindings[i];
        if(a.initial_physical!=b.initial_physical||a.initial_u!=b.initial_u||a.reference_u!=b.reference_u||
           a.weight!=b.weight||a.transform.kind()!=b.transform.kind()||a.transform.lower()!=b.transform.lower()||
           a.transform.upper()!=b.transform.upper())return {};
    }
    std::vector<m10_frozen::ExactCacheBytes> previously_attempted;
    for(const auto& trial:out.screen.trials) {
        if(trial.stream_index>=stream.size()||!stream[trial.stream_index].candidate)return {};
        previously_attempted.push_back(stream[trial.stream_index].candidate->candidate_identity);
    }
    auto refined=run_idir_experiment(baseline,seed,*out.screen.evidence,fixed,*approved,*policy,measure,
        cancellation,previously_attempted);
    if(!refined||!refined->ledger.reconciled())return {};
    if(stopped()||refined->ledger.stop==IDIRStop::cancelled) {
        out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();return out;
    }
    const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed,fixed);
    if(!fixed_balanced)return {};
    out.no_improvement=!(refined->score.balanced_target<*fixed_balanced);
    // Keep the rejection ledger even if the resulting candidate does
    // not improve on Fixed. The native wrapper must not replay it.
    out.refinement=std::move(*refined);out.original_anchor=*approved;
    if(out.qualification_attempts!=out.screen.trials.size()+out.refinement->ledger.attempts.size())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
