#pragma once
// Experimental measured-search Transient Shaper proposal, not P04
// evidence or the frozen micro analytical seed. Only D04/D06 eligible,
// unprotected native crest residuals vote; no D07-D09 support is invented.
#include "l3_m09_native_micro_seed.hpp"
#include <algorithm>
#include <cmath>
#include <optional>

namespace rgsml::app::l3_automatch::m09_frozen {
struct NativeCrestProbe final {
    double signed_amount_db{};
    std::size_t voting_components{};
    std::uint32_t voting_groups{};
};
[[nodiscard]] inline std::optional<NativeCrestProbe> derive_native_crest_probe(
    const m11_frozen::NativeFixedPopulation& fixed,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested)
{
    constexpr auto domain=static_cast<std::size_t>(m07_frozen::Domain::dynamics);
    const auto targets=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!targets.valid_current||!targets.corrective[domain])return {};
    const auto guards=m11_frozen::bind_native_fixed_to_candidate(fixed,fixed.measured_fixed,amount);
    if(!guards)return {};
    double signed_mass=0.0,absolute_mass=0.0,weight=0.0;
    std::size_t offset=0,components=0;
    std::uint32_t groups=0;
    for(std::size_t i=0;i<fixed.measured_fixed.size();++i) {
        const auto& slot=fixed.measured_fixed[i];
        const auto& binding=m07_frozen::kBindings[i];
        if(offset+slot.configured.size()>guards->size())return {};
        const bool crest=slot.binding_id=="rgsml.reference-match.binding.dynamics.d04"||
            slot.binding_id=="rgsml.reference-match.binding.dynamics.d06";
        bool voted=false;
        if(crest)for(std::size_t j=0;j<slot.configured.size();++j) {
            const auto& guard=(*guards)[offset+j];const auto& c=slot.configured[j];
            if(!guard.required_in_frozen_k||guard.protected_by_m11_mask)continue;
            if(!guard.exact_current||!c.current_candidate_z)return {};
            const auto desired=m08_frozen::desired_for_component(amount,domain,c.prepared,c.reference);
            if(!desired.value)return {};
            const double delta=desired.value->constraint_adjusted_z.value_or(desired.value->desired_z)-*c.current_candidate_z;
            if(!std::isfinite(delta))return {};
            if(std::abs(delta)<=binding.deadband)continue;
            // Each configured group keeps its frozen mass. Never normalize
            // over only the winning direction or surviving vector components.
            const double w=static_cast<double>(binding.domain_mass.numerator)/
                static_cast<double>(binding.domain_mass.denominator)/
                static_cast<double>(slot.configured.size())*c.paired_native_support;
            if(!std::isfinite(w)||w<=0.0)return {};
            const double capped=std::clamp(delta,-3.0,3.0);
            signed_mass+=w*capped;absolute_mass+=w*std::abs(capped);weight+=w;
            ++components;voted=true;
        }
        if(voted)++groups;
        offset+=slot.configured.size();
    }
    if(offset!=guards->size()||!groups||weight<=0.0||absolute_mass<=0.0||
       !std::isfinite(signed_mass)||!std::isfinite(weight)||!std::isfinite(absolute_mass)||
       std::abs(signed_mass)<0.25*absolute_mass)return {};
    const volatile double denom=weight;
    const double mean=signed_mass/denom;
    if(!std::isfinite(mean)||mean==0.0)return {};
    return NativeCrestProbe{std::copysign(std::clamp(std::abs(mean)*0.5,0.25,1.0),mean),
        components,groups};
}
[[nodiscard]] inline std::optional<dsp::TransientShaperParameters>
native_crest_probe_payload(const NativeCrestProbe& probe,MicroMode mode)
{
    const auto d=probe.signed_amount_db;
    if(!probe.voting_components||!probe.voting_groups||!std::isfinite(d)||
       std::abs(d)<0.25||std::abs(d)>1.0)return {};
    if(mode!=MicroMode::attack&&mode!=MicroMode::sustain&&mode!=MicroMode::balanced)return {};
    const auto result=dsp::TransientShaperParameters::create(
        mode==MicroMode::attack?d:mode==MicroMode::balanced?d/2.0:0.0,
        mode==MicroMode::sustain?-d:mode==MicroMode::balanced?-d/2.0:0.0);
    if(!result)return {};
    return *result.value();
}
} // namespace rgsml::app::l3_automatch::m09_frozen
