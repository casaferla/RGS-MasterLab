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
       !exact_coordinate_draft_current(baseline,center))return {};
    std::vector<std::vector<m09_frozen::NativePhysicalField>> fields(center.bindings.size());
    for(std::size_t j=0;j<u.size();++j){
        const auto& c=inventory.bindings[j];
        // Recheck the additions-only boundary even for a caller-built
        // inventory and a no-op value. Never authorize coordinates on
        // the retained Fixed graph under the additive branch.
        if(center.chain.instances().size()>baseline.chain.instances().size()&&
           std::any_of(baseline.bindings.begin(),baseline.bindings.end(),[&](const auto& binding){
               return binding.instance_id==c.request.instance;
           }))return {};
        const auto actual=bind_coordinate(center,c.request,inventory.sample_rate);
        if(!actual||actual->initial_u!=c.initial_u||actual->initial_physical!=c.initial_physical||
           actual->reference_u!=c.reference_u||actual->weight!=c.weight||
           actual->transform.kind()!=c.transform.kind()||
           actual->transform.lower()!=c.transform.lower()||actual->transform.upper()!=c.transform.upper())return {};
        for(std::size_t i=0;i<j;++i)
            if(same_coordinate(c.request,inventory.bindings[i].request))return {};
        const auto k=coordinate_instance_position(center,c.request);
        if(!k)return {};
        const auto value=u[j]==c.initial_u?std::optional<double>{c.initial_physical}:
            c.transform.from_normalized(u[j]);
        if(!value)return {};
        if(*value!=c.initial_physical)fields[*k].push_back({c.request.field,c.request.band,*value});
    }
    if(center.chain.instances().size()>baseline.chain.instances().size()) {
        auto adds=reconstruct_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,
            center.chain,center.bindings);
        if(!adds)return {};
        for(std::size_t i=0;i<fields.size();++i) {
            if(fields[i].empty())continue;
            const auto instance=center.bindings[i].instance_id;
            const auto add=std::find_if(adds->begin(),adds->end(),[&](const auto& item){
                return item.instance==instance;
            });
            if(add==adds->end())return {};
            auto payload=apply_canonical_physical_fields(add->parameters,fields[i]);
            if(!payload)return {};
            add->parameters=std::move(*payload);
        }
        auto staged=stage_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,*adds);
        if(!staged)return {};
        return CandidateDraft{staged->registry,std::move(staged->chain),std::move(staged->bindings),
            std::move(staged->before_identity),std::move(staged->after_identity)};
    }
    std::vector<SlotEdit> edits;
    for(std::size_t i=0;i<fields.size();++i){
        const auto& node=center.chain.instances()[i];
        const auto slot=slot_for_type(node.module_type_id());
        if(!slot){
            // Preserve a previously installed MBEQ in every other
            // same-size refinement; never silently grant edit authority.
            if(node.module_type_id()==multiband_eq_type&&fields[i].empty()&&
               center.bindings[i]==baseline.bindings[i]&&node==baseline.chain.instances()[i])continue;
            return {};
        }
        auto payload=center.bindings[i].parameters;
        if(!fields[i].empty()){
            auto proposed=apply_canonical_physical_fields(payload,fields[i]);
            if(!proposed)return {};
            payload=std::move(*proposed);
        }
        if(payload!=baseline.bindings[i].parameters||node.user_bypass()!=baseline.chain.instances()[i].user_bypass())
            edits.push_back({*slot,node.instance_id(),std::move(payload),node.user_bypass()});
    }
    if(edits.empty())return {}; // identical baseline is a separate fixed path
    return inspect(baseline.chain,baseline.bindings).usable()?draft(baseline,edits):draft_by_instance(baseline,edits);
}
} // namespace rgsml::app::l3_automatch::canonical
