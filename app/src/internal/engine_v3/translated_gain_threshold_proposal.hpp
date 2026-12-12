#pragma once
#include "../l3_canonical_search_coordinates.hpp"
#include "../l3_canonical_coordinate_decode.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Research candidate only: translate an already authorized compressor
// threshold by the same dB change as an upstream authorized active gain.
// No invariant claimed for intervening nonlinear DSPs, RMS floors, finite
// precision, lookahead boundary, P2, LUFS or the complete graph.
// Do not clip either coordinate to manufacture a coupled edit.
[[nodiscard]] inline std::optional<canonical::CandidateDraft>
translated_gain_threshold_proposal(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::size_t gain_index,
    std::size_t threshold_index,double delta_db,
    const canonical::SeedPermissions& permissions) {
    namespace c=canonical;
    using F=m09_frozen::NativeField;
    if(gain_index>=inventory.bindings.size()||threshold_index>=inventory.bindings.size()||
       gain_index==threshold_index||!std::isfinite(delta_db)||delta_db==0.0||
       inventory.center_identity!=center.candidate_identity||
       !c::delta_permitted(baseline,center,permissions))return {};
    const auto& g=inventory.bindings[gain_index];
    const auto& t=inventory.bindings[threshold_index];
    if(g.request.slot!=c::Slot::input_gain||g.request.field!=F::gain_db||
       t.request.slot!=c::Slot::compressor||t.request.field!=F::threshold_dbfs)return {};
    const auto gp=c::coordinate_instance_position(center,g.request);
    const auto tp=c::coordinate_instance_position(center,t.request);
    if(!gp||!tp||*gp>=*tp||!center.chain.instances()[*gp].active()||
       !center.chain.instances()[*tp].active())return {};
    // Mirror the existing frozen automatic-use compressor contract.
    // DSP support for PEAK is not authority to edit it automatically.
    const auto* comp=std::get_if<dsp::CompressorParameters>(&center.bindings[*tp].parameters);
    if(!comp||comp->detector_mode()!=dsp::CompressorDetectorMode::RMS||
       comp->channel_link()==dsp::CompressorChannelLink::DUAL_MONO||
       comp->makeup_gain_db()!=0.0||comp->ratio()>2.0)return {};
    std::vector<c::CoordinateRequest> requests;
    std::vector<double> values;
    for(const auto& item:inventory.bindings){
        requests.push_back(item.request);values.push_back(item.initial_u);
    }
    const auto checked=c::search_coordinates(baseline,center,requests,inventory.sample_rate,permissions);
    if(!checked)return {};
    const auto exact=c::decode_coordinates(baseline,center,inventory,values);
    if(!exact||exact->candidate_identity!=center.candidate_identity)return {};
    const double gain=g.initial_physical+delta_db,threshold=t.initial_physical+delta_db;
    if(!std::isfinite(gain)||!std::isfinite(threshold)||
       gain<g.transform.lower()||gain>g.transform.upper()||
       threshold<t.transform.lower()||threshold>t.transform.upper())return {};
    const auto gu=g.transform.to_normalized(gain),tu=t.transform.to_normalized(threshold);
    if(!gu||!tu||*gu==g.initial_u||*tu==t.initial_u)return {};
    values[gain_index]=*gu;values[threshold_index]=*tu;
    auto draft=c::decode_coordinates(baseline,center,inventory,values);
    if(!draft||draft->candidate_identity==center.candidate_identity||
       !c::delta_permitted(baseline,*draft,permissions))return {};
    return draft;
}
} // namespace rgsml::app::l3_automatch::engine_v3
