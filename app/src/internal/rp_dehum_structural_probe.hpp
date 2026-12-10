#pragma once
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <cmath>
#include <optional>
#include <span>

namespace rgsml::app::internal {
// Non-issuing test/prototyping representation ONLY. Existing EqFilterType
// is used as a discriminator; never convert to EqBandParameters (ranges
// differ), issue a codec/ID, materialize coefficients or imply eligibility.
struct RpDehumSectionProbe final {
    dsp::EqFilterType shape;
    double frequency_hz,q;
    std::optional<double> depth_db;
    bool enabled;
};
// P1–P3 necessary structural envelope, NOT full executable validation.
// Preserve caller order, don't filter out disabled records. Coefficients,
// operational frequency domain, routing/layout binding remain separate.
[[nodiscard]] inline bool dehum_technical_structure_valid(
    std::span<const RpDehumSectionProbe> sections,dsp::EqRouting routing,double fs)noexcept
{
    if(!std::isfinite(fs)||fs<=0.0||sections.size()>12U)return false;
    switch(routing){
    case dsp::EqRouting::STEREO:case dsp::EqRouting::LEFT:case dsp::EqRouting::RIGHT:
    case dsp::EqRouting::MID:case dsp::EqRouting::SIDE:break;
    default:return false;
    }
    for(const auto& section:sections){
        if(!std::isfinite(section.frequency_hz)||section.frequency_hz<=0.0||
           section.frequency_hz>=fs/2.0||!std::isfinite(section.q)||
           section.q<5.0||section.q>100.0)return false;
        switch(section.shape){
        case dsp::EqFilterType::NOTCH:
            if(section.depth_db)return false;
            break;
        case dsp::EqFilterType::BELL:
            if(!section.depth_db||!std::isfinite(*section.depth_db)||
               *section.depth_db< -60.0||*section.depth_db> -1.0)return false;
            break;
        default:return false;
        }
    }
    return true;
}
} // namespace rgsml::app::internal
