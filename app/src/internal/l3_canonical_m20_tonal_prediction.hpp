#pragma once
#include "l3_m05_real_tonal_statistics.hpp"
#include "l3_m20_t01_primary_binding.hpp"
#include "l3_m11_native_fixed_assessment.hpp"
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
    const dsp::ParametricEqParameters* eq=nullptr,
    const dsp::ParametricEqParameters* prior_eq=nullptr) {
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
    if(eq||prior_eq){
        for(const auto* curve:{eq,prior_eq})if(curve)
            for(const auto& band:curve->bands())if(band.enabled()&&band.routing()!=dsp::EqRouting::STEREO)return {};
        std::vector<double> frequencies;
        for(std::size_t k=0;k<predicted.mean_linear_psd.size();++k){
            const auto hz=static_cast<double>(k)*df;
            if(hz-df/2.0>=common.high_hz)break;
            // Last overlapping bin can have its center above the legal
            // response range. Clamp just this edge approximation.
            frequencies.push_back(std::min(hz,0.45*fs));
        }
        // A retained PEQ changes the measured spectrum by H_new/H_old,
        // not H_new alone. Difference in dB avoids explicit division.
        std::vector<double> delta(frequencies.size(),0.0);
        const auto accumulate=[&](const dsp::ParametricEqParameters* curve,double sign){
            if(!curve)return true;
            const auto response=dsp::evaluate_parametric_eq_response(*curve,frequencies,*rate.value());
            if(!response||response.value()->size()!=frequencies.size())return false;
            for(std::size_t k=0;k<delta.size();++k){
                const auto db=(*response.value())[k].magnitude_db;
                // Do not invert a numerically singular or deep null.
                if(!std::isfinite(db)||db<=-120.0)return false;
                delta[k]+=sign*db;
            }
            return true;
        };
        if(!accumulate(eq,1.0)||!accumulate(prior_eq,-1.0))return {};
        for(std::size_t k=0;k<frequencies.size();++k){
            const auto power=std::pow(10.0,delta[k]/10.0);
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
            return b.band_index==g.canonical_index;
        });
        if(band==predicted.primary_bands_1_12.end())continue;
        if(band->center_hz!=g.center_hz||band->low_hz!=g.low_hz||band->high_hz!=g.high_hz)return {};
        if(!band->fully_supported||g.low_hz<common.low_hz||g.high_hz>common.high_hz)continue;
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
// The score is a seed-generation proxy using frozen binding scales and
// domain masses. A predicted movement on a protected cell is penalized,
// never interpreted as an actual protection pass.
struct TonalPredictionCell final {
    std::size_t binding{},component{};
    double baseline{},target{},weight{},scale{};
    std::optional<m11_frozen::ProtectedComponent> guard{};
};
[[nodiscard]] inline std::optional<double> predicted_tonal_cell(
    const PredictedM20Tonal& p,std::size_t binding,std::size_t component) {
    if(binding==0U)return component<p.t01_db.size()?p.t01_db[component]:std::nullopt;
    if(binding>5U||component!=0U)return {};
    return p.t02_t06[binding-1U];
}
[[nodiscard]] inline std::optional<std::vector<TonalPredictionCell>> tonal_prediction_targets(
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    const PredictedM20Tonal& zero) {
    if(!fixed.exact_independent_fixed_and_endpoint_safety_attested||
       fixed.measured_fixed.size()!=m07_frozen::kBindings.size()||
       fixed.measured_fixed[0].source_feature_id!=m07_frozen::kBindings[0].source_feature_id)return {};
    const auto guards=m11_frozen::bind_native_fixed_to_candidate(fixed,fixed.measured_fixed,amount);
    if(!guards)return {};
    std::vector<TonalPredictionCell> out;
    std::size_t offset=0U;
    for(std::size_t i=0;i<6U;++i){
        const auto& binding=m07_frozen::kBindings[i];
        const auto& slot=fixed.measured_fixed[i];
        const double mass=static_cast<double>(binding.domain_mass.numerator)/binding.domain_mass.denominator;
        if(slot.configured.empty())return {};
        for(std::size_t j=0;j<slot.configured.size();++j,++offset){
            if(offset>=guards->size())return {};
            const auto& part=slot.configured[j];const auto& guard=(*guards)[offset];
            if(!guard.required_in_frozen_k)continue;
            const auto z=predicted_tonal_cell(zero,i,j);
            // Reject a mismatched native PSD/grid instead of fabricating
            // a new reference population. Small numeric proxy drift is
            // removed by evaluating changes relative to this zero anchor.
            if(!z||!part.current_candidate_z||!std::isfinite(*z)||
               std::abs(*z-*part.current_candidate_z)>0.05*binding.scale)return {};
            const auto desired=m08_frozen::desired_for_component(amount,0U,part.prepared,part.reference);
            if(!desired.value)return {};
            const double target=guard.protected_by_m11_mask?*part.current_candidate_z:
                desired.value->constraint_adjusted_z.value_or(desired.value->desired_z);
            const double weight=mass*part.paired_native_support/static_cast<double>(slot.configured.size())*
                (guard.protected_by_m11_mask?4.0:1.0);
            if(!std::isfinite(target)||!std::isfinite(weight)||weight<=0.0)return {};
            out.push_back({i,j,*z,target-*part.current_candidate_z,weight,binding.scale,
                guard.protected_by_m11_mask?std::optional{guard}:std::nullopt});
        }
    }
    return out.empty()?std::nullopt:std::optional{std::move(out)};
}
// Use the very same M11 interval geometry for predicted Tonal cells.
// Penalize only additional excess beyond the independently measured
// Fixed observation; this proxy is NOT an M11 qualification result.
[[nodiscard]] inline std::optional<double> predictive_tonal_guard_excess(
    const TonalPredictionCell& cell,double predicted_z) {
    if(!cell.guard)return 0.0;
    auto projected=*cell.guard;
    const auto fixed_excess=m11_frozen::protected_v1_excess(projected);
    projected.candidate_z+=predicted_z-cell.baseline;
    const auto candidate_excess=m11_frozen::protected_v1_excess(projected);
    if(!fixed_excess||!candidate_excess||!std::isfinite(projected.artistic_soft_margin)||
       projected.artistic_soft_margin<0.0)return {};
    return std::max(0.0,*candidate_excess-std::max(*fixed_excess,projected.artistic_soft_margin));
}
// Worst normalized predicted protected excursion, separate from the
// average Tonal loss. Used to select a conservative hypothesis only.
[[nodiscard]] inline std::optional<double> predictive_tonal_max_guard_excess(
    std::span<const TonalPredictionCell> target,const PredictedM20Tonal& prediction) {
    if(target.empty())return {};
    double maximum=0.0;
    for(const auto& cell:target){
        if(!cell.guard)continue;
        const auto z=predicted_tonal_cell(prediction,cell.binding,cell.component);
        if(!z||!std::isfinite(*z)||!std::isfinite(cell.scale)||cell.scale<=0.0)return {};
        const auto excess=predictive_tonal_guard_excess(cell,*z);
        if(!excess)return {};
        const auto normalized=*excess/cell.scale;
        if(!std::isfinite(normalized))return {};
        maximum=std::max(maximum,normalized);
    }
    return maximum;
}
[[nodiscard]] inline std::optional<double> predictive_tonal_loss(
    std::span<const TonalPredictionCell> target,const PredictedM20Tonal& prediction) {
    if(target.empty())return {};
    double sum=0.0,weight=0.0;
    for(const auto& cell:target){
        const auto z=predicted_tonal_cell(prediction,cell.binding,cell.component);
        if(!z||!std::isfinite(*z)||!std::isfinite(cell.scale)||cell.scale<=0.0||
           !std::isfinite(cell.weight)||cell.weight<=0.0)return {};
        const double r=(*z-cell.baseline-cell.target)/cell.scale;
        const auto excess=predictive_tonal_guard_excess(cell,*z);
        if(!excess)return {};
        const auto normalized_excess=*excess/cell.scale;
        sum+=cell.weight*2.0*(std::hypot(1.0,r)-1.0);
        // A single predicted protected regression must not disappear
        // inside the average of many improving 1/12-octave cells.
        sum+=16.0*normalized_excess*normalized_excess;
        weight+=cell.weight;
    }
    if(!std::isfinite(sum)||!std::isfinite(weight)||weight<=0.0)return {};
    return sum/weight;
}
} // namespace rgsml::app::l3_automatch::canonical
