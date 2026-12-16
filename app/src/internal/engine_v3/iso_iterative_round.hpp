#pragma once
#include "multi_secant_nomination.hpp"
#include "adaptive_native_gain_round.hpp"
#include "../l3_native_balanced_residual_attribution.hpp"
#include "../l3_canonical_residual_routes.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Research V2.1-style comparator, not a registered production engine.
// Uses only measured TDS and a single scalar LUFS/gain secant.
// All edits are decoded relative to the original bounded inventory.
struct IsoIterativeTrial final {
    std::size_t axis{};
    bool correction{},measured{},admitted{},eligible{},accepted{};
    std::optional<double> lufs,tds;
    bool peak_pass{},protected_pass{},stereo_pass{};
    std::array<std::optional<double>,4> domains{};
};
struct IsoIterativeRound final {
    std::vector<IsoIterativeTrial> trials;
    std::optional<double> target_lufs,anchor_tds,best_tds,fresh_tds,fresh_lufs,gain_slope;
    std::size_t claims{},receipts{},fresh_attempts{};
    std::optional<double> iso_gain_radius;
    std::array<std::optional<double>,4> fresh_domains{};
    std::optional<std::size_t> selected;
    std::optional<canonical::FreshNativeReplay> fresh;
    bool cancelled{};
    [[nodiscard]] bool verified()const noexcept {
        return !cancelled&&selected&&fresh&&fresh->conformance().native_numerical_evidence_passed();
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

// Correction is a new bounded real DSP trial, never a post-render gain
// or a free evaluation. Refuse rather than clamp the original radius.
[[nodiscard]] inline std::optional<double> iso_iterative_gain_fraction(
    double current_fraction,double measured_lufs,double target_lufs,double slope) {
    if(!std::isfinite(current_fraction)||std::abs(current_fraction)>1.0||
       !std::isfinite(measured_lufs)||!std::isfinite(target_lufs)||
       !std::isfinite(slope)||std::abs(slope)<1e-6)return {};
    const auto value=current_fraction+(target_lufs-measured_lufs)/slope;
    if(!std::isfinite(value)||std::abs(value)>1.0)return {};
    return value;
}

[[nodiscard]] inline std::optional<IsoIterativeRound> run_iso_iterative_round(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::vector<double> radii,
    const std::vector<std::size_t>& axes,const std::vector<int>& signs,
    const canonical::SeedPermissions& permissions,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double ceiling,std::size_t cap,
    const std::atomic<bool>* cancellation=nullptr,bool residual_priority=false,bool iso_headroom=false) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto n=inventory.bindings.size();
    if(stopped()||n<2U||n>8U||radii.size()!=n||signs.size()!=n||
       axes.size()<2U||axes.size()>n||cap!=axes.size()+2U||
       !std::is_sorted(axes.begin(),axes.end())||axes.back()>=n||
       std::adjacent_find(axes.begin(),axes.end())!=axes.end()||
       !std::all_of(requested.begin(),requested.end(),[](bool x){return x;})||
       !multi_secant_retained_p2_allowed(baseline,center,inventory,permissions,false))return {};
    for(std::size_t j=0;j<n;++j)
        if((signs[j]!=1&&signs[j]!=-1)||!std::isfinite(radii[j])||radii[j]<=0.0)return {};
    std::optional<std::size_t> gain;
    for(const auto j:axes){
        const auto& r=inventory.bindings[j].request;
        if(r.slot==c::Slot::input_gain&&r.field==m09_frozen::NativeField::gain_db){
            if(gain)return {};
            gain=j;
        }
    }
    if(!gain)return {};
    const auto context=c::qualification_context(owners,fixed,generation,amount,requested,ceiling);
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!context||!gate.valid_current)return {};
    const auto allowed=c::direct_endpoint_permissions(permissions,gate.corrective);
    const auto fixedCost=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,amount,gate.corrective);
    if(!fixedCost.valid_measured())return {};
    c::HostTrialBudget budget(cap);
    c::HostReceiptStore<c::NativeDraftQualification> receipts(cap);
    using Receipt=c::HostReceiptStore<c::NativeDraftQualification>::Receipt;
    IsoIterativeRound out;
    std::vector<m10_frozen::ExactCacheBytes> seen;
    const auto measure=[&](const c::CandidateDraft& draft,std::size_t axis,bool correction)->Receipt {
        if(stopped()||budget.issued()>=cap||
           !c::direct_endpoint_candidate_permitted(baseline,draft,allowed,gate.corrective)||
           std::find(seen.begin(),seen.end(),draft.candidate_identity)!=seen.end()||
           !budget.try_claim())return {};
        seen.push_back(draft.candidate_identity);
        const auto evidence=c::evaluate_host_native_trial(baseline,draft,owners,originals,fixed,spec,generation,
            amount,requested,ceiling,true,*context,cancellation);
        IsoIterativeTrial row;row.axis=axis;row.correction=correction;Receipt receipt;
        if(evidence){
            row.measured=evidence->target.valid_measured();
            row.lufs=evidence->integrated_lufs;
            row.domains=evidence->target.domain_loss;
            row.peak_pass=evidence->safety.peak.passes();
            row.protected_pass=evidence->safety.protected_k.is_admissible();
            row.stereo_pass=!evidence->safety.stereo_required||
                (evidence->safety.stereo&&evidence->safety.stereo->passes_hard_gate());
            row.tds=iso_tds_cost(fixedCost.domain_loss,evidence->target.domain_loss);
            if(evidence->admissible_diagnostic()){
                receipt=receipts.retain(*evidence);row.admitted=static_cast<bool>(receipt);
            }
            row.eligible=row.admitted&&row.tds&&out.target_lufs&&iso_level_within(row.lufs,*out.target_lufs);
        }
        out.trials.push_back(row);return receipt;
    };
    const auto finish=[&]{
        out.claims=budget.issued();out.receipts=receipts.size();
        if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}
    };
    const auto anchor=measure(center,n,false);
    if(!anchor||stopped()){finish();return out;}
    out.target_lufs=anchor->integrated_lufs;
    out.anchor_tds=iso_tds_cost(fixedCost.domain_loss,anchor->target.domain_loss);
    if(!out.target_lufs||!std::isfinite(*out.target_lufs)||!out.anchor_tds)return {};
    out.best_tds=out.anchor_tds;out.trials[0].eligible=true;
    if(iso_headroom){
        out.iso_gain_radius=iso_headroom_gain_radius(radii[*gain],anchor->full_m16_peak,ceiling);
        if(!out.iso_gain_radius)return {};
        radii[*gain]=*out.iso_gain_radius;
    }
    const c::EngineFinalProposal initial{{center,anchor->ticket},{center,anchor->ticket},inventory};
    if(!c::assess_host_final_proposal(initial,baseline,owners,fixed,*context,allowed,receipts))return {};
    std::vector<double> incumbent(n,0.0);
    auto bestDraft=center;Receipt bestReceipt=anchor;
    std::size_t bestIndex=0;
    const auto consider=[&](const c::CandidateDraft& draft,const Receipt& receipt,
                           const std::vector<double>& fractions)->bool {
        if(!receipt)return true;
        const c::EngineFinalProposal offer{{center,anchor->ticket},{draft,receipt->ticket},inventory};
        if(!c::assess_host_final_proposal(offer,baseline,owners,fixed,*context,allowed,receipts))return false;
        auto& row=out.trials.back();
        if(row.eligible&&*row.tds+1e-12<*out.best_tds){
            row.accepted=true;out.best_tds=row.tds;incumbent=fractions;
            bestDraft=draft;bestReceipt=receipt;bestIndex=out.trials.size()-1U;
        }
        return true;
    };
    // First estimate scalar gain sensitivity using one charged native probe.
    // No learning from a refused receipt, no multidimensional residual model.
    auto calibration=incumbent;calibration[*gain]=static_cast<double>(signs[*gain]);
    if(const auto draft=multi_secant_draft(baseline,center,inventory,radii,calibration)){
        const auto receipt=measure(*draft,*gain,false);
        if(receipt&&receipt->integrated_lufs&&std::isfinite(*receipt->integrated_lufs)){
            const auto slope=(*receipt->integrated_lufs-*out.target_lufs)/calibration[*gain];
            if(std::isfinite(slope)&&std::abs(slope)>=1e-6)out.gain_slope=slope;
        }
        if(!stopped()&&!consider(*draft,receipt,calibration))return {};
    }
    // Coordinate descent: one axis at a time around the measured incumbent,
    // a coarse pass and then a half-radius pass within the original box.
    // Every raw and corrected candidate shares the same total cap.
    for(const double step:{1.0,0.5}){
        auto pending=axes;
        pending.erase(std::remove(pending.begin(),pending.end(),*gain),pending.end());
        while(!pending.empty()){
            if(stopped()||budget.issued()>=cap)break;
            auto chosen=pending.begin();
            if(residual_priority){
                // Reuse canonical balanced attribution and IDIR routing,
                // but omit Loudness contributions from the scheduling key.
                // Recompute after each accepted native incumbent. Split a
                // residual across reachable slots, then their pending axes.
                const auto attr=balanced_residual_attribution(bestReceipt->residuals,
                    fixedCost,bestReceipt->target);
                if(!attr)return {};
                std::array<std::size_t,7> counts{};
                for(const auto j:pending){
                    const auto slot=c::slot_index(inventory.bindings[j].request.slot);
                    if(!slot)return {};
                    ++counts[*slot];
                }
                std::array<double,7> weights{};
                for(std::size_t i=0;i<attr->contributions.size();++i){
                    if(static_cast<std::size_t>(m07_frozen::kBindings[i].domain)>=3U)continue;
                    const auto routes=c::residual_routes(m07_frozen::kBindings[i].binding_id);
                    std::size_t available=0U;
                    for(std::size_t k=0;k<counts.size();++k)if(counts[k]&&routes[k])++available;
                    if(!available)continue;
                    for(std::size_t k=0;k<counts.size();++k)if(counts[k]&&routes[k])
                        weights[k]+=attr->contributions[i]/static_cast<double>(available);
                }
                const auto weight=[&](std::size_t j){
                    const auto slot=*c::slot_index(inventory.bindings[j].request.slot);
                    return weights[slot]/static_cast<double>(counts[slot]);
                };
                chosen=std::max_element(pending.begin(),pending.end(),
                    [&](auto a,auto b){return weight(a)<weight(b);});
            }
            const auto axis=*chosen;
            pending.erase(chosen);
            auto next=incumbent;next[axis]=step*static_cast<double>(signs[axis]);
            if(next[axis]==incumbent[axis])continue;
            const auto draft=multi_secant_draft(baseline,center,inventory,radii,next);
            if(!draft)continue;
            const auto receipt=measure(*draft,axis,false);
            if(stopped())break;
            if(!consider(*draft,receipt,next))return {};
            if(!receipt||!out.gain_slope||!receipt->integrated_lufs||
               iso_level_within(receipt->integrated_lufs,*out.target_lufs)||budget.issued()>=cap)continue;
            const auto corrected=iso_iterative_gain_fraction(next[*gain],*receipt->integrated_lufs,
                *out.target_lufs,*out.gain_slope);
            if(!corrected|| (signs[*gain]<0&&*corrected>0.0))continue;
            next[*gain]=*corrected;
            const auto paired=multi_secant_draft(baseline,center,inventory,radii,next);
            if(!paired)continue;
            const auto correctedReceipt=measure(*paired,axis,true);
            if(!stopped()&&!consider(*paired,correctedReceipt,next))return {};
        }
    }
    finish();
    if(budget.denied()||out.claims!=out.trials.size())return {};
    if(out.cancelled||!(*out.best_tds+1e-12<*out.anchor_tds))return out;
    out.selected=bestIndex;
    receipts.clear();++out.fresh_attempts;
    out.fresh=c::FreshNativeReplay::execute(baseline,bestDraft,*bestReceipt,owners,originals,fixed,spec,
        generation,amount,requested,ceiling,true,cancellation);
    if(out.fresh){
        out.fresh_lufs=out.fresh->evidence().integrated_lufs;
        out.fresh_domains=out.fresh->evidence().target.domain_loss;
        out.fresh_tds=iso_tds_cost(fixedCost.domain_loss,out.fresh->evidence().target.domain_loss);
        if(!iso_level_within(out.fresh_lufs,*out.target_lufs)||!out.fresh_tds||
           !(*out.fresh_tds+1e-12<*out.anchor_tds))out.fresh.reset();
    }
    if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}
    if(!out.verified()){out.fresh_lufs.reset();out.fresh_tds.reset();out.fresh_domains={};}
    return out;
}
} // namespace rgsml::app::l3_automatch::engine_v3
