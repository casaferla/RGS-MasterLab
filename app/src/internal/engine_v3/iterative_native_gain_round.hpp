#pragma once
#include "adaptive_native_gain_round.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Qualification-only iterative arm; retain the CI025 control unchanged.
// One anchor + complete pairs; cap stays bounded for the research sweep.
[[nodiscard]] constexpr bool valid_iterative_gain_cap(std::size_t cap) noexcept {
    return cap>=3U&&cap<=9U&&cap%2U==1U;
}
enum class IterativeGainStop { unavailable, budget, no_improvement, cancelled };
struct IterativeGainRound final {
    AdaptiveGainRound result;
    std::vector<GainResidualStep> steps;
    std::vector<std::size_t> round_centers;
    IterativeGainStop stop{IterativeGainStop::unavailable};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<IterativeGainRound> run_iterative_native_gain_round(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::size_t gain_index,std::size_t threshold_index,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const canonical::SeedPermissions& permissions,
    double trust_radius_db,std::size_t exploration_cap,const std::atomic<bool>* cancellation=nullptr,
    GainNominationScope scope=GainNominationScope::strict_two_node) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!file_based_lra_policy_attested||!valid_iterative_gain_cap(exploration_cap)||
       !std::isfinite(trust_radius_db)||trust_radius_db<=0.0||trust_radius_db>6.0)return {};
    const auto context=c::qualification_context(owners,fixed,generation,amount,requested,independent_ceiling);
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!context||!assessment.valid_current||!assessment.corrective[1]||!assessment.corrective[3]||
       !c::direct_endpoint_candidate_permitted(baseline,center,permissions,assessment.corrective))return {};
    const auto allowed=c::direct_endpoint_permissions(permissions,assessment.corrective);
    const auto fixed_target=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,amount,assessment.corrective);
    const auto fixed_balanced=m10_frozen::balanced_native_target_loss(fixed_target,fixed_target);
    if(!fixed_balanced)return {};
    c::HostTrialBudget budget(exploration_cap);
    c::HostReceiptStore<c::NativeDraftQualification> receipts(exploration_cap);
    using Receipt=c::HostReceiptStore<c::NativeDraftQualification>::Receipt;
    IterativeGainRound run;
    auto& out=run.result;
    std::vector<m10_frozen::ExactCacheBytes> seen;
    std::vector<c::CoordinateRequest> requests;
    for(const auto& item:inventory.bindings)requests.push_back(item.request);
    if(gain_index>=requests.size()||threshold_index>=requests.size())return {};
    const auto measure=[&](const c::CandidateDraft& d)->Receipt{
        if(stopped()||!c::direct_endpoint_candidate_permitted(baseline,d,permissions,assessment.corrective)||
           !budget.try_claim())return {};
        seen.push_back(d.candidate_identity);
        const auto evidence=c::evaluate_host_native_trial(baseline,d,owners,originals,fixed,spec,generation,
            amount,requested,independent_ceiling,file_based_lra_policy_attested,*context,cancellation);
        AdaptiveGainTrial row;
        Receipt retained;
        if(evidence){
            row.measured=evidence->target.valid_measured();
            row.balanced_target=m10_frozen::balanced_native_target_loss(fixed_target,evidence->target);
            if(evidence->admissible_diagnostic()){
                retained=receipts.retain(*evidence);
                row.admitted=static_cast<bool>(retained);
            }
        }
        out.trials.push_back(row);
        return retained;
    };
    const auto anchor=measure(center);
    const auto finish_counts=[&]{out.claims=budget.issued();out.receipts=receipts.size();
        if(stopped()){out.cancelled=true;run.stop=IterativeGainStop::cancelled;out.selected.reset();out.fresh.reset();}};
    if(!anchor||stopped()){finish_counts();return run;}
    const c::EngineFinalProposal initial{{center,anchor->ticket},{center,anchor->ticket},inventory};
    const auto initial_assessed=c::assess_host_final_proposal(initial,baseline,owners,fixed,*context,allowed,receipts);
    if(!initial_assessed)return {};
    out.trials[0].diagnostic_total=initial_assessed->anchor_total.total;
    auto best=initial_assessed->anchor_total;
    Receipt best_receipt=anchor;
    c::CandidateDraft best_draft=center;
    std::size_t best_index=0U;
    while(exploration_cap-budget.issued()>=2U&&!stopped()){
        const auto current=c::search_coordinates(baseline,best_draft,requests,inventory.sample_rate,allowed);
        if(!current)return {};
        const auto find_index=[&](const c::CoordinateRequest& req)->std::optional<std::size_t>{
            for(std::size_t i=0;i<current->bindings.size();++i){
                const auto& item=current->bindings[i].request;
                if(item.slot==req.slot&&c::same_coordinate(item,req))return i;
            }
            return {};
        };
        const auto gi=find_index(requests[gain_index]),ti=find_index(requests[threshold_index]);
        if(!gi||!ti)return {};
        const auto step=nominate_host_gain_residual_step(baseline,best_draft,*current,*gi,*ti,
            receipts,*context,fixed,best_receipt->ticket,permissions,trust_radius_db,scope);
        if(!step){run.stop=IterativeGainStop::unavailable;break;}
        const std::array<double,1> directions{step->delta_db};
        const auto plan=plan_coordinated_gain_round(baseline,best_draft,*current,*gi,*ti,
            directions,permissions,assessment.corrective,seen,exploration_cap-budget.issued());
        if(!plan)return {};
        if(plan->pairs.size()!=1U){run.stop=IterativeGainStop::unavailable;break;}
        if(!out.step)out.step=step;
        run.steps.push_back(*step);
        run.round_centers.push_back(best_index);
        const auto before=best_index;
        const auto claims_before=budget.issued();
        for(const auto* d:{&plan->pairs[0].drafts.gain_only,&plan->pairs[0].drafts.translated}){
            if(stopped())break;
            const auto receipt=measure(*d);
            if(!receipt)continue;
            // Keep the original measured anchor and inventory for ALL scores.
            const c::EngineFinalProposal proposal{{center,anchor->ticket},{*d,receipt->ticket},inventory};
            const auto assessed=c::assess_host_final_proposal(proposal,baseline,owners,fixed,*context,allowed,receipts);
            if(!assessed)return {};
            out.trials.back().diagnostic_total=assessed->candidate_total.total;
            const auto choice=c::choose_final_diagnostic(best,assessed->candidate_total);
            if(!choice)return {};
            if(*choice==c::SearchFinalChoice::refined){
                best=assessed->candidate_total;best_draft=*d;best_receipt=receipt;
                best_index=out.trials.size()-1U;
            }
        }
        if(stopped())break;
        if(budget.issued()-claims_before!=2U)return {};
        if(best_index==before){run.stop=IterativeGainStop::no_improvement;break;}
        if(exploration_cap-budget.issued()<2U)run.stop=IterativeGainStop::budget;
    }
    finish_counts();
    if(budget.denied()||out.claims!=out.trials.size())return {};
    if(out.cancelled||best_index==0U||!(best.balanced_target<*fixed_balanced))return run;
    out.selected=best_index;
    receipts.clear();
    ++out.fresh_attempts;
    out.fresh=c::FreshNativeReplay::execute(baseline,best_draft,*best_receipt,owners,originals,fixed,spec,
        generation,amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
    if(stopped()){out.cancelled=true;run.stop=IterativeGainStop::cancelled;out.selected.reset();out.fresh.reset();}
    return run;
}
} // namespace rgsml::app::l3_automatch::engine_v3
