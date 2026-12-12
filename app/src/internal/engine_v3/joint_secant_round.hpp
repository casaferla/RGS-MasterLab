#pragma once
#include "joint_secant_nomination.hpp"
#include "adaptive_native_gain_round.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Single host-owned budget for the three probes and optional secant
// candidate. Unlike the scalar invariance pilot, the secant learns
// from whole-graph observations; interposed retained DSP need not commute.
struct JointSecantRound final {
    AdaptiveGainRound result;
    std::optional<JointSecantNomination> nomination;
    std::optional<double> probe_db;
    std::array<std::optional<double>,4> measured_domain_loss{};
    std::size_t active_retained{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<JointSecantRound> run_joint_secant_round(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::size_t gi,std::size_t ti,double probe,
    const canonical::SeedPermissions& permissions,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double ceiling,
    const std::atomic<bool>* cancellation=nullptr) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!std::isfinite(probe)||probe==0.0||std::abs(probe)>1.0||
       gi>=inventory.bindings.size()||ti>=inventory.bindings.size()||
       inventory.bindings.size()!=2U||baseline.inventory.has_p2())return {};
    const auto context=c::qualification_context(owners,fixed,generation,amount,requested,ceiling);
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!context||!gate.valid_current||!gate.corrective[1]||!gate.corrective[3])return {};
    const auto allowed=c::direct_endpoint_permissions(permissions,gate.corrective);
    const auto pair=matched_gain_threshold_drafts(baseline,center,inventory,gi,ti,probe,allowed);
    if(!pair)return {};
    // Restrict changes to Gain and Compressor; all other active nodes
    // are exact retained user nodes, in their original positions.
    const auto gp=c::coordinate_instance_position(center,inventory.bindings[gi].request);
    const auto tp=c::coordinate_instance_position(center,inventory.bindings[ti].request);
    if(!gp||!tp||*gp>=*tp||center.chain.instances().size()!=baseline.chain.instances().size())return {};
    JointSecantRound run;run.probe_db=probe;
    for(std::size_t i=0;i<center.chain.instances().size();++i){
        if(i==*gp||i==*tp)continue;
        if(center.chain.instances()[i]!=baseline.chain.instances()[i]||center.bindings[i]!=baseline.bindings[i])return {};
        if(center.chain.instances()[i].active())++run.active_retained;
    }
    const auto fixedCost=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,amount,gate.corrective);
    const auto fixedBalanced=m10_frozen::balanced_native_target_loss(fixedCost,fixedCost);
    if(!fixedBalanced)return {};
    c::HostTrialBudget budget(4U);
    c::HostReceiptStore<c::NativeDraftQualification> receipts(4U);
    using Receipt=c::HostReceiptStore<c::NativeDraftQualification>::Receipt;
    auto& out=run.result;
    std::vector<m10_frozen::ExactCacheBytes> seen;
    const auto measure=[&](const c::CandidateDraft& draft)->Receipt{
        if(stopped()||!c::direct_endpoint_candidate_permitted(baseline,draft,allowed,gate.corrective)||
           std::find(seen.begin(),seen.end(),draft.candidate_identity)!=seen.end()||!budget.try_claim())return {};
        seen.push_back(draft.candidate_identity);
        const auto evidence=c::evaluate_host_native_trial(baseline,draft,owners,originals,fixed,spec,generation,
            amount,requested,ceiling,true,*context,cancellation);
        AdaptiveGainTrial row;Receipt retained;
        if(evidence){
            row.measured=evidence->target.valid_measured();
            row.balanced_target=m10_frozen::balanced_native_target_loss(fixedCost,evidence->target);
            if(evidence->admissible_diagnostic()){
                retained=receipts.retain(*evidence);row.admitted=static_cast<bool>(retained);
            }
        }
        out.trials.push_back(row);return retained;
    };
    const auto finish=[&]{
        out.claims=budget.issued();out.receipts=receipts.size();
        if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}
    };
    const auto anchor=measure(center);
    if(!anchor||stopped()){finish();return run;}
    const c::EngineFinalProposal initial{{center,anchor->ticket},{center,anchor->ticket},inventory};
    const auto assessed=c::assess_host_final_proposal(initial,baseline,owners,fixed,*context,allowed,receipts);
    if(!assessed)return {};
    auto best=assessed->anchor_total;auto bestDraft=center;Receipt bestReceipt=anchor;
    std::size_t bestIndex=0U;out.trials[0].diagnostic_total=best.total;
    const auto consider=[&](const c::CandidateDraft& draft,const Receipt& receipt)->bool{
        if(!receipt)return true;
        const c::EngineFinalProposal offer{{center,anchor->ticket},{draft,receipt->ticket},inventory};
        const auto comparison=c::assess_host_final_proposal(offer,baseline,owners,fixed,*context,allowed,receipts);
        if(!comparison)return false;
        out.trials.back().diagnostic_total=comparison->candidate_total.total;
        const auto choice=c::choose_final_diagnostic(best,comparison->candidate_total);
        if(!choice)return false;
        if(*choice==c::SearchFinalChoice::refined){
            best=comparison->candidate_total;bestDraft=draft;bestReceipt=receipt;bestIndex=out.trials.size()-1U;
        }
        return true;
    };
    const auto gainOnly=measure(pair->gain_only);
    if(!stopped()&&!consider(pair->gain_only,gainOnly))return {};
    const auto translated=measure(pair->translated);
    if(!stopped()&&!consider(pair->translated,translated))return {};
    if(!stopped()&&gainOnly&&translated){
        const std::array<std::string,3> tickets{anchor->ticket,gainOnly->ticket,translated->ticket};
        run.nomination=nominate_joint_secant(baseline,center,inventory,gi,ti,probe,allowed,owners,fixed,
            *context,receipts,tickets,cancellation);
        if(run.nomination&&!stopped()){
            const auto extra=measure(run.nomination->draft);
            if(!stopped()&&!consider(run.nomination->draft,extra))return {};
        }
    }
    finish();
    if(budget.denied()||out.claims!=out.trials.size())return {};
    if(out.cancelled||!(best.balanced_target<*fixedBalanced))return run;
    out.selected=bestIndex;run.measured_domain_loss=bestReceipt->target.domain_loss;
    receipts.clear();++out.fresh_attempts;
    out.fresh=c::FreshNativeReplay::execute(baseline,bestDraft,*bestReceipt,owners,originals,fixed,spec,
        generation,amount,requested,ceiling,true,cancellation);
    if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}
    return run;
}
} // namespace rgsml::app::l3_automatch::engine_v3
