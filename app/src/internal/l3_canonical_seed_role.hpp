#pragma once
#include "l3_canonical_seed_permissions.hpp"
#include "l3_m09_abstract_family_enumeration.hpp"
namespace rgsml::app::l3_automatch::canonical {
[[nodiscard]] constexpr std::optional<Slot> canonical_slot_for_role(m09_frozen::IntentRole role) noexcept {
    using R=m09_frozen::IntentRole;
    switch(role) {
    case R::tonal_eq:case R::stereo_side_eq:return Slot::peq;
    case R::spectral_dynamic_eq:return Slot::dynamic_eq;
    case R::macro_compressor:return Slot::compressor;
    case R::micro_transient:return Slot::transient;
    case R::stereo_ms:return Slot::stereo;
    case R::loudness_gain:return Slot::input_gain;
    case R::terminal_limiter:return Slot::p2;
    }
    return {};
}
[[nodiscard]] inline std::optional<SlotEdit> canonical_role_seed(
    const Baseline& baseline,m09_frozen::IntentRole role,
    dsp::ModuleParameterPayload payload,const SeedPermissions& permissions) {
    using R=m09_frozen::IntentRole;
    if(role==R::tonal_eq||role==R::stereo_side_eq||
       role==R::loudness_gain||role==R::terminal_limiter)return {}; // specialized geometry
    const auto slot=canonical_slot_for_role(role);
    if(!slot||!seed_edit_allowed(baseline,*slot,payload,false,permissions))return {};
    const auto i=*slot_index(*slot);
    const auto& node=baseline.chain.instances()[i];
    const dsp::ModuleExecutionBinding binding{node.instance_id(),payload};
    if(!binding_matches_instance(node,binding))return {};
    return SlotEdit{*slot,node.instance_id(),std::move(payload),false};
}
} // namespace rgsml::app::l3_automatch::canonical
