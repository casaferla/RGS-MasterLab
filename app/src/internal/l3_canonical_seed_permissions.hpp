#pragma once
#include "l3_canonical_candidate_draft.hpp"
namespace rgsml::app::l3_automatch::canonical {
// Experiment caller must explicitly allow every affected ordinary slot.
// A bypassed user payload is still user data, not an available empty slot.
struct SeedPermissions final {
    std::array<bool,7> allow_payload_change{};
    std::array<bool,7> allow_activation{};
    bool allow_ordinary_additions{false};
    // V2 research only until independently qualified; V1 direct scope
    // keeps its previous no-existing-activation contract.
    bool allow_existing_activation{false};
    // Opt-in V2 authority for append-only growth inside an existing EQ.
    bool allow_existing_band_addition{false};
};
// Direct Sequential scopes the mutation authority, not the numerical
// reporting. Joint and historical Amount dispatch keep their own policy.
// EQ can serve Stereo (SIDE routing); DEQ can serve Dynamics. The solver
// role constraints and independent measurements remain separate gates.
[[nodiscard]] inline SeedPermissions direct_endpoint_permissions(
    SeedPermissions permission,const std::array<bool,4>& requested) noexcept {
    const std::array<bool,7> allowed{
        requested[3],requested[0]||requested[2],requested[0]||requested[1],
        requested[1],requested[1],requested[2],requested[3]};
    for(std::size_t k=0;k<allowed.size();++k){
        permission.allow_payload_change[k]=permission.allow_payload_change[k]&&allowed[k];
        permission.allow_activation[k]=permission.allow_activation[k]&&allowed[k];
    }
    return permission;
}
[[nodiscard]] inline bool seed_edit_allowed(const Baseline& baseline,Slot slot,
    const dsp::ModuleParameterPayload& payload,bool bypass,const SeedPermissions& permissions) {
    const auto index=slot_index(slot);
    const auto present=inspect(baseline.chain,baseline.bindings);
    if(!index||!present.usable()||!present.positions[*index])return false;
    const auto& node=baseline.chain.instances()[*index];
    if(!node.enabled()||node.controller_suspended()||node.domain_suspended())return false;
    if(payload!=baseline.bindings[*index].parameters&&!permissions.allow_payload_change[*index])return false;
    if(node.user_bypass()&&!bypass&&!permissions.allow_activation[*index])return false;
    return !bypass; // seeds cannot deactivate ordinary processors
}
} // namespace rgsml::app::l3_automatch::canonical
