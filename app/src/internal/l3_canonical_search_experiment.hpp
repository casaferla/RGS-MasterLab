#pragma once
#include "l3_canonical_search_budget.hpp"
#include "l3_canonical_search_coordinates.hpp"
#include "l3_canonical_seed_screen.hpp"
#include "l3_canonical_parallel_seed_screen.hpp"
#include "l3_canonical_idir_experiment.hpp"
#include "l3_canonical_complement_round.hpp"
#include "l3_canonical_peak_repair_round.hpp"
#include "l3_canonical_mbeq_repair.hpp"
#include "l3_canonical_tonal_gain_round.hpp"
#include "l3_canonical_search_final_choice.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

namespace rgsml::app::l3_automatch::canonical {
struct HostStrategyProposal final {
    CandidateDraft anchor,candidate;
    std::string anchor_ticket,candidate_ticket;
    CoordinateInventory coordinates;
};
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
    // The chosen route retains its original anchor. The other route's
    // ledger remains visible and charged to the same operation.
    std::optional<IDIRLedger> discarded_refinement;
    bool tonal_alternate_selected{};
    struct RouteComparison final {
        std::uint32_t primary_cap{},alternate_cap{};
        std::size_t primary_attempts{},alternate_attempts{};
        std::optional<CanonicalDiagnosticTotal> primary_total,alternate_total;
        std::array<std::optional<double>,4> primary_proximity,alternate_proximity;
    };
    std::optional<RouteComparison> route_comparison;
    std::optional<MbeqRepairRound> mbeq_repairs;
    std::shared_ptr<const HostStrategyProposal> host_strategy_proposal;
    // Unique host evaluations; cached receipts are not new evaluations.
    // Descriptive measured-only Pareto archive in loss space. Ties
    // are not dominance. No pruning, rank override or extra native render.
    struct ExperimentalMeasuredPareto final {
        using Losses=std::array<std::optional<double>,4>;
        std::size_t observed{};
        std::vector<Losses> frontier;
        [[nodiscard]] static bool dominates(const Losses& a,const Losses& b) noexcept {
            bool strict=false;
            for(std::size_t i=0;i<a.size();++i) {
                if(a[i].has_value()!=b[i].has_value())return false;
                if(!a[i])continue;
                if(!std::isfinite(*a[i])||!std::isfinite(*b[i])||*a[i]>*b[i])return false;
                strict=strict||*a[i]<*b[i];
            }
            return strict;
        }
        void observe(const Losses& fixed,const Losses& point) {
            bool any=false;
            for(std::size_t i=0;i<fixed.size();++i) {
                if(fixed[i].has_value()!=point[i].has_value())return;
                if(!point[i])continue;
                if(!std::isfinite(*point[i])||*point[i]<0.0||
                   !std::isfinite(*fixed[i])||*fixed[i]<0.0)return;
                any=true;
            }
            if(!any)return;
            ++observed;
            if(std::any_of(frontier.begin(),frontier.end(),[&](const auto& prior){
                return dominates(prior,point);
            }))return;
            frontier.erase(std::remove_if(frontier.begin(),frontier.end(),[&](const auto& prior){
                return dominates(point,prior);
            }),frontier.end());
            frontier.push_back(point);
        }
    };
    struct ExperimentalBudget final {
        std::size_t refinement_cap{},v3_cap{},v3_probes{},v3_nomination{},v21_cap{},v21_attempts{};
        std::size_t nomination_projections{},nomination_projection_cap{};
        std::size_t v3_axes_inventory{},v3_axes_planned{},v3_axes_attempted{},v3_axes_admitted{};
        ExperimentalMeasuredPareto pareto;
        [[nodiscard]] bool reconciled() const noexcept {
            return v3_probes+v3_nomination<=v3_cap&&v21_attempts<=v21_cap&&
                v3_cap+v21_cap<=refinement_cap&&v3_nomination<=1U&&
                nomination_projections<=nomination_projection_cap&&
                v3_axes_planned<=v3_axes_inventory&&v3_axes_planned<=8U&&
                v3_axes_attempted<=v3_axes_planned&&v3_axes_admitted<=v3_axes_attempted&&
                v3_probes<=v3_axes_attempted&&nomination_projection_cap<=18U*v3_axes_admitted&&
                pareto.frontier.size()<=pareto.observed;
        }
    };
    std::shared_ptr<ExperimentalBudget> experimental_budget;

    [[nodiscard]] std::size_t refinement_attempts()const noexcept {
        return (refinement?refinement->ledger.attempts.size():0U)+
            (discarded_refinement?discarded_refinement->attempts.size():0U);
    }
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
    if((!seed||!evidence)&&!budget.mbeq_repair_attempts)return out;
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
    if(budget.complement_attempts&&seed&&evidence) {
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
    if(seed&&evidence&&budget.tonal_gain_attempts&&target_l01_db&&requested[0]&&requested[3]) {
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
    // V2 only: recover a measured strict veto using independent render
    // calls charged to the same host ledger. A rejected parent is never
    // reused as evidence; repair must beat the best measured incumbent.
    if(budget.mbeq_repair_attempts){
        if(!spectral_context||!spectral_context->measured_fixed_tonal_spectrum)return {};
        out.mbeq_repairs=evaluate_mbeq_repairs(baseline,stream,out.screen,fixed,
            spectral_context->measured_fixed_tonal_spectrum->sample_rate_hz,permissions,requested,
            budget.mbeq_repair_attempts,measure,cancellation);
        if(!out.mbeq_repairs)return {};
        if(stopped()||out.mbeq_repairs->cancelled){
            out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();
            out.refinement_seed.reset();out.refinement_evidence.reset();return out;
        }
        if(out.mbeq_repairs->winner){
            const auto idx=*out.mbeq_repairs->winner;
            if(idx>=out.mbeq_repairs->attempts.size()||!out.mbeq_repairs->evidence)return {};
            const auto next=m10_frozen::balanced_native_target_loss(fixed,out.mbeq_repairs->evidence->target);
            const auto prior=evidence?m10_frozen::balanced_native_target_loss(fixed,evidence->target):std::nullopt;
            if(!next||(evidence&&!prior))return {};
            if(!prior||*next<*prior){
                out.refinement_seed=out.mbeq_repairs->attempts[idx].proposal.draft;
                out.refinement_evidence=*out.mbeq_repairs->evidence;
                seed=&*out.refinement_seed;evidence=&*out.refinement_evidence;
            }
        }
    }
    const auto mbeq_repair_count=out.mbeq_repairs?out.mbeq_repairs->attempts.size():0U;
    if(!seed||!evidence)return out;
    const auto tonal_gain_count=out.tonal_gain?out.tonal_gain->attempts.size():0U;
    const auto complement_count=out.complements?out.complements->attempts.size():0U;
    const auto repair_count=out.peak_repairs?out.peak_repairs->attempts.size():0U;
    auto anchor=std::invoke(coordinates,*seed);
    if(!anchor&&out.mbeq_repairs&&out.mbeq_repairs->winner){
        const auto& repair=out.mbeq_repairs->attempts[*out.mbeq_repairs->winner].proposal;
        if(repair.draft.candidate_identity==seed->candidate_identity)anchor=repair.anchor;
    }
    const auto policy=remaining_refinement_budget(budget,out.screen.trials.size(),complement_count,repair_count,tonal_gain_count,mbeq_repair_count);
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
    if(out.mbeq_repairs)for(const auto& item:out.mbeq_repairs->attempts)
        previously_attempted.push_back(item.proposal.draft.candidate_identity);
    auto primary_policy=*policy;
    std::optional<CoordinateInventory> alternate_anchor;
    std::optional<IDIRSplitPolicy> split;
    const CandidateDraft* alternate_seed=nullptr;
    const NativeDraftQualification* alternate_evidence=nullptr;
    if(spectral_context&&out.complements&&out.complements->tonal_alternate&&
       out.complements->tonal_alternate_evidence&&out.complements->alternate_domain){
        const auto i=*out.complements->tonal_alternate;
        const auto focus=*out.complements->alternate_domain;
        if(focus!=0U&&focus!=2U)return {};
        if(i>=out.complements->attempts.size())return {};
        const auto& draft=out.complements->attempts[i].proposal.draft;
        const auto& receipt=*out.complements->tonal_alternate_evidence;
        if(draft.candidate_identity!=seed->candidate_identity&&receipt.candidate_identity==draft.candidate_identity&&
           receipt.admissible_diagnostic()){
            split=split_idir_for_alternate(*policy);
            if(split){
                const auto proposed=std::invoke(coordinates,draft);
                if(proposed&&proposed->center_identity==draft.candidate_identity){
                    std::vector<CoordinateRequest> alternate_requests;
                    for(const auto& item:proposed->bindings)alternate_requests.push_back(item.request);
                    alternate_anchor=search_coordinates(baseline,draft,alternate_requests,proposed->sample_rate,permissions);
                    if(alternate_anchor&&std::any_of(alternate_anchor->bindings.begin(),alternate_anchor->bindings.end(),
                        [focus](const auto& item){return item.request.slot==Slot::peq||
                            (focus==2U&&item.request.slot==Slot::stereo);})){
                        alternate_seed=&draft;alternate_evidence=&receipt;
                        primary_policy=split->primary;
                    }
                }
            }
        }
    }
    if(preview&&!stopped())preview->publish(*evidence,fixed,PreviewPhase::seed);
    const auto idir_started=std::chrono::steady_clock::now();
    auto refined=run_idir_experiment(baseline,*seed,*evidence,fixed,*approved,primary_policy,measure,
        cancellation,previously_attempted,preview,spectral_context,side_grid,batch);
    // The wall clock includes both routes, never only the selected one.
    if(!refined||!refined->ledger.reconciled())return {};
    if(stopped()||refined->ledger.stop==IDIRStop::cancelled) {
        out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();
        out.refinement_seed.reset();out.refinement_evidence.reset();return out;
    }
    if(alternate_seed&&alternate_evidence&&alternate_anchor&&split){
        for(const auto& attempt:refined->ledger.attempts)
            previously_attempted.push_back(attempt.trial_identity);
        // No preview of a weaker alternate: preview retains the current
        // primary until the alternate has won the measured comparison.
        const auto alternate_policy=remaining_alternate_policy(*split,refined->ledger.attempts.size(),
            *out.complements->alternate_domain);
        if(!alternate_policy)return {};
        auto alternate=run_idir_experiment(baseline,*alternate_seed,*alternate_evidence,fixed,
            *alternate_anchor,*alternate_policy,measure,cancellation,previously_attempted,
            nullptr,spectral_context,side_grid,batch);
        if(!alternate||!alternate->ledger.reconciled())return {};
        if(stopped()||alternate->ledger.stop==IDIRStop::cancelled){
            out.cancelled=true;out.screen.winner.reset();out.screen.evidence.reset();
            out.refinement_seed.reset();out.refinement_evidence.reset();return out;
        }
        // Compare both routes using the unchanged full diagnostic cost,
        // with each candidate bound to its own authenticated seed anchor.
        const auto route_total=[&](const CandidateDraft& origin,const NativeDraftQualification& receipt,
            const CoordinateInventory& inventory,const IDIRExperimentResult& route)
            ->std::optional<CanonicalDiagnosticTotal>{
            const auto start=canonical_diagnostic_total(baseline,origin,origin,receipt,*spectral_context,inventory);
            const auto end=canonical_diagnostic_total(baseline,origin,route.incumbent,route.evidence,*spectral_context,inventory);
            if(!start||!end)return {};
            const auto choice=choose_final_diagnostic(*start,*end);
            if(!choice)return {};
            return *choice==SearchFinalChoice::refined?end:start;
        };
        const auto primary_total=route_total(*seed,*evidence,*approved,*refined);
        const auto alternate_total=route_total(*alternate_seed,*alternate_evidence,*alternate_anchor,*alternate);
        out.route_comparison=SearchExperiment::RouteComparison{primary_policy.max_attempts,alternate_policy->max_attempts,
            refined->ledger.attempts.size(),alternate->ledger.attempts.size(),primary_total,alternate_total,
            summarize_attempt(refined->evidence).domain_proximity,summarize_attempt(alternate->evidence).domain_proximity};
        const auto choice=primary_total&&alternate_total?choose_final_diagnostic(*primary_total,*alternate_total):std::nullopt;
        if(choice&&*choice==SearchFinalChoice::refined){
            out.discarded_refinement=std::move(refined->ledger);
            out.refinement_seed=*alternate_seed;out.refinement_evidence=*alternate_evidence;
            out.tonal_alternate_selected=true;
            refined=std::move(alternate);
            // The final host adapter must see the selected route's anchor.
            out.original_anchor=*alternate_anchor;
            if(preview&&!stopped())preview->publish(refined->evidence,fixed,PreviewPhase::idir);
        }else out.discarded_refinement=std::move(alternate->ledger);
    }
    out.idir_wall_us=std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now()-idir_started).count();
    const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed,fixed);
    if(!fixed_balanced)return {};
    out.no_improvement=!(refined->score.balanced_target<*fixed_balanced);
    // Keep the rejection ledger even if the resulting candidate does
    // not improve on Fixed. The native wrapper must not replay it.
    out.refinement=std::move(*refined);
    if(!out.original_anchor)out.original_anchor=*approved;
    if(out.qualification_attempts!=out.screen.trials.size()+complement_count+repair_count+tonal_gain_count+mbeq_repair_count+out.refinement_attempts())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
