#pragma once
#include "measured_tonal_feedback.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

enum class TonalFeedbackStop { unavailable, budget, unchanged, no_improvement, cancelled };
struct TonalFeedbackTrial final {
    bool measured{},admitted{},accepted{};
    std::optional<double> balanced_target,diagnostic_total;
};
struct IterativeTonalFeedback final {
    std::vector<TonalFeedbackTrial> trials;
    std::vector<MeasuredTonalFeedback> nominations;
    std::optional<std::size_t> selected;
    std::optional<std::size_t> selected_seed;
    std::size_t seed_claims{};
    std::optional<canonical::FreshNativeReplay> fresh;
    std::size_t claims{},receipts{},fresh_attempts{};
    TonalFeedbackStop stop{TonalFeedbackStop::unavailable};
    [[nodiscard]] bool verified()const noexcept {
        return selected&&fresh&&stop!=TonalFeedbackStop::cancelled&&fresh->conformance().native_numerical_evidence_passed();
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

// Qualification-only host loop. Fixed target, owner, original inventory,
// comparison cost and permissions never change across rounds. Fresh replay
// is reserved once, after strict measured selection, not per incumbent.
[[nodiscard]] inline std::optional<IterativeTonalFeedback> run_tonal_feedback_seed_bank(
    const canonical::EngineSeedRequest& request,std::span<const canonical::AnchoredOrdinarySeed> seeds,
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const ProductNativeOnePassSpec& spec,const std::string& generation,dsp::ModuleInstanceId instance,
    std::size_t exploration_cap,const std::atomic<bool>* cancellation=nullptr,
    TonalFeedbackCalibration calibration=TonalFeedbackCalibration::measured_offset) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const std::array<bool,4> tonal{true,false,false,false};
    if(stopped()||(calibration!=TonalFeedbackCalibration::measured_offset&&calibration!=TonalFeedbackCalibration::model_only)||exploration_cap<1U||exploration_cap>5U||request.corrective!=tonal||
       seeds.empty()||seeds.size()>2U||seeds.size()>exploration_cap)return {};
    for(const auto& seed:seeds)
        if(!seed.entry.candidate||seed.anchor.center_identity!=seed.entry.candidate->candidate_identity)return {};
    const auto& base=request.baseline;
    const auto context=c::qualification_context(owners,fixed,generation,amount,tonal,request.independent_ceiling);
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,tonal);
    if(!context||!assessment.valid_current||assessment.corrective!=tonal||assessment.all_requested_targets_met)return {};
    const auto allowed=c::direct_endpoint_permissions(request.permissions,tonal);
    const auto fixed_target=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,amount,tonal);
    const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed_target,fixed_target);
    if(!fixed_balanced)return {};
    c::HostTrialBudget budget(exploration_cap);
    c::HostReceiptStore<c::NativeDraftQualification> receipts(exploration_cap);
    using Receipt=c::HostReceiptStore<c::NativeDraftQualification>::Receipt;
    IterativeTonalFeedback out;
    std::vector<m10_frozen::ExactCacheBytes> seen;
    const auto measure=[&](const c::CandidateDraft& d)->Receipt {
        if(stopped()||!c::direct_endpoint_candidate_permitted(base,d,allowed,tonal)||
           std::find(seen.begin(),seen.end(),d.candidate_identity)!=seen.end()||!budget.try_claim())return {};
        seen.push_back(d.candidate_identity);
        const auto evidence=c::evaluate_host_native_trial(base,d,owners,originals,fixed,spec,generation,
            amount,tonal,request.independent_ceiling,true,*context,cancellation);
        TonalFeedbackTrial row;
        Receipt retained;
        if(evidence){
            row.measured=evidence->target.valid_measured();
            row.balanced_target=m10_frozen::balanced_native_target_loss(fixed_target,evidence->target);
            if(evidence->admissible_diagnostic()){
                retained=receipts.retain(*evidence);row.admitted=static_cast<bool>(retained);
            }
        }
        out.trials.push_back(row);
        return retained;
    };
    const auto finish=[&]{
        out.claims=budget.issued();out.receipts=receipts.size();
        if(stopped()){out.stop=TonalFeedbackStop::cancelled;out.selected.reset();out.selected_seed.reset();out.fresh.reset();}
    };
    // Native seed screen: common balanced target across different
    // topologies; compare diagnostic totals ONLY within the winner's
    // original coordinate inventory. Exact ties retain bank order.
    std::optional<std::size_t> winner,winner_trial;
    std::optional<c::CanonicalDiagnosticTotal> winner_total;
    Receipt first;
    for(std::size_t i=0;i<seeds.size()&&!stopped();++i){
        const auto& seed=seeds[i];
        const auto& draft=*seed.entry.candidate;
        if(!c::direct_endpoint_candidate_permitted(base,draft,allowed,tonal))return {};
        if(std::find(seen.begin(),seen.end(),draft.candidate_identity)!=seen.end())continue;
        const auto receipt=measure(draft);
        if(!receipt||stopped())continue;
        const c::EngineFinalProposal proposal{{draft,receipt->ticket},{draft,receipt->ticket},seed.anchor};
        const auto seed_assessment=c::assess_host_final_proposal(proposal,base,owners,fixed,*context,allowed,receipts);
        if(!seed_assessment)return {};
        out.trials.back().diagnostic_total=seed_assessment->anchor_total.total;
        if(!winner_total||seed_assessment->anchor_total.balanced_target<winner_total->balanced_target){
            winner=i;winner_trial=out.trials.size()-1U;winner_total=seed_assessment->anchor_total;first=receipt;
        }
    }
    out.seed_claims=budget.issued();
    if(!winner||!winner_trial||!winner_total||!first||stopped()){finish();return out;}
    const auto& anchor=seeds[*winner];
    const auto& center=*anchor.entry.candidate;
    out.selected_seed=*winner;
    auto best=*winner_total;
    out.trials[*winner_trial].accepted=true;
    auto best_draft=center;
    Receipt best_receipt=first;
    std::size_t best_index=*winner_trial;
    while(budget.issued()<exploration_cap&&!stopped()){
        const auto next=nominate_receipt_tonal_feedback(request,fixed,amount,owners,generation,best_draft,
            receipts,best_receipt->ticket,instance,cancellation,calibration);
        if(!next||!next->seed.entry.candidate){out.stop=TonalFeedbackStop::unavailable;break;}
        out.nominations.push_back(*next);
        const auto& draft=*next->seed.entry.candidate;
        if(std::find(seen.begin(),seen.end(),draft.candidate_identity)!=seen.end()){
            out.stop=TonalFeedbackStop::unchanged;break;
        }
        const auto before=budget.issued();
        const auto receipt=measure(draft);
        if(stopped())break;
        if(budget.issued()!=before+1U)return {};
        if(!receipt){out.stop=TonalFeedbackStop::no_improvement;break;}
        const c::EngineFinalProposal proposal{{center,first->ticket},{draft,receipt->ticket},anchor.anchor};
        const auto comparison=c::assess_host_final_proposal(proposal,base,owners,fixed,*context,allowed,receipts);
        if(!comparison)return {};
        out.trials.back().diagnostic_total=comparison->candidate_total.total;
        const auto choice=c::choose_final_diagnostic(best,comparison->candidate_total);
        if(!choice)return {};
        if(*choice!=c::SearchFinalChoice::refined){out.stop=TonalFeedbackStop::no_improvement;break;}
        best=comparison->candidate_total;best_draft=draft;best_receipt=receipt;
        best_index=out.trials.size()-1U;out.trials.back().accepted=true;
    }
    if(budget.issued()==exploration_cap)out.stop=TonalFeedbackStop::budget;
    finish();
    if(budget.denied()||out.claims!=out.trials.size())return {};
    if(out.stop==TonalFeedbackStop::cancelled||!(best.balanced_target<*fixed_balanced))return out;
    out.selected=best_index;
    receipts.clear();
    ++out.fresh_attempts;
    out.fresh=c::FreshNativeReplay::execute(base,best_draft,*best_receipt,owners,originals,fixed,spec,
        generation,amount,tonal,request.independent_ceiling,true,cancellation);
    if(stopped()){out.stop=TonalFeedbackStop::cancelled;out.selected.reset();out.fresh.reset();}
    return out;
}
// Single-seed control retains its original interface and policy.
[[nodiscard]] inline std::optional<IterativeTonalFeedback> run_iterative_tonal_feedback(
    const canonical::EngineSeedRequest& request,const canonical::AnchoredOrdinarySeed& anchor,
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const ProductNativeOnePassSpec& spec,const std::string& generation,dsp::ModuleInstanceId instance,
    std::size_t exploration_cap,const std::atomic<bool>* cancellation=nullptr,
    TonalFeedbackCalibration calibration=TonalFeedbackCalibration::measured_offset) {
    return run_tonal_feedback_seed_bank(request,std::span<const canonical::AnchoredOrdinarySeed>{&anchor,1U},
        fixed,amount,owners,originals,spec,generation,instance,exploration_cap,cancellation,calibration);
}
} // namespace rgsml::app::l3_automatch::engine_v3
