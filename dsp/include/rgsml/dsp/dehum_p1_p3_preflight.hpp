#pragma once

#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/audio/audio_format.hpp>
#include <algorithm>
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
    double native_rate_hz,audio::ChannelLayout layout) noexcept
{
    switch(routing){
    case EqRouting::STEREO:case EqRouting::LEFT:case EqRouting::RIGHT:
    case EqRouting::MID:case EqRouting::SIDE:break;
    default:return false;
    }
    if(layout!=audio::ChannelLayout::MONO_C&&layout!=audio::ChannelLayout::STEREO_LR)return false;
    if(layout==audio::ChannelLayout::MONO_C&&routing!=EqRouting::STEREO)return false;
    if(!std::isfinite(native_rate_hz)||native_rate_hz<=0.0||sections.size()>12U)return false;
    const auto upper=std::min(20000.0,0.45*native_rate_hz);
    if(upper<20.0)return false;
    for(const auto& section:sections){
        // Disabled records are validated equally; no clamp or default.
        if(!std::isfinite(section.frequency_hz)||section.frequency_hz<20.0||
           section.frequency_hz>upper||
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
    // F1 technical bounds and F2 layout applicability only. Coefficient
    // stability, selection/eligibility and runtime authority are separate.
    return true;
}
} // namespace rgsml::dsp
