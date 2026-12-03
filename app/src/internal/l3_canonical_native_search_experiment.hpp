#pragma once
#include "l3_canonical_engine_v1_search.hpp"
#include "l3_canonical_engine_qualification_probe.hpp"
#include "l3_canonical_engine_registry.hpp"
#include "l3_canonical_fresh_native_replay.hpp"
#include "l3_canonical_search_final_choice.hpp"
#include "l3_canonical_l01_target.hpp"
#include "l3_canonical_host_trial_evaluator.hpp"
#include "l3_canonical_host_trial_budget.hpp"
#include "l3_canonical_host_engine_result_shape.hpp"
#include "l3_canonical_host_native_receipts.hpp"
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
    [[nodiscard]] std::size_t total_attempts()const noexcept {
        return search.qualification_attempts+fresh_attempts;
    }
    [[nodiscard]] bool diagnostic_candidate_ready()const noexcept {
        return !search.cancelled&&!search.no_improvement&&search.refinement&&choice&&selected_candidate&&selected_evidence&&total&&fresh&&
            fresh->conformance().native_numerical_evidence_passed();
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
    IncumbentPreview* preview=nullptr,EngineSelection engine={}) {
    if(!registered_engine(engine)||(engine.id==EngineId::qualification_probe&&parallel))return {};
    if(!file_based_lra_policy_attested||!valid_search_budget(budget))return {};
    const auto context=qualification_context(owners,fixed,generation,amount,requested,independent_ceiling);
    if(!context)return {};
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!assessment.valid_current||assessment.all_requested_targets_met)return {};
    const auto fixed_target=m10_frozen::diagnostic_native_target_loss(
        fixed,fixed.measured_fixed,amount,assessment.corrective);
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
    });
    if(!search||host_budget.denied()||
       (!search->cancelled&&!stopped()&&
        (host_budget.issued()!=search->qualification_attempts||
         !valid_host_engine_result_shape(*search,stream,budget)||
         !restore_host_engine_evidence(*search,stream,*context,receipts))))return {};
    // Workers have joined and chosen receipts have been restored. Do not
    // retain exploratory populations during the independent fresh render.
    const auto retained=receipts.size();
    receipts.clear();
    NativeSearchExperiment out{std::move(*search),{},{},0U,{},{},{},0,engine,host_budget.issued(),retained};
    if(out.search.cancelled||out.search.no_improvement||!out.search.refinement)return out;
    if(stopped()){out.search.cancelled=true;out.search.refinement.reset();out.search.original_anchor.reset();return out;}
    const auto& seed=out.search.refinement_seed?*out.search.refinement_seed:*stream[*out.search.screen.winner].candidate;
    const auto& seed_evidence=out.search.refinement_evidence?*out.search.refinement_evidence:*out.search.screen.evidence;
    if(!out.search.original_anchor)return {};
    const auto& result=*out.search.refinement;
    const auto seed_total=canonical_diagnostic_total(baseline,seed,seed,seed_evidence,
        fixed,*out.search.original_anchor);
    const auto refined_total=canonical_diagnostic_total(baseline,seed,result.incumbent,result.evidence,
        fixed,*out.search.original_anchor);
    if(!seed_total||!refined_total)return out;
    out.choice=dispatch_registered_engine(engine,[&]{
        return choose_final_diagnostic(*seed_total,*refined_total);
    });
    if(!out.choice)return out;
    const bool refined=*out.choice==SearchFinalChoice::refined;
    const auto& final_draft=refined?result.incumbent:seed;
    const auto& final_evidence=refined?result.evidence:seed_evidence;
    const auto& final_total=refined?*refined_total:*seed_total;
    const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed_target,fixed_target);
    if(!fixed_balanced)return {};
    if(!(final_total.balanced_target<*fixed_balanced)){out.search.no_improvement=true;out.choice.reset();return out;}
    out.selected_candidate=final_draft;out.selected_evidence=final_evidence;out.total=final_total;
    if(out.total_attempts()>=budget.total_attempts)return {};
    ++out.fresh_attempts;
    const auto fresh_started=std::chrono::steady_clock::now();
    out.fresh=FreshNativeReplay::execute(baseline,final_draft,final_evidence,owners,originals,
        fixed,spec,generation,amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
    out.fresh_elapsed_us=std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now()-fresh_started).count();
    if(stopped()){out.search.cancelled=true;out.search.refinement.reset();out.search.original_anchor.reset();out.search.refinement_seed.reset();out.search.refinement_evidence.reset();out.total.reset();out.fresh.reset();out.choice.reset();out.selected_candidate.reset();out.selected_evidence.reset();}
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
