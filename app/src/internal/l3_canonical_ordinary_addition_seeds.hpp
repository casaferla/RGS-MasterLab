#pragma once
#include "l3_canonical_existing_instance_seeds.hpp"
#include "l3_canonical_domain_schedule.hpp"
#include "l3_canonical_seed_protected_ids.hpp"
#include "l3_m09_native_owner_allocations.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Build ordinary additions directly from the same measured M09 role
// bank. A single graph preserves all previous processors and executes
// the new correction before the existing terminal, exactly as proposed.
// No legacy optimization, synthetic correction score or REF_LINKED node.
[[nodiscard]] inline std::optional<CandidateDraft> ordinary_addition_family_seed(
    const Baseline& baseline,const m09_frozen::NativeFamilySeedBank& bank,
    const SeedRequest& request,const SeedPermissions& permissions,
    m09_frozen::NativeOwnerAllocations& allocations,
    std::span<const core::Uuid> project_ids) {
    if(!permissions.allow_ordinary_additions||allocations.failed()||!baseline.inventory.usable()||
       !baseline.matches(baseline.chain,baseline.bindings)||
       request.gain_destination!=GainDestination::input_gain||request.gain_fraction!=1.0)return {};
    const auto roles=m09_frozen::ordered_abstract_roles(request.family);
    if(roles.empty())return {};
    const auto protected_ids=seed_protected_ids(baseline,project_ids);
    if(!protected_ids)return {};
    const auto nodes=baseline.chain.instances();
    const auto terminal=baseline.inventory.has_p2();
    const auto gap=nodes.size()-(terminal?1U:0U);
    std::vector<OrdinaryAddition> additions;
    for(const auto role:roles) {
        const auto slot=canonical_slot_for_role(role);
        if(!slot)return {};
        const auto k=*slot_index(*slot);
        if(!permissions.allow_payload_change[k]||!permissions.allow_activation[k]||
           (*slot==Slot::p2&&terminal))return {};
        const auto payload=m09_frozen::native_family_role_payload(bank,request.family,role);
        if(!payload)return {};
        // Reuse a role identity across alternatives in this operation.
        // Otherwise identical DSP payloads could consume separate trials
        // merely because they received different persistence UUIDs.
        const auto allocation=allocations.role(role);
        if(!allocation)return {};
        additions.push_back({gap,allocation->instance,std::string(slot_types[k]),*payload});
    }
    const auto staged=stage_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,
        additions,*protected_ids);
    if(!staged)return {};
    CandidateDraft candidate{staged->registry,staged->chain,staged->bindings,
        staged->before_identity,staged->after_identity};
    if(!product_delta_permitted(baseline,candidate,permissions))return {};
    return candidate;
}

// Reuse the read-only, domain-scoped strength inventory for new nodes.
// Original Fixed IDs may not enter the additive coordinate vector.
[[nodiscard]] inline std::optional<CoordinateInventory> ordinary_addition_inventory(
    const Baseline& baseline,const CandidateDraft& candidate,std::int64_t sample_rate,
    const SeedPermissions& permissions,const std::array<bool,4>& requested,
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy={}) {
    if(candidate.chain.instances().size()<=baseline.chain.instances().size()||
       !product_delta_permitted(baseline,candidate,direct_endpoint_permissions(permissions,requested)))return {};
    const auto additions=reconstruct_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,
        candidate.chain,candidate.bindings);
    if(!additions)return {};
    std::array<std::optional<dsp::ModuleInstanceId>,7> primary{};
    for(std::size_t k=0;k<primary.size();++k)if(baseline.inventory.positions[k]){
        const auto i=*baseline.inventory.positions[k];
        if(i>=baseline.bindings.size())return {};
        primary[k]=baseline.bindings[i].instance_id;
    }
    for(const auto& add:*additions)if(slot_for_type(add.type)==Slot::p2)primary[6]=add.instance;
    const auto center=capture_additive_baseline(baseline.registry,candidate.chain,candidate.bindings,primary);
    if(!center)return {};
    const auto all=existing_instance_coordinates(*center,sample_rate,permissions,requested,p2_policy);
    if(!all)return {};
    std::vector<CoordinateRequest> requests;
    for(const auto& bound:*all) {
        if(requests.size()>=m10_frozen::kMaxActiveCoordinates)break;
        if(std::any_of(additions->begin(),additions->end(),[&](const auto& add){
            return add.instance==bound.request.instance;
        }))requests.push_back(bound.request);
    }
    if(requests.empty())return {};
    return search_coordinates(baseline,candidate,requests,sample_rate,direct_endpoint_permissions(permissions,requested));
}
} // namespace rgsml::app::l3_automatch::canonical
