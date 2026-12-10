#pragma once

#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <cmath>
#include <optional>
#include <span>

namespace rgsml::dsp {

// Development-only structural preflight of P1-P3. No new persisted
// type ID, schema, public PEQ range, routing implementation, coefficients,
// eligibility or rendering authority. Preserve the supplied serial order.
struct DehumSectionPreflight final {
    EqFilterType shape;
    double frequency_hz;
    double q;
    std::optional<double> depth_db;
    bool enabled;
};

[[nodiscard]] inline bool dehum_p1_p3_structurally_valid(
    EqRouting routing,std::span<const DehumSectionPreflight> sections,
    double native_rate_hz) noexcept
{
    switch(routing){
    case EqRouting::STEREO:case EqRouting::LEFT:case EqRouting::RIGHT:
    case EqRouting::MID:case EqRouting::SIDE:break;
    default:return false;
    }
    if(!std::isfinite(native_rate_hz)||native_rate_hz<=0.0||sections.size()>12U)return false;
    for(const auto& section:sections){
        // Disabled records are validated equally; no clamp or default.
        if(!std::isfinite(section.frequency_hz)||section.frequency_hz<=0.0||
           section.frequency_hz>=native_rate_hz/2.0||
           !std::isfinite(section.q)||section.q<5.0||section.q>100.0)return false;
        switch(section.shape){
        case EqFilterType::NOTCH:
            if(section.depth_db)return false;
            break;
        case EqFilterType::BELL:
            if(!section.depth_db||!std::isfinite(*section.depth_db)||
               *section.depth_db< -60.0||*section.depth_db> -1.0)return false;
            break;
        default:return false;
        }
    }
    // Necessary structural checks only; stability, operating frequencies
    // and semantic/runtime eligibility remain separate, not implied.
    return true;
}
} // namespace rgsml::dsp
