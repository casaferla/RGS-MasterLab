#pragma once
#include "l3_canonical_delta_permissions.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include <algorithm>
namespace rgsml::app::l3_automatch::canonical {
// A composition hypothesis, not a combination of measured scores.
// Both exact drafts must share the same baseline; overlapping slots
// (including tonal and SIDE PEQ) are refused. Render afresh.
[[nodiscard]] inline std::optional<CandidateDraft> merge_disjoint_seed_drafts(
    const Baseline& baseline,const CandidateDraft& a,const CandidateDraft& b,
    const SeedPermissions& permissions) {
    if(!delta_permitted(baseline,a,permissions)||!delta_permitted(baseline,b,permissions))return {};
    const auto left=draft_delta(baseline,a),right=draft_delta(baseline,b);
    if(!left||!right)return {};
    std::array<bool,7> used{};
    std::vector<SlotDelta> merged;
    for(const auto* source:{&*left,&*right}) {
        for(const auto& item:*source) {
            const auto i=slot_index(item.slot);
            if(!i||used[*i])return {};
            used[*i]=true;merged.push_back(item);
        }
    }
    std::sort(merged.begin(),merged.end(),[](const auto& x,const auto& y){
        return static_cast<unsigned>(x.slot)<static_cast<unsigned>(y.slot);
    });
    auto result=reconstruct_delta(baseline,merged);
    if(!result||!delta_permitted(baseline,*result,permissions)||
       result->candidate_identity==a.candidate_identity||result->candidate_identity==b.candidate_identity)return {};
    return result;
}
// V2-only alternative: transplant a measured pure stereo PEQ payload
// into the current multidomain parent. On an already-active mixed PEQ,
// preserve SIDE bands and replace only the STEREO routing payload.
// Never erase unrelated edits or acquire new module identities.
// This is a new render hypothesis, not a combination of receipts.
[[nodiscard]] inline std::optional<CandidateDraft> merge_v2_tonal_transplant(
    const Baseline& baseline,const CandidateDraft& parent,const CandidateDraft& donor,
    const SeedPermissions& permissions,const std::array<bool,4>& requested) {
    if(!requested[0]||!direct_endpoint_candidate_permitted(baseline,parent,permissions,requested)||
       !direct_endpoint_candidate_permitted(baseline,donor,permissions,requested))return {};
    const auto left=draft_delta(baseline,parent),right=draft_delta(baseline,donor);
    if(!left||!right||right->empty()||right->size()>2U)return {};
    const std::array<bool,4> tonal{true,false,false,false};
    // A predictive M19-compensated donor can supply its PEQ component,
    // but its input gain must never replace or compound the parent's gain.
    // The donor's measured score is only a scheduling hint for a new render.
    const auto donor_peq=std::find_if(right->begin(),right->end(),[](const auto& item){return item.slot==Slot::peq;});
    if(donor_peq==right->end())return {};
    const auto& eq=*donor_peq;
    if(right->size()==2U){
        if(!requested[3]||std::count_if(right->begin(),right->end(),[](const auto& item){
            return item.slot==Slot::input_gain&&!item.prior_bypass&&!item.next_bypass;
        })!=1)return {};
    }
    const auto donor_tonal=reconstruct_delta(baseline,std::span<const SlotDelta>{&eq,1U});
    if(!donor_tonal||!direct_endpoint_candidate_permitted(baseline,*donor_tonal,permissions,tonal))return {};
    auto changes=*left;
    auto existing=std::find_if(changes.begin(),changes.end(),[&](const auto& item){return item.slot==Slot::peq;});
    if(existing!=changes.end()){
        if(existing->instance!=eq.instance)return {};
        const auto pure=reconstruct_delta(baseline,std::span<const SlotDelta>{&*existing,1U});
        if(!pure)return {};
        if(direct_endpoint_candidate_permitted(baseline,*pure,permissions,tonal)){
            *existing=eq;
        }else{
            // Preserve the parent's SIDE payload, including appended bands.
            // Only already-active PEQ instances are eligible for this mixed
            // routing operation; never acquire authority through activation.
            if(!requested[2]||existing->prior_bypass||existing->next_bypass||
               eq.prior_bypass||eq.next_bypass)return {};
            const auto* fixed=std::get_if<dsp::ParametricEqParameters>(&existing->before);
            const auto* parent_eq=std::get_if<dsp::ParametricEqParameters>(&existing->after);
            const auto* donor_eq=std::get_if<dsp::ParametricEqParameters>(&eq.after);
            if(!fixed||!parent_eq||!donor_eq||
               existing->before!=eq.before||
               parent_eq->bands().size()<fixed->bands().size()||
               donor_eq->bands().size()<fixed->bands().size())return {};
            std::vector<dsp::EqBandParameters> bands;
            for(std::size_t i=0;i<fixed->bands().size();++i){
                const auto routing=fixed->bands()[i].routing();
                bands.push_back(routing==dsp::EqRouting::STEREO?
                    donor_eq->bands()[i]:parent_eq->bands()[i]);
            }
            for(std::size_t i=fixed->bands().size();i<parent_eq->bands().size();++i)
                if(parent_eq->bands()[i].routing()==dsp::EqRouting::SIDE)
                    bands.push_back(parent_eq->bands()[i]);
            for(std::size_t i=fixed->bands().size();i<donor_eq->bands().size();++i)
                if(donor_eq->bands()[i].routing()==dsp::EqRouting::STEREO)
                    bands.push_back(donor_eq->bands()[i]);
            const auto payload=dsp::ParametricEqParameters::create(std::move(bands));
            if(!payload)return {};
            existing->after=*payload.value();
        }
    }else changes.push_back(eq);
    const auto merged=reconstruct_delta(baseline,changes);
    if(!merged||!direct_endpoint_candidate_permitted(baseline,*merged,permissions,requested)||
       merged->candidate_identity==parent.candidate_identity||
       merged->candidate_identity==donor.candidate_identity)return {};
    return merged;
}
// Recover the historical SIDE PEQ + Stereo Imager combination without
// replacing a measured incumbent's Tonal PEQ, gain or terminal limiter.
// Only an independently admissible stereo-only donor component is used.
[[nodiscard]] inline std::optional<CandidateDraft> merge_v2_stereo_transplant(
    const Baseline& baseline,const CandidateDraft& parent,const CandidateDraft& donor,
    const SeedPermissions& permissions,const std::array<bool,4>& requested) {
    if(!requested[2]||!direct_endpoint_candidate_permitted(baseline,parent,permissions,requested)||
       !direct_endpoint_candidate_permitted(baseline,donor,permissions,requested))return {};
    const auto left=draft_delta(baseline,parent),right=draft_delta(baseline,donor);
    if(!left||!right||right->empty())return {};
    const std::array<bool,4> stereo{false,false,true,false};
    std::vector<SlotDelta> stereo_edits;
    for(const auto& item:*right){
        if(item.slot==Slot::peq||item.slot==Slot::stereo)stereo_edits.push_back(item);
        else if(item.slot!=Slot::input_gain||!requested[3]||item.prior_bypass||item.next_bypass)return {};
    }
    if(stereo_edits.empty())return {};
    const auto component=reconstruct_delta(baseline,stereo_edits);
    if(!component||!direct_endpoint_candidate_permitted(baseline,*component,permissions,stereo))return {};
    auto changes=*left;
    for(const auto& edit:stereo_edits){
        auto existing=std::find_if(changes.begin(),changes.end(),[&](const auto& item){return item.slot==edit.slot;});
        if(existing==changes.end()){changes.push_back(edit);continue;}
        if(existing->instance!=edit.instance)return {};
        if(edit.slot==Slot::stereo){*existing=edit;continue;}
        const auto pure=reconstruct_delta(baseline,std::span<const SlotDelta>{&*existing,1U});
        if(!pure)return {};
        if(direct_endpoint_candidate_permitted(baseline,*pure,permissions,stereo)){*existing=edit;continue;}
        if(!requested[0]||existing->prior_bypass||existing->next_bypass||edit.prior_bypass||edit.next_bypass)return {};
        const auto* fixed=std::get_if<dsp::ParametricEqParameters>(&existing->before);
        const auto* incumbent=std::get_if<dsp::ParametricEqParameters>(&existing->after);
        const auto* source=std::get_if<dsp::ParametricEqParameters>(&edit.after);
        if(!fixed||!incumbent||!source||existing->before!=edit.before||
           incumbent->bands().size()<fixed->bands().size()||source->bands().size()<fixed->bands().size())return {};
        std::vector<dsp::EqBandParameters> bands;
        for(std::size_t i=0;i<fixed->bands().size();++i)
            bands.push_back(fixed->bands()[i].routing()==dsp::EqRouting::SIDE?source->bands()[i]:incumbent->bands()[i]);
        for(std::size_t i=fixed->bands().size();i<incumbent->bands().size();++i)
            if(incumbent->bands()[i].routing()==dsp::EqRouting::STEREO)bands.push_back(incumbent->bands()[i]);
        for(std::size_t i=fixed->bands().size();i<source->bands().size();++i)
            if(source->bands()[i].routing()==dsp::EqRouting::SIDE)bands.push_back(source->bands()[i]);
        const auto payload=dsp::ParametricEqParameters::create(std::move(bands));
        if(!payload)return {};
        existing->after=*payload.value();
    }
    const auto merged=reconstruct_delta(baseline,changes);
    if(!merged||!direct_endpoint_candidate_permitted(baseline,*merged,permissions,requested)||
       merged->candidate_identity==parent.candidate_identity||merged->candidate_identity==donor.candidate_identity)return {};
    return merged;
}
// Compose independently nominated Tonal and Stereo donor components
// on the SAME retained parent. Never sum their observed scores. Exact
// typed transplants preserve the parent's Gain, Dynamics and P2 edits.
[[nodiscard]] inline std::optional<CandidateDraft> merge_v2_spectral_coexistence(
    const Baseline& baseline,const CandidateDraft& parent,const CandidateDraft& tonal_donor,
    const CandidateDraft& stereo_donor,const SeedPermissions& permissions,
    const std::array<bool,4>& requested) {
    if(!requested[0]||!requested[2]||
       tonal_donor.candidate_identity==stereo_donor.candidate_identity||
       parent.candidate_identity==tonal_donor.candidate_identity||
       parent.candidate_identity==stereo_donor.candidate_identity)return {};
    const auto tonal=merge_v2_tonal_transplant(baseline,parent,tonal_donor,permissions,requested);
    if(!tonal)return {};
    const auto combined=merge_v2_stereo_transplant(baseline,*tonal,stereo_donor,permissions,requested);
    if(!combined||combined->candidate_identity==parent.candidate_identity||
       combined->candidate_identity==tonal_donor.candidate_identity||
       combined->candidate_identity==stereo_donor.candidate_identity)return {};
    return combined;
}
} // namespace rgsml::app::l3_automatch::canonical
