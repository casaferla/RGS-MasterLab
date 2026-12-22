#pragma once
#include "l3_canonical_seed_role.hpp"
#include "l3_canonical_seed_eq.hpp"
#include "l3_canonical_seed_gain.hpp"
#include "l3_m09_native_family_seed_bank.hpp"
namespace rgsml::app::l3_automatch::canonical {
// Research candidate only. Legacy seed values are starting points, not
// evidence of equivalent output at the new insertion positions.
[[nodiscard]] inline std::optional<CandidateDraft> canonical_seed_family(
    const Baseline& baseline,const m09_frozen::NativeFamilySeedBank& bank,
    const m09_frozen::AbstractFamilyChoice& family,const SeedPermissions& permissions,
    GainDestination gain_destination=GainDestination::input_gain,
    bool allow_combined_stereo_hypothesis=false,double gain_fraction=1.0) {
    using R=m09_frozen::IntentRole;using L=m09_frozen::LoudnessMode;
    // Fractional gain is an explicit new hypothesis, never a peak-safety attestation.
    if(!std::isfinite(gain_fraction)||gain_fraction<=0.0||gain_fraction>1.0||
       (gain_fraction!=1.0&&(family.loudness!=L::gain||gain_destination!=GainDestination::input_gain)))return {};
    const auto present=inspect(baseline.chain,baseline.bindings);
    if(!baseline.registry||!present.usable()||
       !baseline.matches(baseline.chain,baseline.bindings))return {};
    const bool combined_stereo=family.stereo_side_eq_prefix&&family.stereo_mode_index;
    if(combined_stereo&&!allow_combined_stereo_hypothesis)return {}; // legacy geometry is not canonical
    if(family.loudness!=L::none&&family.loudness!=L::gain&&
       family.loudness!=L::gain_with_terminal_limiter&&family.loudness!=L::terminal_limiter_only)return {};
    if(!present.has_p2()&&(family.loudness==L::gain_with_terminal_limiter||
       family.loudness==L::terminal_limiter_only))return {};
    const auto roles=m09_frozen::ordered_abstract_roles(family);
    if(roles.empty())return {};
    std::optional<dsp::ParametricEqParameters> tonal,side;
    std::vector<SlotEdit> edits;
    bool p2_edit=false;
    for(const auto role:roles) {
        // Never take a legacy terminal payload: its ceiling/margin/drive
        // may differ from the actual ordinary limiter.
        if(role==R::terminal_limiter)continue;
        // The legacy post-SIDE insertion baseline does not attest the
        // new ordinary chain. In this explicit experiment combine two
        // independently available seeds as hypotheses and render afresh.
        auto seed_family=family;
        if(combined_stereo&&role==R::stereo_ms)seed_family.stereo_side_eq_prefix=0U;
        auto payload=m09_frozen::native_family_role_payload(bank,seed_family,role);
        if(role==R::spectral_dynamic_eq&&family.spectral_dynamic_eq_prefix==1U&&!bank.spectral.empty()&&
           bank.spectral.front().canonical_expansion_payload)
            payload=*bank.spectral.front().canonical_expansion_payload;
        if(!payload)return {};
        if(role==R::tonal_eq||role==R::stereo_side_eq) {
            const auto* eq=std::get_if<dsp::ParametricEqParameters>(&*payload);
            if(!eq)return {};
            if(role==R::tonal_eq) {
                const auto& prefix=bank.tonal[family.tonal_eq_prefix-1U];
                // Only canonical experiments consume this alternative;
                // legacy role lookup still returns the frozen payload.
                tonal=prefix.canonical_refitted_payload?*prefix.canonical_refitted_payload:*eq;
            }else side=*eq;
        } else if(role==R::loudness_gain) {
            const auto* gain=std::get_if<dsp::GainParameters>(&*payload);
            if(!gain||!std::isfinite(gain->gain_db())||std::abs(gain->gain_db())>6.0)return {};
            auto edit=canonical_gain_seed(baseline,gain->gain_db()*gain_fraction,gain_destination,permissions);
            if(!edit)return {};
            p2_edit=edit->slot==Slot::p2;
            edits.push_back(std::move(*edit));
        } else {
            auto edit=canonical_role_seed(baseline,role,*payload,permissions);
            if(!edit)return {};
            edits.push_back(std::move(*edit));
        }
    }
    if(tonal||side) {
        const auto* previous=std::get_if<dsp::ParametricEqParameters>(&baseline.bindings[1].parameters);
        if(!previous)return {};
        const auto combined=canonical_eq_seed(*previous,baseline.chain.instances()[1].user_bypass(),
            tonal?&*tonal:nullptr,side?&*side:nullptr);
        if(!combined||!seed_edit_allowed(baseline,Slot::peq,*combined,false,permissions))return {};
        edits.push_back({Slot::peq,baseline.bindings[1].instance_id,*combined,false});
    }
    if(!p2_edit&&(family.loudness==L::gain_with_terminal_limiter||family.loudness==L::terminal_limiter_only)) {
        const auto& payload=baseline.bindings[6].parameters;
        if(!seed_edit_allowed(baseline,Slot::p2,payload,false,permissions))return {};
        edits.push_back({Slot::p2,baseline.bindings[6].instance_id,payload,false});
    }
    return draft(baseline,edits);
}
} // namespace rgsml::app::l3_automatch::canonical
