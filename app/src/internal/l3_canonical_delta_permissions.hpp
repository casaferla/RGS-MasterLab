#pragma once
#include "l3_canonical_draft_delta.hpp"
#include "l3_canonical_seed_permissions.hpp"
#include "l3_canonical_ordinary_additions.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Experiment keeps the seed rule: no implicit disabling of a user's
// active module, no P2 insertion or deletion.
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
            if(!slot||*slot==Slot::p2)return false; // user terminal policy remains independent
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
// Ordinary Product does not yet grant the solver authority over an
// installed user terminal. Keep this independent from general research
// permissions: even a forged review with a modified permission array
// may not replace, insert, remove or change the protected terminal.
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
} // namespace rgsml::app::l3_automatch::canonical
