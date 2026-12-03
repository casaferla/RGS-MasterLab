#pragma once
#include "l3_canonical_candidate_draft.hpp"
namespace rgsml::app::l3_automatch::canonical {
// Experiment caller must explicitly allow every affected ordinary slot.
// A bypassed user payload is still user data, not an available empty slot.
struct SeedPermissions final {
    std::array<bool,7> allow_payload_change{};
    std::array<bool,7> allow_activation{};
    bool allow_ordinary_additions{false};
};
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
