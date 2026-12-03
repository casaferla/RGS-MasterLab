#pragma once
#include "l3_canonical_delta_permissions.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Independent publication-boundary check for direct Joint / Sequential.
// The selected solver cannot acquire another family's edit authority by
// creating a valid graph, nor edit an unrelated EQ band of a shared family.
// This is topology and payload authority, not a numerical quality policy.
[[nodiscard]] inline bool direct_endpoint_peq_routing_permitted(
    dsp::EqRouting routing,const std::array<bool,4>& domains) noexcept {
    return (routing==dsp::EqRouting::STEREO&&domains[0])||
           (routing==dsp::EqRouting::SIDE&&domains[2]);
}

[[nodiscard]] inline bool direct_endpoint_candidate_permitted(
    const Baseline& baseline,const CandidateDraft& candidate,const SeedPermissions& permissions,
    const std::array<bool,4>& corrective) {
    if(!std::any_of(corrective.begin(),corrective.end(),[](bool selected){return selected;})||
       !product_delta_permitted(baseline,candidate,direct_endpoint_permissions(permissions,corrective)))
        return false;
    if(candidate.chain.instances().size()>baseline.chain.instances().size()){
        const auto adds=reconstruct_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,
            candidate.chain,candidate.bindings);
        if(!adds)return false;
        for(const auto& add:*adds){
            if(slot_for_type(add.type)!=Slot::peq)continue;
            const auto* eq=std::get_if<dsp::ParametricEqParameters>(&add.parameters);
            if(!eq)return false;
            for(const auto& band:eq->bands())
                if(!direct_endpoint_peq_routing_permitted(band.routing(),corrective))return false;
        }
        return true;
    }
    const auto changes=draft_delta(baseline,candidate);
    if(!changes)return false;
    for(const auto& change:*changes){
        // Current direct existing-instance path edits active processors
        // only. Additional processors use the separate explicit add seam.
        if(change.prior_bypass||change.next_bypass)return false;
        if(change.slot==Slot::peq){
            const auto* before=std::get_if<dsp::ParametricEqParameters>(&change.before);
            const auto* after=std::get_if<dsp::ParametricEqParameters>(&change.after);
            if(!before||!after||before->bands().size()!=after->bands().size())return false;
            for(std::size_t k=0;k<before->bands().size();++k){
                const auto& a=before->bands()[k];
                const auto& b=after->bands()[k];
                if(a==b)continue;
                if(a.band_id()!=b.band_id()||a.routing()!=b.routing()||
                   !a.enabled()||!b.enabled()||
                   !direct_endpoint_peq_routing_permitted(a.routing(),corrective))return false;
            }
        }
        if(change.slot==Slot::p2){
            const auto* before=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&change.before);
            const auto* after=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&change.after);
            if(!before||!after||before->ceiling_db_tp()!=after->ceiling_db_tp()||
               before->margin_percent()!=after->margin_percent())return false;
        }
    }
    return true;
}
} // namespace rgsml::app::l3_automatch::canonical
