#pragma once
#include "l3_m05_real_tonal_statistics.hpp"
#include "l3_m20_t01_primary_binding.hpp"
#include <rgsml/dsp/parametric_eq_response.hpp>
#include <algorithm>
#include <bit>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// A spectral prediction only: fixed selected STFT population, linear
// stereo EQ, no nonlinear processor, time-domain peaks or gate changes.
// Never pass the result to a native admission or publication binder.
struct PredictedM20Tonal final {
    std::vector<std::optional<double>> t01_db;
    std::array<std::optional<double>,5> t02_t06{};
    double common_energy{};
};
[[nodiscard]] inline std::optional<double> predictive_psd_band_energy(
    std::span<const double> psd,double fs,double df,double lo,double hi) {
    if(psd.empty()||!std::isfinite(fs)||!std::isfinite(df)||df<=0.0||
       !std::isfinite(lo)||!std::isfinite(hi)||lo<0.0||hi<=lo||hi>fs/2.0)return {};
    const auto first=static_cast<std::size_t>(std::max(0.0,std::floor(lo/df-0.5)));
    const auto last=std::min(psd.size()-1U,static_cast<std::size_t>(std::ceil(hi/df+0.5)));
    double energy=0.0;
    for(std::size_t k=first;k<=last;++k){
        if(!std::isfinite(psd[k])||psd[k]<0.0)return {};
        const auto a=std::max({0.0,lo,(static_cast<double>(k)-0.5)*df});
        const auto b=std::min({fs/2.0,hi,(static_cast<double>(k)+0.5)*df});
        if(b>a)energy+=psd[k]*(b-a);
    }
    return std::isfinite(energy)?std::optional<double>{energy}:std::nullopt;
}
[[nodiscard]] inline std::optional<PredictedM20Tonal> predict_m20_tonal(
    const analysis::TonalStereoAnalysisResult& source,
    m05m06_real::CommonTonalBandwidth common,double density_floor,
    std::span<const m05m06_real::T01ConfiguredBand> grid,
    const dsp::ParametricEqParameters* eq=nullptr) {
    using State=analysis::TonalStereoMetricState;
    const auto fs=static_cast<double>(source.sample_rate_hz);
    if(source.spectrum_state!=State::AVAILABLE||!source.selected_spectral_windows||
       source.mean_linear_psd.size()<3U||source.primary_bands_1_12.empty()||grid.empty()||
       !std::isfinite(common.low_hz)||!std::isfinite(common.high_hz)||
       common.low_hz<20.0||common.high_hz<=common.low_hz||
       common.high_hz>std::min(20000.0,0.45*fs)||
       !std::isfinite(density_floor)||density_floor<=0.0)return {};
    const auto nfft=2U*(source.mean_linear_psd.size()-1U);
    const auto rate=core::SampleRate::create(source.sample_rate_hz);
    const auto geometry=analysis::native_tonal_frame_geometry(static_cast<std::uint32_t>(source.sample_rate_hz));
    if(!rate||!geometry||geometry->fft!=nfft||!std::has_single_bit(nfft))return {};
    const auto df=fs/static_cast<double>(nfft);
    auto predicted=source;
    for(double p:predicted.mean_linear_psd)if(!std::isfinite(p)||p<0.0)return {};
    if(eq){
        for(const auto& band:eq->bands())if(band.enabled()&&band.routing()!=dsp::EqRouting::STEREO)return {};
        std::vector<double> frequencies;
        for(std::size_t k=0;k<predicted.mean_linear_psd.size();++k){
            const auto hz=static_cast<double>(k)*df;
            if(hz-df/2.0>=common.high_hz)break;
            // Last overlapping bin can have its center above the legal
            // response range. Clamp just this edge approximation.
            frequencies.push_back(std::min(hz,0.45*fs));
        }
        const auto response=dsp::evaluate_parametric_eq_response(*eq,frequencies,*rate.value());
        if(!response||response.value()->size()!=frequencies.size())return {};
        for(std::size_t k=0;k<frequencies.size();++k){
            const auto power=std::pow(10.0,(*response.value())[k].magnitude_db/10.0);
            predicted.mean_linear_psd[k]*=power;
            if(!std::isfinite(power)||power<=0.0||!std::isfinite(predicted.mean_linear_psd[k]))return {};
        }
    }
    double normalizer=0.0;
    for(auto& band:predicted.primary_bands_1_12){
        if(!band.fully_supported||band.low_hz<common.low_hz||band.high_hz>common.high_hz)continue;
        const auto energy=predictive_psd_band_energy(predicted.mean_linear_psd,fs,df,band.low_hz,band.high_hz);
        if(!energy)return {};
        band.measured_linear_energy=*energy;
        normalizer+=*energy;
    }
    if(!std::isfinite(normalizer)||normalizer<=0.0)return {};
    PredictedM20Tonal out;
    out.t01_db.resize(grid.size());
    for(std::size_t i=0;i<grid.size();++i){
        const auto& g=grid[i];
        const auto band=std::find_if(predicted.primary_bands_1_12.begin(),predicted.primary_bands_1_12.end(),[&](const auto& b){
            return b.band_index==g.canonical_index&&b.center_hz==g.center_hz&&b.low_hz==g.low_hz&&b.high_hz==g.high_hz;
        });
        if(band==predicted.primary_bands_1_12.end()||!band->fully_supported||
           g.low_hz<common.low_hz||g.high_hz>common.high_hz)return {};
        const auto fraction=band->measured_linear_energy/normalizer;
        if(fraction>=1e-12)out.t01_db[i]=10.0*std::log10(fraction);
    }
    const auto scalar=m05m06_real::observe_m05_tonal_bundle(predicted,common,density_floor);
    if(scalar.t2_spectral_tilt)out.t02_t06[0]=scalar.t2_spectral_tilt->slope_db_per_octave;
    if(scalar.t3_centroid_t4t5_rolloffs){
        const auto& v=*scalar.t3_centroid_t4t5_rolloffs;
        out.t02_t06[1]=v.centroid_log2_hz;out.t02_t06[2]=v.rolloff85_log2_hz;out.t02_t06[3]=v.rolloff95_log2_hz;
    }
    if(scalar.t6_high_frequency_slope)out.t02_t06[4]=scalar.t6_high_frequency_slope->slope_db_per_octave;
    const auto total=predictive_psd_band_energy(predicted.mean_linear_psd,fs,df,common.low_hz,common.high_hz);
    if(!total||*total<=0.0)return {};
    out.common_energy=*total;
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
