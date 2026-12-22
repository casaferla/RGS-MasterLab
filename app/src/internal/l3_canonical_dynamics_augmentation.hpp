#pragma once
#include "l3_canonical_delta_permissions.hpp"
#include <algorithm>

namespace rgsml::app::l3_automatch::canonical {
// A fresh research hypothesis, never an inheritance of the donor's
// measured result. Copy exactly one missing dynamics slot; retain every
// other parent parameter and bypass. No active user DSP is overwritten.
[[nodiscard]] inline std::optional<CandidateDraft> augment_missing_dynamics_role(
    const Baseline& baseline,const CandidateDraft& parent,const CandidateDraft& donor,
    Slot slot,const SeedPermissions& permissions) {
    if(slot!=Slot::dynamic_eq&&slot!=Slot::compressor&&slot!=Slot::transient)return {};
    if(!delta_permitted(baseline,parent,permissions)||!delta_permitted(baseline,donor,permissions))return {};
    const auto index=slot_index(slot);
    if(!index||*index>=parent.bindings.size()||
       parent.chain.instances()[*index].active()||
       baseline.chain.instances()[*index].active()||
       !donor.chain.instances()[*index].active())return {};
    const auto left=draft_delta(baseline,parent),right=draft_delta(baseline,donor);
    if(!left||!right)return {};
    const auto addition=std::find_if(right->begin(),right->end(),[&](const auto& item){return item.slot==slot;});
    if(addition==right->end()||addition->next_bypass||
       std::any_of(left->begin(),left->end(),[&](const auto& item){return item.slot==slot;}))return {};
    auto changes=*left;
    changes.push_back(*addition);
    std::sort(changes.begin(),changes.end(),[](const auto& a,const auto& b){
        return static_cast<unsigned>(a.slot)<static_cast<unsigned>(b.slot);
    });
    auto result=reconstruct_delta(baseline,changes);
    if(!result||!delta_permitted(baseline,*result,permissions)||
       result->candidate_identity==parent.candidate_identity||
       result->candidate_identity==donor.candidate_identity)return {};
    return result;
}
} // namespace rgsml::app::l3_automatch::canonical
