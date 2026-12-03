#pragma once
#include "l3_canonical_draft_delta.hpp"
#include "l3_canonical_seed_permissions.hpp"
#include "l3_canonical_ordinary_additions.hpp"

namespace rgsml::app::l3_automatch::canonical {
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
            const auto slot=slot_for_type(add.type);
            if(!slot)return false;
            const auto index=*slot_index(*slot);
            if(!permissions.allow_activation[index]||!permissions.allow_payload_change[index])return false;
        }
        return true;
    }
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
