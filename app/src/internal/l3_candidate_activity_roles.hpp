#pragma once
#include "l3_candidate_activity.hpp"
#include <rgsml/dsp/module_parameter_payload.hpp>
#include <algorithm>
#include <variant>

namespace rgsml::app::l3_automatch {
// Match M09 semantic intent, not every possible acoustic side effect.
// Spectral Dynamic EQ is the dynamics role; P2 is the loudness role.
// SIDE EQ is the stereo role, distinct from broadband tonal EQ.
[[nodiscard]] constexpr std::uint32_t candidate_eq_domain(dsp::EqRouting routing) noexcept {
    return candidate_domain_bit(routing==dsp::EqRouting::SIDE?2U:0U);
}
[[nodiscard]] inline std::uint32_t candidate_activity_for_payload(
    std::string_view type,const dsp::ModuleParameterPayload& payload) noexcept {
    auto bits=candidate_activity_bit(type);
    if(type=="rgsml.dsp.parametric-eq") {
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&payload))
            for(const auto& band:eq->bands())if(band.enabled())bits|=candidate_eq_domain(band.routing());
    } else if(type=="rgsml.dsp.multiband-eq") {
        if(const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&payload))
            for(const auto& band:eq->bands())if(band.enabled())bits|=candidate_eq_domain(band.routing());
    } else if(type=="rgsml.dsp.dynamic-eq"||type=="rgsml.dsp.compressor"||type=="rgsml.dsp.transient-shaper")
        bits|=candidate_domain_bit(1U);
    else if(type=="rgsml.dsp.stereo-ms")bits|=candidate_domain_bit(2U);
    else if(type=="rgsml.dsp.gain"||type=="rgsml.dsp.streaming-true-peak-limiter")
        bits|=candidate_domain_bit(3U);
    return bits;
}
// Canonical PEQ can share both roles in one ordinary instance. Compare
// only effective enabled bands; unchanged or bypassed bands do not light
// an unrelated domain merely because they exist in the full payload.
[[nodiscard]] inline std::uint32_t candidate_activity_for_edit(
    std::string_view type,const dsp::ModuleParameterPayload& before,bool before_active,
    const dsp::ModuleParameterPayload& after,bool after_active) noexcept {
    if(type!="rgsml.dsp.parametric-eq"&&type!="rgsml.dsp.multiband-eq")return candidate_activity_for_payload(type,after);
    auto bits=candidate_activity_bit(type);
    const auto changed=[&](const auto& source,bool source_active,const auto& other,bool other_active) {
        if(!source_active)return;
        for(const auto& band:source.bands()) {
            if(!band.enabled())continue;
            if(!other_active||std::none_of(other.bands().begin(),other.bands().end(),
                [&](const auto& candidate){return candidate.enabled()&&candidate==band;}))
                bits|=candidate_eq_domain(band.routing());
        }
    };
    const auto compare=[&]<class Eq>() {
        const auto* old_eq=std::get_if<Eq>(&before);
        const auto* new_eq=std::get_if<Eq>(&after);
        if(!old_eq||!new_eq)return;
        changed(*old_eq,before_active,*new_eq,after_active);
        changed(*new_eq,after_active,*old_eq,before_active);
    };
    if(type=="rgsml.dsp.multiband-eq")compare.template operator()<dsp::MultiBandEqParameters>();
    else compare.template operator()<dsp::ParametricEqParameters>();
    return bits;
}
} // namespace rgsml::app::l3_automatch
