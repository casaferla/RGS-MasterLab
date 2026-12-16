#pragma once
#include "complex_spectral_prediction.hpp"
#include <rgsml/dsp/parametric_eq_response.hpp>
#include <rgsml/dsp/stereo_ms_crossover.hpp>
#include <numbers>
#include <vector>

namespace rgsml::app::l3_automatch::engine_v3 {

[[nodiscard]] inline std::optional<SpectralRoute> spectral_route(dsp::EqRouting r) noexcept {
    switch(r){
    case dsp::EqRouting::STEREO:return SpectralRoute::stereo;
    case dsp::EqRouting::MID:return SpectralRoute::mid;
    case dsp::EqRouting::SIDE:return SpectralRoute::side;
    case dsp::EqRouting::LEFT:return SpectralRoute::left;
    case dsp::EqRouting::RIGHT:return SpectralRoute::right;
    }
    return {};
}

// Use actual typed PEQ/MBEQ bands and native coefficient response.
// No scalar whole-module display response for mixed routing. Frequencies
// outside the native response range are refused, never clamped.
template<class EqParameters>
[[nodiscard]] inline std::optional<Transfer2> eq_transfer_at(
    const EqParameters& eq,double hz,core::SampleRate rate) {
    const auto fs=static_cast<double>(rate.value());
    if(!std::isfinite(hz)||hz<0.0||hz>0.45*fs||
       !supported_rate(static_cast<std::uint32_t>(rate.value())))return {};
    Transfer2 total;
    for(const auto& band:eq.bands()){
        // Validate even disabled bands using the native response API.
        const auto point=dsp::evaluate_band_point(band,hz,rate);
        if(!point)return {};
        if(!band.enabled())continue;
        const auto route=spectral_route(band.routing());
        if(!route)return {};
        const auto h=routed_transfer(*route,point.value()->transfer_function);
        if(!h)return {};
        const auto next=compose(*h,total);
        if(!next)return {};
        total=*next;
    }
    return total;
}

[[nodiscard]] inline std::optional<Complex> section_transfer(
    const dsp::StereoMsFilterSection& c,Complex z) noexcept {
    const auto z2=z*z;
    const auto den=1.0+c.a1*z+c.a2*z2;
    if(!finite(den)||den==Complex{})return {};
    const auto h=(c.b0+c.b1*z+c.b2*z2)/den;
    return finite(h)?std::optional{h}:std::nullopt;
}

// Stereo only: mono has its own strict identity path in the real DSP.
// LR12 high inversion, LR24 no inversion, two sections per branch.
// Side mute suppresses all effective crossover state.
[[nodiscard]] inline std::optional<Transfer2> stereo_ms_transfer_at(
    const dsp::StereoMsParameters& p,double hz,core::SampleRate rate) {
    const auto fs=static_cast<double>(rate.value());
    if(!std::isfinite(hz)||hz<0.0||hz>=fs*0.5||
       !supported_rate(static_cast<std::uint32_t>(rate.value())))return {};
    const auto gm=std::pow(10.0,p.mid_gain_db()/20.0);
    const auto gs=std::pow(10.0,p.side_gain_db()/20.0);
    if(p.side_muted())return ms_transfer({gm,0.0},{});
    if(p.mono_bass_mode()==dsp::MonoBassMode::OFF)
        return ms_transfer({gm,0.0},{gs,0.0});
    const auto d=dsp::design_stereo_ms_crossover(p.mono_bass_mode(),
                                                p.mono_bass_cutoff_hz(),fs);
    if(!d||d.value()->sections_per_branch!=2U)return {};
    const auto z=std::polar(1.0,-2.0*std::numbers::pi_v<double>*hz/fs);
    const auto lp=section_transfer(d.value()->low_section,z);
    const auto hp=section_transfer(d.value()->high_section,z);
    if(!lp||!hp)return {};
    const auto low=*lp * *lp;
    const auto high=(*hp * *hp)*(d.value()->invert_high_branch?-1.0:1.0);
    const auto beta=p.low_band_width_percent()/100.0;
    return ms_transfer(gm*(low+high),gs*(beta*low+high));
}
} // namespace rgsml::app::l3_automatch::engine_v3
