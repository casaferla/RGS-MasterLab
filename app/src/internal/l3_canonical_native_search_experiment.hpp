#pragma once
#include "l3_canonical_engine_v1_search.hpp"
#include "l3_canonical_engine_qualification_probe.hpp"
#include "l3_canonical_engine_qualification_seed.hpp"
#include "l3_canonical_engine_registry.hpp"
#include "l3_canonical_fresh_native_replay.hpp"
#include "l3_canonical_search_final_choice.hpp"
#include "l3_canonical_l01_target.hpp"
#include "l3_canonical_host_trial_evaluator.hpp"
#include "l3_canonical_host_trial_budget.hpp"
#include "l3_canonical_host_engine_result_shape.hpp"
#include "l3_canonical_host_native_receipts.hpp"
#include "l3_canonical_engine_v1_final_adapter.hpp"
#include "l3_canonical_host_final_assessment.hpp"
#include "l3_canonical_engine_run_summary.hpp"
#include "l3_m09_native_fixed_seed_geometry.hpp"
#include <chrono>

namespace rgsml::app::l3_automatch::canonical {
struct NativeSearchExperiment final {
    SearchExperiment search;
    std::optional<CanonicalDiagnosticTotal> total;
    std::optional<FreshNativeReplay> fresh;
    std::size_t fresh_attempts{};
    std::optional<SearchFinalChoice> choice;
    std::optional<CandidateDraft> selected_candidate;
    std::optional<NativeDraftQualification> selected_evidence;
    std::int64_t fresh_elapsed_us{};
    EngineSelection engine{};
    std::size_t host_trial_calls{},host_receipts_retained{};
    std::size_t evaluation_cap{},reserved_fresh{};
    [[nodiscard]] std::size_t total_attempts()const noexcept {
        return search.qualification_attempts+fresh_attempts;
    }
    [[nodiscard]] bool host_verified_proposal_ready()const noexcept {
        return !search.cancelled&&!search.no_improvement&&choice&&selected_candidate&&selected_evidence&&total&&fresh&&
            fresh->conformance().native_numerical_evidence_passed();
    }
    [[nodiscard]] EngineRunSummary host_summary()const noexcept {
        const auto terminal=search.cancelled?EngineTerminal::cancelled:
            host_verified_proposal_ready()?EngineTerminal::verified_candidate:
            fresh_attempts?EngineTerminal::fresh_rejected:
            search.no_improvement?EngineTerminal::no_improvement:
            host_receipts_retained==0U?EngineTerminal::no_admissible_candidate:EngineTerminal::no_proposal;
        return {engine,terminal,evaluation_cap,reserved_fresh,host_trial_calls,
            host_receipts_retained,fresh_attempts,search.parallel_seeds_requested};
    }
    [[nodiscard]] bool diagnostic_candidate_ready()const noexcept {
        return engine.id==EngineId::v1&&search.refinement&&host_verified_proposal_ready();
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Actual native P/G/F qualification for each trial, then a distinct
// fresh replay. No REF_LINKED candidate, no authoritative M10 receipt.
template<class Coordinates>
[[nodiscard]] inline std::optional<NativeSearchExperiment> run_native_search_experiment(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const SearchBudget& budget,const SeedPermissions& permissions,
    Coordinates&& coordinates,const std::atomic<bool>* cancellation=nullptr,SeedParallelContext* parallel=nullptr,
    IncumbentPreview* preview=nullptr,EngineSelection engine={},std::string* failure_detail=nullptr,
    std::vector<CandidateDraft>* research_admitted_drafts=nullptr) {
    if(failure_detail)failure_detail->clear();
    const auto refuse=[&](const std::string& reason)->std::optional<NativeSearchExperiment>{
        if(failure_detail)*failure_detail=reason;
        return {};
    };
    // Research-only replay bank: never participate in ranking, receipts,
    // Apply, parallel execution or production preview. Default null.
    if(research_admitted_drafts&&(engine.id!=EngineId::v2||parallel||preview||
        !research_admitted_drafts->empty()))return refuse("research_replay_scope");
    if(!registered_engine(engine)||(!uses_shared_refinement(engine.id)&&parallel)||
       (budget.mbeq_repair_attempts&&engine.id!=EngineId::v2))return refuse("engine_or_policy");
    if(!file_based_lra_policy_attested||!valid_search_budget(budget))return refuse("budget_or_lra_policy");
    const auto context=qualification_context(owners,fixed,generation,amount,requested,independent_ceiling);
    if(!context)return refuse("qualification_context");
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!assessment.valid_current||assessment.all_requested_targets_met)return refuse("fixed_target_assessment");
    std::string fixed_detail;
    const auto fixed_target=m10_frozen::diagnostic_native_target_loss(
        fixed,fixed.measured_fixed,amount,assessment.corrective,failure_detail?&fixed_detail:nullptr);
    const auto stopped=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    HostTrialBudget host_budget(budget.total_attempts-budget.reserved_fresh_attempts);
    HostReceiptStore<NativeDraftQualification> receipts(budget.total_attempts-budget.reserved_fresh_attempts);
    const auto measure=[&](const CandidateDraft& trial)->std::optional<NativeDraftQualification> {
        if(!host_budget.try_claim()||!delta_permitted(baseline,trial,permissions))return {};
        auto observed=evaluate_host_native_trial(baseline,trial,owners,originals,fixed,spec,generation,
            amount,requested,independent_ceiling,file_based_lra_policy_attested,*context,cancellation);
        if(observed&&observed->admissible_diagnostic()) {
            // Preserve an immutable host-issued receipt; the V1 adapter
            // still consumes a value copy for its legacy internal strategy.
            const auto receipt=receipts.retain(std::move(*observed));
            if(!receipt)return {};
            if(research_admitted_drafts)research_admitted_drafts->push_back(trial);
            return *receipt;
        }
        return observed;
    };
    const auto target_l01=budget.tonal_gain_attempts?
        corrective_l01_target(fixed,amount,requested):std::nullopt;
    const EngineSearchRequest request{baseline,stream,fixed_target,budget,permissions,
        assessment.corrective,independent_ceiling,target_l01};
    auto search=dispatch_registered_engine(engine,[&]{
        return run_engine_v1_search(request,measure,coordinates,cancellation,parallel,preview);
    },[&]{
        return run_engine_qualification_probe(request,measure,cancellation);
    },[&]{
        return run_engine_qualification_seed(request,measure,cancellation);
    },[&]{
        // Exact S03 grid resolution comes from the same immutable
        // original/spec authority as M09. No index-only inference.
        const auto geometry=m09_frozen::derive_native_fixed_seed_geometry(fixed,originals,spec,
            static_cast<std::uint32_t>(owners.current_prepared->view().format().sample_rate().value()));
        const auto side=geometry?std::span<const m05m06_real::T01ConfiguredBand>{geometry->side}:
            std::span<const m05m06_real::T01ConfiguredBand>{};
        return run_search_experiment(request.baseline,request.stream,request.fixed,
            request.budget,request.permissions,measure,coordinates,cancellation,parallel,
            request.corrective,request.independent_ceiling,request.target_l01_db,preview,&fixed,side);
    });
    if(!search)return refuse(!fixed_target.valid_measured()?
        "fixed_target: "+fixed_detail:"strategy_result_unavailable");
    if(host_budget.denied())return refuse("host_budget_denied");
    if(!search->cancelled&&!stopped()){
        if(host_budget.issued()!=search->qualification_attempts)return refuse("host_claim_count");
        if(!valid_host_engine_result_shape(*search,stream,budget))return refuse("host_result_shape");
        if(!restore_host_engine_evidence(*search,stream,*context,receipts))return refuse("host_receipt_restore");
    }
    const auto retained=receipts.size();
    NativeSearchExperiment out{std::move(*search),{},{},0U,{},{},{},0,engine,host_budget.issued(),retained,budget.total_attempts,budget.reserved_fresh_attempts};
    if(out.search.cancelled||out.search.no_improvement)return out;
    if(engine.id==EngineId::qualification_probe)return out;
    if(uses_shared_refinement(engine.id)&&!out.search.refinement)return out;
    if(engine.id==EngineId::qualification_seed&&!out.search.screen.winner)return out;
    if(stopped()){out.search.cancelled=true;out.search.refinement.reset();out.search.original_anchor.reset();return out;}
    std::optional<CoordinateInventory> qualification_anchor;
    if(engine.id==EngineId::qualification_seed) {
        const auto i=*out.search.screen.winner;
        if(i>=stream.size()||!stream[i].candidate)return refuse("winner_stream_identity");
        qualification_anchor=std::invoke(coordinates,*stream[i].candidate);
        if(!qualification_anchor){out.search.refinement_unavailable=true;return out;}
    }
    const auto proposal=uses_shared_refinement(engine.id)?adapt_v1_final_proposal(out.search,stream):
        adapt_qualification_seed_proposal(out.search,stream,*qualification_anchor);
    if(!proposal)return refuse("final_proposal");
    auto assessed=assess_host_final_proposal(*proposal,baseline,owners,fixed,*context,permissions,receipts);
    if(!assessed)return out;
    out.choice=dispatch_registered_engine(engine,[&]{
        return choose_final_diagnostic(assessed->anchor_total,assessed->candidate_total);
    },[]()->std::optional<SearchFinalChoice>{return {};},[]()->std::optional<SearchFinalChoice>{
        return SearchFinalChoice::seed;
    },[&]{
        return choose_final_diagnostic(assessed->anchor_total,assessed->candidate_total);
    });
    if(!out.choice)return out;
    const bool refined=*out.choice==SearchFinalChoice::refined;
    const auto& final_draft=refined?proposal->candidate.draft:proposal->anchor.draft;
    const auto final_evidence=refined?assessed->candidate_evidence:assessed->anchor_evidence;
    const auto& final_total=refined?assessed->candidate_total:assessed->anchor_total;
    const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed_target,fixed_target);
    if(!fixed_balanced)return refuse("fixed_balanced_target");
    if(!(final_total.balanced_target<*fixed_balanced)){out.search.no_improvement=true;out.choice.reset();return out;}
    out.selected_candidate=final_draft;out.selected_evidence=*final_evidence;out.total=final_total;
    // Release exploratory evidence before the independent replay.
    assessed.reset();
    receipts.clear();
    if(out.total_attempts()>=budget.total_attempts)return refuse("fresh_budget");
    ++out.fresh_attempts;
    const auto fresh_started=std::chrono::steady_clock::now();
    out.fresh=FreshNativeReplay::execute(baseline,final_draft,*final_evidence,owners,originals,
        fixed,spec,generation,amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
    out.fresh_elapsed_us=std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now()-fresh_started).count();
    if(stopped()){out.search.cancelled=true;out.search.refinement.reset();out.search.original_anchor.reset();out.search.refinement_seed.reset();out.search.refinement_evidence.reset();out.total.reset();out.fresh.reset();out.choice.reset();out.selected_candidate.reset();out.selected_evidence.reset();}
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
