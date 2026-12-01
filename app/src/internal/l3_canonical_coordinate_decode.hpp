#pragma once
#include "l3_canonical_coordinate_inventory.hpp"
#include "l3_canonical_coordinate_payload.hpp"
namespace rgsml::app::l3_automatch::canonical {
// All values are relative to the same immutable center. Keep every
// other payload, ID and bypass bit. No ranking or owner authority.
[[nodiscard]] inline std::optional<CandidateDraft> decode_coordinates(
    const Baseline& baseline,const CandidateDraft& center,
    const CoordinateInventory& inventory,std::span<const double> u) {
    if(inventory.center_identity!=center.candidate_identity||
       inventory.bindings.size()!=u.size()||u.empty()||
       u.size()>m10_frozen::kMaxActiveCoordinates||
       !exact_draft_current(baseline,center,baseline.chain,baseline.bindings))return {};
    std::array<std::vector<m09_frozen::NativePhysicalField>,7> fields;
    for(std::size_t j=0;j<u.size();++j){
        const auto& c=inventory.bindings[j];
        const auto actual=bind_coordinate(center,c.request,inventory.sample_rate);
        if(!actual||actual->initial_u!=c.initial_u||actual->initial_physical!=c.initial_physical||
           actual->reference_u!=c.reference_u||actual->weight!=c.weight||
           actual->transform.kind()!=c.transform.kind()||
           actual->transform.lower()!=c.transform.lower()||actual->transform.upper()!=c.transform.upper())return {};
        for(std::size_t i=0;i<j;++i)
            if(same_coordinate(c.request,inventory.bindings[i].request))return {};
        const auto k=slot_index(c.request.slot);
        if(!k)return {};
        const auto value=u[j]==c.initial_u?std::optional<double>{c.initial_physical}:
            c.transform.from_normalized(u[j]);
        if(!value)return {};
        if(*value!=c.initial_physical)fields[*k].push_back({c.request.field,c.request.band,*value});
    }
    std::vector<SlotEdit> edits;
    const auto inventory_now=inspect(center.chain,center.bindings);
    if(!inventory_now.usable())return {};
    for(std::size_t i=0;i<fields.size();++i){
        if(!inventory_now.positions[i]) {
            if(!fields[i].empty())return {};
            continue;
        }
        const auto& node=center.chain.instances()[i];
        auto payload=center.bindings[i].parameters;
        if(!fields[i].empty()){
            auto proposed=apply_canonical_physical_fields(payload,fields[i]);
            if(!proposed)return {};
            payload=std::move(*proposed);
        }
        if(payload!=baseline.bindings[i].parameters||node.user_bypass()!=baseline.chain.instances()[i].user_bypass())
            edits.push_back({static_cast<Slot>(i),node.instance_id(),std::move(payload),node.user_bypass()});
    }
    if(edits.empty())return {}; // identical baseline is a separate fixed path
    return draft(baseline,edits);
}
} // namespace rgsml::app::l3_automatch::canonical
