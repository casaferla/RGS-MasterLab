#pragma once
#include "../l3_canonical_m20_tonal_prediction.hpp"
#include <rgsml/dsp/multiband_eq_parameters.hpp>

namespace rgsml::app::l3_automatch::engine_v3 {

// Native MBEQ response, not a PEQ payload masquerading as 32 bands.
// Use the existing M20 reduction on a projected copy of the Fixed PSD.
// No measurement, admission or safety authority.
[[nodiscard]] inline std::optional<canonical::PredictedM20Tonal> predict_fixed_mbeq_tonal(
    const analysis::TonalStereoAnalysisResult& source,
    m05m06_real::CommonTonalBandwidth common,double floor,
    std::span<const m05m06_real::T01ConfiguredBand> grid,
    const dsp::MultiBandEqParameters& eq) {
    if(source.mean_linear_psd.size()<3U||source.sample_rate_hz<=0)return {};
    const auto rate=core::SampleRate::create(source.sample_rate_hz);
    if(!rate)return {};
    for(const auto& band:eq.bands())
        if(!band.enabled()||band.routing()!=dsp::EqRouting::STEREO||
           band.filter_type()!=dsp::EqFilterType::BELL)return {};
    const auto fs=static_cast<double>(source.sample_rate_hz);
    const auto df=fs/static_cast<double>(2U*(source.mean_linear_psd.size()-1U));
    if(!std::isfinite(common.high_hz)||common.high_hz<=0.0||common.high_hz>0.45*fs)return {};
    std::vector<double> hz;
    for(std::size_t k=0;k<source.mean_linear_psd.size();++k){
        const double f=static_cast<double>(k)*df;
        if(f-df/2.0>=common.high_hz)break;
        hz.push_back((std::min)(f,0.45*fs));
    }
    const auto response=dsp::evaluate_multiband_eq_response(eq,hz,*rate.value());
    if(!response||response.value()->size()!=hz.size())return {};
    auto shaped=source;
    for(std::size_t k=0;k<hz.size();++k){
        const double db=(*response.value())[k].magnitude_db;
        if(!std::isfinite(db)||db<=-120.0)return {};
        const double power=std::pow(10.0,db/10.0);
        shaped.mean_linear_psd[k]*=power;
        if(!std::isfinite(power)||power<=0.0||!std::isfinite(shaped.mean_linear_psd[k]))return {};
    }
    return canonical::predict_m20_tonal(shaped,common,floor,grid);
}
} // namespace rgsml::app::l3_automatch::engine_v3
