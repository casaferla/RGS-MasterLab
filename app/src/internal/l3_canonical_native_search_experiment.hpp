#pragma once
#include "l3_canonical_search_experiment.hpp"
#include "l3_canonical_fresh_native_replay.hpp"
#include "l3_canonical_diagnostic_total.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct NativeSearchExperiment final {
    SearchExperiment search;
    std::optional<CanonicalDiagnosticTotal> total;
    std::optional<FreshNativeReplay> fresh;
    std::size_t fresh_attempts{};
    [[nodiscard]] std::size_t total_attempts()const noexcept {
        return search.qualification_attempts+fresh_attempts;
    }
    [[nodiscard]] bool diagnostic_candidate_ready()const noexcept {
        return !search.cancelled&&!search.no_improvement&&search.refinement&&total&&fresh&&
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
    Coordinates&& coordinates,const std::atomic<bool>* cancellation=nullptr) {
    if(!file_based_lra_policy_attested||!valid_search_budget(budget))return {};
    const auto context=qualification_context(owners,fixed,generation,amount,requested,independent_ceiling);
    if(!context)return {};
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!assessment.valid_current||assessment.all_requested_targets_met)return {};
    const auto fixed_target=m10_frozen::diagnostic_native_target_loss(
        fixed,fixed.measured_fixed,amount,assessment.corrective);
    const auto stopped=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto measure=[&](const CandidateDraft& trial)->std::optional<NativeDraftQualification> {
        if(stopped())return {};
        const auto job=NativeDraftJob::create(baseline,trial,owners);
        if(!job)return {};
        auto observed=qualify_native_draft(*job,owners,originals,fixed,spec,generation,
            amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
        const auto ticket=qualification_ticket(*job,owners,generation,fixed.exact_fixed_ticket);
        if(!observed||!ticket||observed->ticket!=*ticket||!observed->context||
           !observed->context->matches(*context)||!job->still_current(owners))return {};
        return observed;
    };
    auto search=run_search_experiment(baseline,stream,fixed_target,budget,permissions,measure,
        coordinates,cancellation);
    if(!search)return {};
    NativeSearchExperiment out{std::move(*search),{},{},0U};
    if(out.search.cancelled||!out.search.refinement)return out;
    if(stopped()){out.search.cancelled=true;out.search.refinement.reset();out.search.original_anchor.reset();return out;}
    const auto& seed=*stream[*out.search.screen.winner].candidate;
    if(!out.search.original_anchor)return {};
    const auto& result=*out.search.refinement;
    out.total=canonical_diagnostic_total(baseline,seed,result.incumbent,result.evidence,fixed,*out.search.original_anchor);
    if(!out.total)return out;
    if(out.total_attempts()>=budget.total_attempts)return {};
    ++out.fresh_attempts;
    out.fresh=FreshNativeReplay::execute(baseline,result.incumbent,result.evidence,owners,originals,
        fixed,spec,generation,amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
    if(stopped()){out.search.cancelled=true;out.search.refinement.reset();out.search.original_anchor.reset();out.total.reset();out.fresh.reset();}
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
