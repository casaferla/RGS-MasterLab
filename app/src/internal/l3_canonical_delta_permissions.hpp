#pragma once
#include "l3_canonical_draft_delta.hpp"
#include "l3_canonical_seed_permissions.hpp"
#include "l3_canonical_ordinary_additions.hpp"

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
    for(std::size_t i=0;i<before.size();++i){
        auto expected=before[i];
        expected.set_user_bypass(after[i].user_bypass());
        if(expected!=after[i]||!binding_matches_instance(after[i],candidate.bindings[i]))return false;
        const bool payload_changed=baseline.bindings[i]!=candidate.bindings[i];
        const bool bypass_changed=before[i].user_bypass()!=after[i].user_bypass();
        if(!payload_changed&&!bypass_changed)continue;
        const auto role=slot_for_type(after[i].module_type_id());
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
// Product topology policy: original slots (including optional P2) do
// not consume the additional ordinary processor allowance. Bypassed
// additions still occupy space. Existing oversized archives remain valid;
// no new additional processor may grow them further.
inline constexpr std::size_t kMaxAdditionalOrdinaryProcessors=8U;
[[nodiscard]] inline bool ordinary_additions_within_product_limit(
    const Baseline& baseline,std::span<const OrdinaryAddition> adds) noexcept {
    const auto primary=std::count_if(baseline.inventory.positions.begin(),
        baseline.inventory.positions.end(),[](const auto& p){return p.has_value();});
    const auto count=baseline.chain.instances().size();
    if(!baseline.inventory.usable()||count<static_cast<std::size_t>(primary))return false;
    const auto prior=count-static_cast<std::size_t>(primary);
    const auto new_count=static_cast<std::size_t>(std::count_if(adds.begin(),adds.end(),
        [](const auto& add){return slot_for_type(add.type)!=Slot::p2;}));
    return new_count==0U||(prior<=kMaxAdditionalOrdinaryProcessors&&
        new_count<=kMaxAdditionalOrdinaryProcessors-prior);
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
        if(!adds||!identity||*identity!=candidate.candidate_identity||
           !ordinary_additions_within_product_limit(baseline,*adds))return false;
        for(const auto& add:*adds){
            const auto slot=slot_for_type(add.type);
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
