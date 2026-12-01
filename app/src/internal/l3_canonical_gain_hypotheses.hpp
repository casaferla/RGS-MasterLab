#pragma once
#include "l3_canonical_seed_stream.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Opt-in research policy: after the first pure Input Gain seed, try two
// smaller residual hypotheses before joint candidates consume the cap.
// Every alternative is an independently rendered ordinary graph, not
// a predicted safe peak or an exemption from M11/M16.
[[nodiscard]] inline bool insert_bounded_input_gain_hypotheses(std::vector<SeedRequest>& order) {
    using L=m09_frozen::LoudnessMode;using M=m09_frozen::MacroMode;using U=m09_frozen::MicroMode;
    if(order.empty()||order.size()>800U||
       std::any_of(order.begin(),order.end(),[](const auto& req){return req.gain_fraction!=1.0;}))return false;
    const auto it=std::find_if(order.begin(),order.end(),[](const auto& req){
        const auto& f=req.family;
        return req.gain_destination==GainDestination::input_gain&&f.loudness==L::gain&&
            !f.tonal_eq_prefix&&!f.spectral_dynamic_eq_prefix&&!f.stereo_side_eq_prefix&&!f.stereo_mode_index&&
            f.macro==M::none&&f.micro==U::none;
    });
    if(it==order.end())return true;
    if(order.size()>798U)return false;
    auto half=*it,quarter=*it;
    half.gain_fraction=0.5;quarter.gain_fraction=0.25;
    order.insert(it+1,{half,quarter});
    return true;
}
} // namespace rgsml::app::l3_automatch::canonical
