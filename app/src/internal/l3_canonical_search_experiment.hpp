#pragma once
#include "l3_canonical_search_budget.hpp"
#include "l3_canonical_search_coordinates.hpp"
#include "l3_canonical_seed_screen.hpp"
#include "l3_canonical_parallel_seed_screen.hpp"
#include "l3_canonical_idir_experiment.hpp"
#include "l3_canonical_complement_round.hpp"
#include "l3_canonical_peak_repair_round.hpp"
#include "l3_canonical_tonal_gain_round.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct SearchExperiment final {
    SeedScreenResult screen;
    std::optional<IDIRExperimentResult> refinement;
    std::optional<CoordinateInventory> original_anchor;
    std::size_t qualification_attempts{};
    bool cancelled{},no_improvement{},refinement_unavailable{};
    bool parallel_seeds_requested{};
    std::size_t companion_seed_completions{},serial_seed_fallbacks{};
    std::optional<ComplementRound> complements;
    std::optional<PeakRepairRound> peak_repairs;
    std::optional<CandidateDraft> refinement_seed;
    std::optional<NativeDraftQualification> refinement_evidence;
    std::optional<TonalGainRound> tonal_gain;
    std::optional<std::int64_t> idir_wall_us;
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
    const std::atomic<bool>* cancellation=nullptr,SeedParallelContext* parallel=nullptr,
    const std::array<bool,4>& requested={},std::optional<double> independent_ceiling={},
    std::optional<double> target_l01_db={},IncumbentPreview* preview=nullptr,
    const m11_frozen::NativeFixedPopulation* spectral_context=nullptr,
    std::span<const m05m06_real::T01ConfiguredBand> side_grid={}) {
    if(!valid_search_budget(budget)||!fixed.valid_measured()||
       (parallel&&parallel->controls.cancellation!=cancellation)||
       ((budget.peak_repair_attempts||budget.tonal_gain_attempts)&&(!independent_ceiling||!std::isfinite(*independent_ceiling)||*independent_ceiling>0.0)))return {};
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
        auto batch=screen_canonical_seeds_parallel(stream,fixed,budget.seed_attempts,evaluate,*parallel,preview);
        if(!batch||batch->invocations>budget.seed_attempts)return {};
        out.qualification_attempts=batch->invocations;
        out.companion_seed_completions=batch->companion_completed;
        out.serial_seed_fallbacks=batch->serial_fallbacks;
        out.screen=std::move(batch->screen);
    }else{
        auto screen=screen_canonical_seeds(stream,fixed,budget.seed_attempts,measure,cancellation,preview);
        if(!screen)return {};
        out.screen=std::move(*screen);
    }
    if(stopped()||out.screen.cancelled){out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();return out;}
    if(out.screen.winner.has_value()!=out.screen.evidence.has_value())return {};
    const CandidateDraft* seed=nullptr;
    const NativeDraftQualification* evidence=nullptr;
    if(out.screen.winner){
        if(*out.screen.winner>=stream.size()||!stream[*out.screen.winner].candidate)return {};
        seed=&*stream[*out.screen.winner].candidate;
        evidence=&*out.screen.evidence;
    }
    if(budget.peak_repair_attempts){
        out.peak_repairs=evaluate_peak_repairs(baseline,stream,out.screen,fixed,permissions,
            *independent_ceiling,requested[3],budget.peak_repair_attempts,measure,cancellation);
        if(!out.peak_repairs)return {};
        if(stopped()||out.peak_repairs->cancelled){
            out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();return out;
        }
        if(out.peak_repairs->winner){
            const auto index=*out.peak_repairs->winner;
            if(index>=out.peak_repairs->attempts.size()||!out.peak_repairs->evidence)return {};
            out.refinement_seed=out.peak_repairs->attempts[index].proposal.draft;
            out.refinement_evidence=*out.peak_repairs->evidence;
            seed=&*out.refinement_seed;evidence=&*out.refinement_evidence;
        }
    }
    if(!seed||!evidence)return out;
    // The host evaluator has an atomic render cap and synchronized
    // receipts. Never call the serial measure counter from workers.
    IDIRBatchEvaluator batch;
    if(spectral_context&&parallel)batch=[&](std::span<const CandidateDraft> drafts)->std::optional<JoinedIDIRBatch>{
        const auto limit=budget.total_attempts-budget.reserved_fresh_attempts;
        if(stopped()||out.qualification_attempts>limit||drafts.size()>limit-out.qualification_attempts)return {};
        for(const auto& draft:drafts)if(!delta_permitted(baseline,draft,permissions))return {};
        auto joined=evaluate_joined_idir_batch(drafts,evaluate,*parallel);
        if(joined)out.qualification_attempts+=joined->observations.size();
        return joined;
    };
    if(budget.complement_attempts) {
        // V2 must reconstruct a legal combined refinement anchor before
        // measuring the complement. An unrefinable candidate must not
        // displace the already measured seed winner.
        std::function<bool(const CandidateDraft&)> admit;
        if(spectral_context)admit=[&](const CandidateDraft& draft){
            if(stopped())return false;
            const auto anchor=std::invoke(coordinates,draft);
            return anchor&&anchor->center_identity==draft.candidate_identity;
        };
        out.complements=evaluate_seed_complements(baseline,stream,out.screen,fixed,permissions,
            requested,budget.complement_attempts,measure,cancellation,admit,spectral_context!=nullptr,batch);
        if(!out.complements)return {};
        if(stopped()||out.complements->cancelled) {
            out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();return out;
        }
        if(out.complements->winner) {
            const auto index=*out.complements->winner;
            if(index>=out.complements->attempts.size()||!out.complements->evidence)return {};
            out.refinement_seed=out.complements->attempts[index].proposal.draft;
            out.refinement_evidence=*out.complements->evidence;
            seed=&*out.refinement_seed;evidence=&*out.refinement_evidence;
        }
    }
    if(budget.tonal_gain_attempts&&target_l01_db&&requested[0]&&requested[3]) {
        out.tonal_gain=evaluate_tonal_gain_probes(baseline,stream,out.screen,fixed,permissions,
            *independent_ceiling,*target_l01_db,budget.tonal_gain_attempts,measure,cancellation);
        if(!out.tonal_gain)return {};
        if(stopped()||out.tonal_gain->cancelled) {
            out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();return out;
        }
        if(out.tonal_gain->winner) {
            const auto index=*out.tonal_gain->winner;
            if(index>=out.tonal_gain->attempts.size()||!out.tonal_gain->evidence)return {};
            out.refinement_seed=out.tonal_gain->attempts[index].proposal.draft;
            out.refinement_evidence=*out.tonal_gain->evidence;
            seed=&*out.refinement_seed;evidence=&*out.refinement_evidence;
        }
    }
    const auto tonal_gain_count=out.tonal_gain?out.tonal_gain->attempts.size():0U;
    const auto complement_count=out.complements?out.complements->attempts.size():0U;
    const auto repair_count=out.peak_repairs?out.peak_repairs->attempts.size():0U;
    const auto anchor=std::invoke(coordinates,*seed);
    const auto policy=remaining_refinement_budget(budget,out.screen.trials.size(),complement_count,repair_count,tonal_gain_count);
    if(!policy)return {};
    if(!anchor){out.refinement_unavailable=true;return out;}
    if(anchor->center_identity!=seed->candidate_identity)return {};
    std::vector<CoordinateRequest> requests;
    for(const auto& item:anchor->bindings)requests.push_back(item.request);
    const auto approved=search_coordinates(baseline,*seed,requests,anchor->sample_rate,permissions);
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
    if(out.complements)for(const auto& item:out.complements->attempts)
        previously_attempted.push_back(item.proposal.draft.candidate_identity);
    if(out.peak_repairs)for(const auto& item:out.peak_repairs->attempts)
        previously_attempted.push_back(item.proposal.draft.candidate_identity);
    if(out.tonal_gain)for(const auto& item:out.tonal_gain->attempts)
        previously_attempted.push_back(item.proposal.draft.candidate_identity);
    if(preview&&!stopped())preview->publish(*evidence,fixed,PreviewPhase::seed);
    const auto idir_started=std::chrono::steady_clock::now();
    auto refined=run_idir_experiment(baseline,*seed,*evidence,fixed,*approved,*policy,measure,
        cancellation,previously_attempted,preview,spectral_context,side_grid,batch);
    out.idir_wall_us=std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now()-idir_started).count();
    if(!refined||!refined->ledger.reconciled())return {};
    if(stopped()||refined->ledger.stop==IDIRStop::cancelled) {
        out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();
        out.refinement_seed.reset();out.refinement_evidence.reset();return out;
    }
    const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed,fixed);
    if(!fixed_balanced)return {};
    out.no_improvement=!(refined->score.balanced_target<*fixed_balanced);
    // Keep the rejection ledger even if the resulting candidate does
    // not improve on Fixed. The native wrapper must not replay it.
    out.refinement=std::move(*refined);out.original_anchor=*approved;
    if(out.qualification_attempts!=out.screen.trials.size()+complement_count+repair_count+tonal_gain_count+out.refinement->ledger.attempts.size())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
