#pragma once
#include "internal/l3_canonical_delta_permissions.hpp"
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <algorithm>

namespace rgsml::app::l3_automatch::canonical::work_witness {
// Research-only witness from mission 2/3, NOT a general seed. Caller
// must attest input WAV hashes, effective Amount, and independent ceiling.
[[nodiscard]] inline std::optional<CandidateDraft> dynamics(
    const Baseline& baseline,const SeedPermissions& permissions,
    core::Uuid band_id,double gain_db) {
    if(!baseline.inventory.usable()||baseline.inventory.has_p2()||
       baseline.bindings.size()!=6U||
       (gain_db!=0.0&&gain_db!=1.0&&gain_db!=1.5))return {};
    const auto nodes=baseline.chain.instances();
    if(std::any_of(nodes.begin(),nodes.end(),[](const auto& n){return n.active();}))return {};
    const auto old=std::get_if<dsp::DynamicEqParameters>(&baseline.bindings[2].parameters);
    if(!old||std::any_of(old->bands().begin(),old->bands().end(),
        [&](const auto& b){return b.spec().band_id==band_id;}))return {};
    dsp::DynamicEqBandSpec spec;
    spec.band_id=band_id;spec.filter_type=dsp::DynamicEqFilterType::LOW_SHELF;
    spec.routing=dsp::EqRouting::STEREO;spec.shape=dsp::DynamicEqShelfShape{65.0,0.9};
    spec.control={-4.0,15.0,-25.148703210836363,4.0,20.0,4.0,110.0};
    const auto band=dsp::DynamicEqBandParameters::create(spec);
    if(!band||!band.value()->validate_for_audio(44100U,2U))return {};
    const auto deq=dsp::DynamicEqParameters::create({*band.value()});
    const auto ts=dsp::TransientShaperParameters::create(-1.98,1.32);
    if(!deq||!ts)return {};
    std::vector<SlotEdit> edits{
        {Slot::dynamic_eq,baseline.bindings[2].instance_id,*deq.value(),false},
        {Slot::transient,baseline.bindings[3].instance_id,*ts.value(),false}};
    if(gain_db!=0.0) {
        const auto gain=dsp::GainParameters::create(gain_db);
        if(!gain)return {};
        edits.push_back({Slot::input_gain,baseline.bindings[0].instance_id,*gain.value(),false});
    }
    const auto candidate=draft(baseline,edits);
    if(!candidate||!delta_permitted(baseline,*candidate,permissions))return {};
    return candidate;
}
} // namespace rgsml::app::l3_automatch::canonical::work_witness
