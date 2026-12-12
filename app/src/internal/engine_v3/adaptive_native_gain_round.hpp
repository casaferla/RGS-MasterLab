#pragma once
#include "host_gain_residual_nomination.hpp"
#include "native_coordinated_gain_round.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Qualification-only adaptive round. One actual anchor, at most two
// residual-derived proposals, one reserved fresh replay. A single
// invocation-owned budget and receipt store; no synthetic admission.
struct AdaptiveGainTrial final {
    bool measured{},admitted{};
    std::optional<double> balanced_target;
    std::optional<double> diagnostic_total;
};
struct AdaptiveGainRound final {
    std::vector<AdaptiveGainTrial> trials;
    std::optional<GainResidualStep> step;
    std::size_t claims{},receipts{},fresh_attempts{};
    std::optional<std::size_t> selected;
    std::optional<canonical::FreshNativeReplay> fresh;
    bool cancelled{};
    [[nodiscard]] bool verified()const noexcept {
        return !cancelled&&selected&&fresh&&fresh->conformance().native_numerical_evidence_passed();
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<AdaptiveGainRound> run_adaptive_native_gain_round(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::size_t gain_index,std::size_t threshold_index,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const canonical::SeedPermissions& permissions,
    double trust_radius_db,std::size_t exploration_cap,const std::atomic<bool>* cancellation=nullptr) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!file_based_lra_policy_attested||exploration_cap!=3U||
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
    AdaptiveGainRound out;
    const auto measure=[&](const c::CandidateDraft& d)->Receipt{
        if(stopped()||!c::direct_endpoint_candidate_permitted(baseline,d,permissions,assessment.corrective)||
           !budget.try_claim())return {};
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
        if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}};
    if(!anchor||stopped()){finish_counts();return out;}
    const c::EngineFinalProposal initial{{center,anchor->ticket},{center,anchor->ticket},inventory};
    const auto initial_assessed=c::assess_host_final_proposal(initial,baseline,owners,fixed,*context,allowed,receipts);
    if(!initial_assessed)return {};
    out.trials[0].diagnostic_total=initial_assessed->anchor_total.total;
    auto best=initial_assessed->anchor_total;
    Receipt best_receipt=anchor;
    c::CandidateDraft best_draft=center;
    std::size_t best_index=0U;
    out.step=nominate_host_gain_residual_step(baseline,center,inventory,gain_index,threshold_index,
        receipts,*context,fixed,anchor->ticket,permissions,trust_radius_db);
    if(out.step){
        const std::array<double,1> directions{out.step->delta_db};
        const std::array<m10_frozen::ExactCacheBytes,1> seen{center.candidate_identity};
        const auto plan=plan_coordinated_gain_round(baseline,center,inventory,gain_index,threshold_index,
            directions,permissions,assessment.corrective,seen,exploration_cap-budget.issued());
        if(!plan||plan->pairs.size()!=1U)return {};
        for(const auto* d:{&plan->pairs[0].drafts.gain_only,&plan->pairs[0].drafts.translated}){
            if(stopped())break;
            const auto receipt=measure(*d);
            if(!receipt)continue;
            const c::EngineFinalProposal proposal{{center,anchor->ticket},{*d,receipt->ticket},inventory};
            const auto assessed=c::assess_host_final_proposal(proposal,baseline,owners,fixed,*context,allowed,receipts);
            if(!assessed)continue;
            out.trials.back().diagnostic_total=assessed->candidate_total.total;
            const auto choice=c::choose_final_diagnostic(best,assessed->candidate_total);
            if(!choice)return {};
            if(*choice==c::SearchFinalChoice::refined){
                best=assessed->candidate_total;best_draft=*d;best_receipt=receipt;
                best_index=out.trials.size()-1U;
            }
        }
    }
    finish_counts();
    if(budget.denied()||out.claims!=out.trials.size())return {};
    if(out.cancelled||!(best.balanced_target<*fixed_balanced))return out;
    out.selected=best_index;
    receipts.clear();
    ++out.fresh_attempts;
    out.fresh=c::FreshNativeReplay::execute(baseline,best_draft,*best_receipt,owners,originals,fixed,spec,
        generation,amount,requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
    if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}
    return out;
}
} // namespace rgsml::app::l3_automatch::engine_v3
