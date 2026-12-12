#pragma once
#include "l3_canonical_draft_delta.hpp"
#include "l3_canonical_seed_permissions.hpp"
#include "l3_canonical_ordinary_additions.hpp"
#include "l3_canonical_seed_protected_ids.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Private exact-identity validation for same-size expanded drafts. No
// publication authority: later native job, review and typed Apply seams
// must independently qualify the same graph.
[[nodiscard]] inline bool instance_delta_permitted(const Baseline& baseline,
    const CandidateDraft& candidate,const SeedPermissions& permissions) {
    if(!baseline.registry||candidate.registry!=baseline.registry||
       candidate.baseline_identity!=baseline.graph_identity||
       !baseline.matches(baseline.chain,baseline.bindings))return false;
    const auto before=baseline.chain.instances(),after=candidate.chain.instances();
    if(before.size()!=after.size()||baseline.bindings.size()!=before.size()||
       candidate.bindings.size()!=after.size())return false;
    std::vector<SlotEdit> edits;
    std::optional<std::vector<core::Uuid>> used;
    for(std::size_t i=0;i<before.size();++i){
        auto expected=before[i];
        expected.set_user_bypass(after[i].user_bypass());
        if(expected!=after[i]||!binding_matches_instance(after[i],candidate.bindings[i]))return false;
        const bool payload_changed=baseline.bindings[i]!=candidate.bindings[i];
        const bool bypass_changed=before[i].user_bypass()!=after[i].user_bypass();
        if(!payload_changed&&!bypass_changed)continue;
        const auto role=ordinary_edit_slot(after[i].module_type_id());
        if(after[i].module_type_id()==multiband_eq_type){
            const bool neutral=baseline.native_mbeq==before[i].instance_id()&&
                valid_native_mbeq_neutral_delta(baseline.bindings[i].parameters,candidate.bindings[i].parameters,
                    before[i].user_bypass(),after[i].user_bypass());
            if(neutral){
                if(!permissions.allow_existing_activation)return false;
            }else if(baseline.native_mbeq==before[i].instance_id()||!permissions.allow_existing_band_addition||
               !valid_mbeq_append_delta(baseline.bindings[i].parameters,candidate.bindings[i].parameters,
                   before[i].user_bypass(),after[i].user_bypass()))return false;
            if(!used)used=seed_protected_ids(baseline,{});
            if(!used)return false;
            const auto& prior=std::get<dsp::MultiBandEqParameters>(baseline.bindings[i].parameters);
            const auto& next=std::get<dsp::MultiBandEqParameters>(candidate.bindings[i].parameters);
            for(std::size_t k=prior.bands().size();k<next.bands().size();++k){
                const auto id=next.bands()[k].band_id();
                if(std::find(used->begin(),used->end(),id)!=used->end())return false;
                used->push_back(id);
            }
        }
        if(!role||after[i].user_bypass())return false;
        const auto k=*slot_index(*role);
        if((payload_changed&&!permissions.allow_payload_change[k])||
           (bypass_changed&&!permissions.allow_activation[k]))return false;
        edits.push_back({*role,after[i].instance_id(),candidate.bindings[i].parameters,after[i].user_bypass()});
    }
    const auto rebuilt=draft_by_instance(baseline,edits);
    if(!rebuilt||rebuilt->candidate_identity!=candidate.candidate_identity||
       rebuilt->chain.context()!=candidate.chain.context()||
       rebuilt->chain.revision()!=candidate.chain.revision())return false;
    const auto exact=m10_frozen::exact_native_graph_content(candidate.chain,candidate.bindings,*baseline.registry);
    return exact&&*exact==rebuilt->candidate_identity;
}
// Same explicit family permissions for every streaming DSP. The graph
// still preserves existing nodes and enforces registry placement rules.
[[nodiscard]] inline bool delta_permitted(const Baseline& baseline,const CandidateDraft& candidate,
    const SeedPermissions& permissions) {
    if(candidate.chain.instances().size()>baseline.chain.instances().size()){
        if(!permissions.allow_ordinary_additions||candidate.registry!=baseline.registry||
           candidate.baseline_identity!=baseline.graph_identity||!baseline.matches(baseline.chain,baseline.bindings))return false;
        const auto adds=reconstruct_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,
            candidate.chain,candidate.bindings);
        const auto identity=m10_frozen::exact_native_graph_content(candidate.chain,candidate.bindings,*baseline.registry);
        if(!adds||!identity||*identity!=candidate.candidate_identity)return false;
        for(const auto& add:*adds){
            // MBEQ is an optional additional tonal processor, not a new
            // primary slot. Its authority derives from the existing EQ family.
            const auto slot=add.type==multiband_eq_type
                ?std::optional<Slot>{Slot::peq}:slot_for_type(add.type);
            if(!slot)return false;
            const auto index=*slot_index(*slot);
            if(!permissions.allow_activation[index]||!permissions.allow_payload_change[index])return false;
        }
        return true;
    }
    if(!inspect(baseline.chain,baseline.bindings).usable())
        return permissions.allow_ordinary_additions&&instance_delta_permitted(baseline,candidate,permissions);
    const auto changes=draft_delta(baseline,candidate);
    if(!changes)return false;
    for(const auto& item:*changes) {
        if(item.next_bypass||!seed_edit_allowed(baseline,item.slot,item.after,item.next_bypass,permissions))return false;
    }
    return true;
}
// Historical fixed-topology control policy, retained only for old
// non-additive qualification runs. New ordinary recovery admits all
// seven streaming DSP families under the same explicit permissions.
[[nodiscard]] inline bool protected_product_p2_permissions(const Inventory& inventory,
    const SeedPermissions& permissions) noexcept {
    return inventory.usable()&&(!inventory.has_p2()||
        (!permissions.allow_payload_change[6]&&!permissions.allow_activation[6]));
}
[[nodiscard]] inline bool protected_product_p2_unchanged(const Baseline& before,
    const CandidateDraft& after) noexcept {
    const auto original=inspect(before.chain,before.bindings);
    if(after.chain.instances().size()>before.chain.instances().size()){
        if(!before.inventory.usable()||before.registry!=after.registry||
           !before.matches(before.chain,before.bindings)||
           after.baseline_identity!=before.graph_identity)return false;
        const auto adds=reconstruct_ordinary_additions(before.registry,before.chain,before.bindings,
            after.chain,after.bindings);
        return adds&&std::none_of(adds->begin(),adds->end(),[](const auto& add){
            return slot_for_type(add.type)==Slot::p2;
        });
    }
    const auto proposed=inspect(after.chain,after.bindings);
    if(before.registry!=after.registry||!original.usable()||!proposed.usable()||
       original.has_p2()!=proposed.has_p2())return false;
    if(!original.has_p2())return true;
    const auto i=*original.positions[6],k=*proposed.positions[6];
    return before.chain.instances()[i]==after.chain.instances()[k]&&
        before.bindings[i]==after.bindings[k];
}
// The current ordinary additive Product policy uses the same exact delta
// and per-family permissions for P2 as for all other streaming DSPs.
// Older fixed-topology control experiments keep their original P2 guard.
[[nodiscard]] inline bool product_permissions_admitted(const Inventory& inventory,
    const SeedPermissions& permissions) noexcept {
    return inventory.usable()&&(permissions.allow_ordinary_additions||
        protected_product_p2_permissions(inventory,permissions));
}
[[nodiscard]] inline bool product_delta_permitted(const Baseline& before,
    const CandidateDraft& after,const SeedPermissions& permissions) {
    return product_permissions_admitted(before.inventory,permissions)&&
        delta_permitted(before,after,permissions)&&
        (permissions.allow_ordinary_additions||protected_product_p2_unchanged(before,after));
}
} // namespace rgsml::app::l3_automatch::canonical
