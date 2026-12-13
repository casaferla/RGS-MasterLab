#pragma once
#include "multi_secant_nomination.hpp"
#include "adaptive_native_gain_round.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Single host-owned budget: anchor, N independent probes, optional
// nomination and one terminal fresh replay. Research-only.
struct MultiSecantTrialSafety final {
    bool available{},peak_pass{},protected_pass{},stereo_required{},stereo_pass{};
    int peak_reason{-1},protected_reason{-1},stereo_reason{-1},low_end_ordinal{-1};
    std::array<std::size_t,27> protected_vetoes{};
    std::optional<double> full_peak;
    std::array<std::optional<double>,4> domain_loss{};
};
struct MultiSecantRound final {
    std::vector<MultiSecantTrialSafety> trial_safety;
    bool swapped_ticket_refused{};
    std::size_t anchor_attempts{},reflection_attempts{};
    std::vector<int> probe_signs;
    std::vector<std::size_t> modeled_axes;
    std::vector<std::size_t> control_axes;
    bool measured_control_attempted{};
    std::optional<std::size_t> anchor_index;
    AdaptiveGainRound result;
    std::optional<MultiSecantNomination> nomination;
    std::array<std::optional<double>,4> measured_domain_loss{};
    std::size_t active_retained{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<MultiSecantRound> run_multi_secant_round(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& initial_center,
    const canonical::CoordinateInventory& initial_inventory,const std::vector<double>& radii,
    const canonical::SeedPermissions& permissions,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double ceiling,
    const std::atomic<bool>* cancellation=nullptr,
    const std::vector<std::vector<double>>& fallback_fractions={},bool allow_reflection=false,bool allow_reduction=false,bool measured_control=false,bool all_measured_improvements=false) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto n=initial_inventory.bindings.size();
    if(stopped()||n<2U||n>8U||radii.size()!=n||baseline.inventory.has_p2()||fallback_fractions.size()>2U||(all_measured_improvements&&!measured_control))return {};
    auto center=initial_center;auto inventory=initial_inventory;
    const auto context=c::qualification_context(owners,fixed,generation,amount,requested,ceiling);
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!context||!gate.valid_current)return {};
    const auto allowed=c::direct_endpoint_permissions(permissions,gate.corrective);
    auto graphs=multi_secant_probes(baseline,center,inventory,radii);
    if(!graphs||center.chain.instances().size()!=baseline.chain.instances().size())return {};
    std::vector<std::size_t> editable;
    for(const auto& binding:inventory.bindings){
        const auto pos=c::coordinate_instance_position(center,binding.request);
        if(!pos||!center.chain.instances()[*pos].active())return {};
        editable.push_back(*pos);
    }
    MultiSecantRound run;
    for(std::size_t i=0;i<center.chain.instances().size();++i){
        if(std::find(editable.begin(),editable.end(),i)!=editable.end())continue;
        if(center.chain.instances()[i]!=baseline.chain.instances()[i]||center.bindings[i]!=baseline.bindings[i])return {};
        if(center.chain.instances()[i].active())++run.active_retained;
    }
    const auto fixedCost=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,amount,gate.corrective);
    const auto fixedBalanced=m10_frozen::balanced_native_target_loss(fixedCost,fixedCost);
    if(!fixedBalanced)return {};
    const auto cap=n+2U+fallback_fractions.size()+(allow_reflection?1U:0U);
    c::HostTrialBudget budget(cap);
    c::HostReceiptStore<c::NativeDraftQualification> receipts(cap);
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
        MultiSecantTrialSafety diagnostic;
        if(evidence){
            const auto& safety=evidence->safety;
            diagnostic.available=true;
            diagnostic.peak_pass=safety.peak.passes();
            diagnostic.protected_pass=safety.protected_k.is_admissible();
            diagnostic.stereo_required=safety.stereo_required;
            diagnostic.stereo_pass=!safety.stereo_required||(safety.stereo&&safety.stereo->passes_hard_gate());
            diagnostic.peak_reason=static_cast<int>(safety.peak.reason);
            diagnostic.protected_reason=static_cast<int>(safety.protected_k.reason);
            if(safety.stereo){
                diagnostic.stereo_reason=static_cast<int>(safety.stereo->reason);
                if(safety.stereo->low_end_cutoff_ordinal)
                    diagnostic.low_end_ordinal=static_cast<int>(*safety.stereo->low_end_cutoff_ordinal);
            }
            if(evidence->protection_shadow)diagnostic.protected_vetoes=evidence->protection_shadow->strict_vetoes;
            diagnostic.full_peak=evidence->full_m16_peak;
            diagnostic.domain_loss=evidence->target.domain_loss;
            row.measured=evidence->target.valid_measured();
            row.balanced_target=m10_frozen::balanced_native_target_loss(fixedCost,evidence->target);
            if(evidence->admissible_diagnostic()){
                retained=receipts.retain(*evidence);row.admitted=static_cast<bool>(retained);
            }
        }
        out.trials.push_back(row);run.trial_safety.push_back(diagnostic);return retained;
    };
    const auto finish=[&]{
        out.claims=budget.issued();out.receipts=receipts.size();
        if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}
    };
    auto anchor=measure(center);
    run.anchor_attempts=out.trials.size();
    // Bounded opt-in fallback. Reject-only evidence never enters the model.
    // Each new anchor must have a fresh, authorized coordinate inventory;
    // no duplicate render and no expansion of the original permission set.
    std::vector<c::CoordinateRequest> requests;
    for(const auto& binding:initial_inventory.bindings)requests.push_back(binding.request);
    for(const auto& fractions:fallback_fractions){
        if(anchor||stopped())break;
        auto alternative=multi_secant_draft(baseline,initial_center,initial_inventory,radii,fractions);
        if(!alternative||!c::direct_endpoint_candidate_permitted(baseline,*alternative,allowed,gate.corrective))continue;
        auto alternative_inventory=c::search_coordinates(baseline,*alternative,requests,initial_inventory.sample_rate,allowed);
        if(!alternative_inventory)continue;
        auto alternative_graphs=multi_secant_probes(baseline,*alternative,*alternative_inventory,radii);
        if(!alternative_graphs||std::any_of(alternative_graphs->begin(),alternative_graphs->end(),[&](const auto& d){
            return std::find(seen.begin(),seen.end(),d.candidate_identity)!=seen.end()||
                !c::direct_endpoint_candidate_permitted(baseline,d,allowed,gate.corrective);}))continue;
        anchor=measure(*alternative);run.anchor_attempts=out.trials.size();
        if(anchor){center=std::move(*alternative);inventory=std::move(*alternative_inventory);graphs=std::move(alternative_graphs);}
    }
    if(!anchor||stopped()){finish();return run;}
    run.anchor_index=out.trials.size()-1U;
    const c::EngineFinalProposal initial{{center,anchor->ticket},{center,anchor->ticket},inventory};
    const auto assessed=c::assess_host_final_proposal(initial,baseline,owners,fixed,*context,allowed,receipts);
    if(!assessed)return {};
    auto best=assessed->anchor_total;auto bestDraft=center;Receipt bestReceipt=anchor;
    std::size_t bestIndex=*run.anchor_index;out.trials[bestIndex].diagnostic_total=best.total;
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
    std::vector<std::string> tickets{anchor->ticket};
    std::vector<std::pair<double,std::size_t>> measured_improvements;
    run.probe_signs.assign(n,1);
    for(std::size_t i=1;i<graphs->size()&&!stopped();++i){
        const auto before=out.trials.size();
        auto receipt=measure((*graphs)[i]);
        if(!stopped()&&!consider((*graphs)[i],receipt))return {};
        // Only a genuinely measured, safety-refused endpoint can trigger
        // the one reserved reflection. Never learn from rejected evidence.
        if(!receipt&&!stopped()&&allow_reflection&&run.reflection_attempts==0U&&
           out.trials.size()==before+1U&&out.trials.back().measured&&
           run.trial_safety.back().available&&(!run.trial_safety.back().peak_pass||
           !run.trial_safety.back().protected_pass||!run.trial_safety.back().stereo_pass)){
            std::vector<double> fractions(n,0.0);fractions[i-1U]=-1.0;
            const auto reflected=multi_secant_draft(baseline,center,inventory,radii,fractions);
            if(reflected&&c::direct_endpoint_candidate_permitted(baseline,*reflected,allowed,gate.corrective)&&
               std::find(seen.begin(),seen.end(),reflected->candidate_identity)==seen.end()){
                ++run.reflection_attempts;
                receipt=measure(*reflected);
                if(!stopped()&&!consider(*reflected,receipt))return {};
                if(receipt)run.probe_signs[i-1U]=-1;
            }
        }
        if(receipt){
            tickets.push_back(receipt->ticket);run.modeled_axes.push_back(i-1U);
            const auto value=out.trials.back().balanced_target;
            if(value&&*value<assessed->anchor_total.balanced_target)
                measured_improvements.emplace_back(*value,i-1U);
        }
    }
    if(!stopped()&&measured_control){
        // Matched-budget nonpredictive comparator: combine the two best
        // admitted single-axis improvements, or all improving axes in the
        // predeclared stronger control, ranked by measured Jbalanced.
        // No residual projection, no tuning against the known oracle.
        std::sort(measured_improvements.begin(),measured_improvements.end());
        if(measured_improvements.size()>=2U){
            std::vector<double> fractions(n,0.0);
            const auto count=all_measured_improvements?measured_improvements.size():std::size_t{2};
            for(std::size_t k=0;k<count;++k){
                const auto axis=measured_improvements[k].second;
                fractions[axis]=static_cast<double>(run.probe_signs[axis]);
                run.control_axes.push_back(axis);
            }
            const auto draft=multi_secant_draft(baseline,center,inventory,radii,fractions);
            if(draft&&c::direct_endpoint_candidate_permitted(baseline,*draft,allowed,gate.corrective)&&
               std::find(seen.begin(),seen.end(),draft->candidate_identity)==seen.end()){
                run.measured_control_attempted=true;
                const auto extra=measure(*draft);
                if(!stopped()&&!consider(*draft,extra))return {};
            }
        }
    }else if(!stopped()&&(tickets.size()==n+1U||(allow_reduction&&run.modeled_axes.size()>=2U))){
        // Only authenticated measured directions enter the reduced model.
        // The host final assessment still uses the original full inventory.
        std::vector<c::CoordinateRequest> model_requests;
        std::vector<double> model_radii;
        std::vector<int> model_signs;
        for(const auto axis:run.modeled_axes){
            model_requests.push_back(inventory.bindings[axis].request);
            model_radii.push_back(radii[axis]);
            model_signs.push_back(run.probe_signs[axis]);
        }
        const auto model_inventory=c::search_coordinates(baseline,center,model_requests,inventory.sample_rate,allowed);
        if(!model_inventory)return {};
        auto swapped=tickets;std::swap(swapped[1],swapped[2]);
        run.swapped_ticket_refused=!nominate_multi_secant(baseline,center,*model_inventory,model_radii,allowed,owners,fixed,
            *context,receipts,swapped,cancellation,model_signs,seen);
        if(!run.swapped_ticket_refused)return {};
        run.nomination=nominate_multi_secant(baseline,center,*model_inventory,model_radii,allowed,owners,fixed,
            *context,receipts,tickets,cancellation,model_signs,seen);
        if(run.nomination){
            std::vector<double> expanded(n,0.0);
            for(std::size_t j=0;j<run.modeled_axes.size();++j)
                expanded[run.modeled_axes[j]]=run.nomination->fractions[j];
            const auto checked=multi_secant_draft(baseline,center,inventory,radii,expanded);
            if(!checked||checked->candidate_identity!=run.nomination->draft.candidate_identity)return {};
            run.nomination->fractions=std::move(expanded);
        }
        if(run.nomination&&!stopped()&&std::find(seen.begin(),seen.end(),run.nomination->draft.candidate_identity)==seen.end()){
            const auto extra=measure(run.nomination->draft);
            if(!stopped()&&!consider(run.nomination->draft,extra))return {};
        }
    }
    finish();
    if(budget.denied()||out.claims!=out.trials.size()||run.trial_safety.size()!=out.trials.size())return {};
    if(out.cancelled||!(best.balanced_target<*fixedBalanced))return run;
    out.selected=bestIndex;run.measured_domain_loss=bestReceipt->target.domain_loss;
    receipts.clear();++out.fresh_attempts;
    out.fresh=c::FreshNativeReplay::execute(baseline,bestDraft,*bestReceipt,owners,originals,fixed,spec,
        generation,amount,requested,ceiling,true,cancellation);
    if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}
    return run;
}
} // namespace rgsml::app::l3_automatch::engine_v3
