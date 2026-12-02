#pragma once
#include "l3_canonical_draft_delta.hpp"
#include "l3_canonical_seed_permissions.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Experiment keeps the seed rule: no implicit disabling of a user's
// active module, no P2 insertion or deletion.
[[nodiscard]] inline bool delta_permitted(const Baseline& baseline,const CandidateDraft& candidate,
    const SeedPermissions& permissions) {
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
    const auto proposed=inspect(after.chain,after.bindings);
    if(before.registry!=after.registry||!original.usable()||!proposed.usable()||
       original.has_p2()!=proposed.has_p2())return false;
    if(!original.has_p2())return true;
    const auto i=*original.positions[6],k=*proposed.positions[6];
    return before.chain.instances()[i]==after.chain.instances()[k]&&
        before.bindings[i]==after.bindings[k];
}
} // namespace rgsml::app::l3_automatch::canonical
