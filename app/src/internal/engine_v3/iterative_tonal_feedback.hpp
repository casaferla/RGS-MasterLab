#pragma once
#include "measured_tonal_feedback.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

enum class TonalSeedSchedule { winner_only, diversity_first };
enum class TonalFeedbackStop { unavailable, budget, unchanged, no_improvement, cancelled };
struct TonalFeedbackTrial final {
    bool measured{},admitted{},accepted{};
    std::size_t seed_index{};
    std::optional<double> balanced_target,diagnostic_total;
};
struct IterativeTonalFeedback final {
    std::vector<TonalFeedbackTrial> trials;
    std::vector<MeasuredTonalFeedback> nominations;
    std::optional<std::size_t> selected;
    std::optional<std::size_t> selected_seed,initial_seed;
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
    TonalFeedbackCalibration calibration=TonalFeedbackCalibration::measured_offset,
    TonalSeedSchedule schedule=TonalSeedSchedule::winner_only) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const std::array<bool,4> tonal{true,false,false,false};
    if(stopped()||(schedule!=TonalSeedSchedule::winner_only&&schedule!=TonalSeedSchedule::diversity_first)||(calibration!=TonalFeedbackCalibration::measured_offset&&calibration!=TonalFeedbackCalibration::model_only)||exploration_cap<1U||exploration_cap>5U||request.corrective!=tonal||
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
    const auto measure=[&](const c::CandidateDraft& d,std::size_t family)->Receipt {
        if(stopped()||!c::direct_endpoint_candidate_permitted(base,d,allowed,tonal)||
           std::find(seen.begin(),seen.end(),d.candidate_identity)!=seen.end()||!budget.try_claim())return {};
        seen.push_back(d.candidate_identity);
        const auto evidence=c::evaluate_host_native_trial(base,d,owners,originals,fixed,spec,generation,
            amount,tonal,request.independent_ceiling,true,*context,cancellation);
        TonalFeedbackTrial row;row.seed_index=family;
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
    // Each family has an immutable original measured anchor and a
    // separate diagnostic score. Across families compare ONLY the common
    // balanced target; never compare their anchor-dependent penalties.
    struct Family {
        std::size_t seed_index,trial_index;
        Receipt original,current;
        c::CandidateDraft draft;
        c::CanonicalDiagnosticTotal total;
        bool closed{};
        TonalFeedbackStop reason{TonalFeedbackStop::unavailable};
    };
    std::vector<Family> families;
    for(std::size_t i=0;i<seeds.size()&&!stopped();++i){
        const auto& seed=seeds[i];
        const auto& draft=*seed.entry.candidate;
        if(!c::direct_endpoint_candidate_permitted(base,draft,allowed,tonal))return {};
        if(std::find(seen.begin(),seen.end(),draft.candidate_identity)!=seen.end())continue;
        const auto receipt=measure(draft,i);
        if(!receipt||stopped())continue;
        const c::EngineFinalProposal proposal{{draft,receipt->ticket},{draft,receipt->ticket},seed.anchor};
        const auto seed_assessment=c::assess_host_final_proposal(proposal,base,owners,fixed,*context,allowed,receipts);
        if(!seed_assessment)return {};
        out.trials.back().diagnostic_total=seed_assessment->anchor_total.total;
        families.push_back(Family{i,out.trials.size()-1U,receipt,receipt,draft,seed_assessment->anchor_total});
    }
    out.seed_claims=budget.issued();
    if(families.empty()||stopped()){finish();return out;}
    const auto best_family=[&]()->std::size_t {
        std::size_t winner=0U;
        for(std::size_t i=1U;i<families.size();++i)
            if(families[i].total.balanced_target<families[winner].total.balanced_target)winner=i;
        return winner;
    };
    auto winner=best_family();
    out.initial_seed=families[winner].seed_index;
    out.trials[families[winner].trial_index].accepted=true;
    const auto refine=[&](Family& family)->bool {
        if(family.closed||budget.issued()>=exploration_cap||stopped())return true;
        const auto& original_seed=seeds[family.seed_index];
        const auto& center=*original_seed.entry.candidate;
        const auto next=nominate_receipt_tonal_feedback(request,fixed,amount,owners,generation,family.draft,
            receipts,family.current->ticket,instance,cancellation,calibration);
        const auto close=[&](TonalFeedbackStop reason){family.closed=true;family.reason=reason;};
        if(!next||!next->seed.entry.candidate){close(TonalFeedbackStop::unavailable);return true;}
        out.nominations.push_back(*next);
        const auto& draft=*next->seed.entry.candidate;
        if(std::find(seen.begin(),seen.end(),draft.candidate_identity)!=seen.end()){
            close(TonalFeedbackStop::unchanged);return true;
        }
        const auto before=budget.issued();
        const auto receipt=measure(draft,family.seed_index);
        if(stopped())return true;
        if(budget.issued()!=before+1U)return false;
        if(!receipt){close(TonalFeedbackStop::no_improvement);return true;}
        const c::EngineFinalProposal proposal{{center,family.original->ticket},{draft,receipt->ticket},original_seed.anchor};
        const auto comparison=c::assess_host_final_proposal(proposal,base,owners,fixed,*context,allowed,receipts);
        if(!comparison)return false;
        out.trials.back().diagnostic_total=comparison->candidate_total.total;
        const auto choice=c::choose_final_diagnostic(family.total,comparison->candidate_total);
        if(!choice)return false;
        if(*choice!=c::SearchFinalChoice::refined){close(TonalFeedbackStop::no_improvement);return true;}
        family.total=comparison->candidate_total;family.draft=draft;family.current=receipt;
        family.trial_index=out.trials.size()-1U;out.trials.back().accepted=true;
        return true;
    };
    // Diversity control: at most one first refinement opportunity per
    // admitted lineage before committing the remaining budget to the
    // best measured lineage. No extra fresh replay or budget increase.
    if(schedule==TonalSeedSchedule::diversity_first&&families.size()>1U){
        for(auto& family:families){
            if(budget.issued()>=exploration_cap||stopped())break;
            out.trials[family.trial_index].accepted=true;
            if(!refine(family))return {};
        }
        winner=best_family();
    }
    auto& best=families[winner];
    while(budget.issued()<exploration_cap&&!stopped()&&!best.closed)
        if(!refine(best))return {};
    out.stop=budget.issued()==exploration_cap?TonalFeedbackStop::budget:best.reason;
    finish();
    if(budget.denied()||out.claims!=out.trials.size())return {};
    if(out.stop==TonalFeedbackStop::cancelled||!(best.total.balanced_target<*fixed_balanced))return out;
    out.selected=best.trial_index;
    out.selected_seed=best.seed_index;
    receipts.clear();
    ++out.fresh_attempts;
    out.fresh=c::FreshNativeReplay::execute(base,best.draft,*best.current,owners,originals,fixed,spec,
        generation,amount,tonal,request.independent_ceiling,true,cancellation);
    if(stopped()){out.stop=TonalFeedbackStop::cancelled;out.selected.reset();out.selected_seed.reset();out.fresh.reset();}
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
        fixed,amount,owners,originals,spec,generation,instance,exploration_cap,cancellation,calibration,TonalSeedSchedule::winner_only);
}
} // namespace rgsml::app::l3_automatch::engine_v3
