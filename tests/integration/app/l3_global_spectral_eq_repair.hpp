#pragma once
#include "l3_global_spectral_eq_fit.hpp"
#include "internal/l3_canonical_native_qualification.hpp"
#include <rgsml/dsp/stereo_ms_parameters.hpp>

namespace rgsml::tests::known_solution::global_eq {
// D2-R diagnostic only. The actual native parent supplies the
// three independently measured low-end width ratios. This is a
// bounded compensation proposal, not a crossover-response proof.
[[nodiscard]] inline std::optional<dsp::StereoMsParameters> low_end_repair(
    const can::NativeDraftQualification& parent) {
    using namespace a::m11_frozen;
    if(!parent.safety.stereo||!parent.safety.stereo_raw||
       parent.safety.stereo->reason!=NativeStereoSafetyReason::forbidden_low_end_widening)return {};
    const auto& raw=*parent.safety.stereo_raw;
    if(!raw.exact_current_source_candidate_and_canonical_safety_revision||
       !raw.source_and_candidate_stereo||!raw.no_forbidden_decorrelation_or_haas)return {};
    constexpr std::array<double,3> cutoff{120.0,200.0,300.0};
    double ratio=1.0,fc=0.0;
    for(std::size_t i=0;i<3U;++i){
        const auto p=raw.prepared_low_end_width[i],c=raw.candidate_low_end_width[i];
        if(!p||!c||!std::isfinite(*p)||!std::isfinite(*c)||*p<0.0||*c<0.0)return {};
        if(raw.prepared_low_end_exact_zero_side[i]&&*c!=0.0)return {};
        if(*c-*p>(std::max)(1e-9,(std::min)(0.003,0.02*(*p)))){
            if(*p<=0.0||*c<=0.0)return {};
            ratio=(std::min)(ratio,*p/(*c));fc=cutoff[i];
        }
    }
    if(fc==0.0||ratio>=1.0)return {};
    // Allow crossover transition and measurement drift; keep broadband
    // Mid and Side gains neutral. Recheck all raw gates on rendered PCM.
    const double percent=100.0*(std::clamp)(0.90*ratio,0.0,1.0);
    const auto p=dsp::StereoMsParameters::create(0.0,0.0,false,
        dsp::MonoBassMode::LR24,fc,percent);
    return p?std::optional{*p.value()}:std::nullopt;
}

// Approximate measured movement back toward the immutable Fixed.
// Use the original protected interval and reserve half its artistic
// margin in this proposal ONLY. Actual native protection is unchanged.
[[nodiscard]] inline std::optional<double> protected_backoff(
    const can::NativeDraftQualification& parent) {
    if(!parent.protection_shadow)return {};
    const auto& rows=parent.protection_shadow->rows;
    if(rows.empty())return {};
    const auto pass=[&](double factor){
        for(const auto& row:rows){
            auto g=row.guard;
            if(!g.protected_by_m11_mask)continue;
            g.candidate_z=g.fixed_z+factor*(g.candidate_z-g.fixed_z);
            g.artistic_soft_margin*=0.5;
            if(!a::m11_frozen::verify_frozen_protected_no_regression(
                std::span<const a::m11_frozen::ProtectedComponent>{&g,1},true,true).is_admissible())return false;
        }
        return true;
    };
    if(pass(1.0))return 1.0;
    if(!pass(0.0))return {};
    double lo=0.0,hi=1.0;
    for(unsigned i=0;i<24U;++i){
        const double mid=(lo+hi)*0.5;
        if(pass(mid))lo=mid;else hi=mid;
    }
    // Interpolation is not a prediction of the nonlinear native
    // descriptors. Never claim that it grants protected admission.
    return lo>=0.05?std::optional{lo}:std::nullopt;
}
[[nodiscard]] inline std::optional<std::vector<dsp::ParametricEqParameters>> scaled_cascade(
    const Fit& fit,double factor) {
    if(!std::isfinite(factor)||factor<=0.0||factor>1.0)return {};
    std::vector<dsp::ParametricEqParameters> blocks;
    for(const auto& eq:fit.blocks){
        std::vector<dsp::EqBandParameters> bands;
        for(const auto& band:eq.bands()){
            const auto* bell=std::get_if<dsp::BellPayload>(&band.payload());
            if(!bell||band.routing()!=dsp::EqRouting::STEREO)return {};
            auto p=*bell;p.gain_db*=factor;
            const auto next=dsp::EqBandParameters::create(band.band_id(),band.enabled(),
                band.filter_type(),band.routing(),p);
            if(!next)return {};
            bands.push_back(*next.value());
        }
        const auto block=dsp::ParametricEqParameters::create(std::move(bands));
        if(!block)return {};
        blocks.push_back(*block.value());
    }
    return blocks;
}
[[nodiscard]] inline std::optional<double> cascade_energy_db(
    const a::m11_frozen::NativeFixedPopulation& fixed,
    std::span<const dsp::ParametricEqParameters> blocks) {
    if(!fixed.measured_fixed_tonal_spectrum||!fixed.original_definition_authority||blocks.empty())return {};
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    const auto& defs=*fixed.original_definition_authority;
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto zero=can::predict_m20_tonal(source,common,floor,grid);
    const auto rate=core::SampleRate::create(source.sample_rate_hz);
    if(!zero||!rate||source.mean_linear_psd.size()<3U)return {};
    const double fs=static_cast<double>(source.sample_rate_hz);
    const double df=fs/static_cast<double>(2U*(source.mean_linear_psd.size()-1U));
    std::vector<double> hz;
    for(std::size_t k=0;k<source.mean_linear_psd.size();++k){
        const double f=static_cast<double>(k)*df;
        if(f-df/2.0>=common.high_hz)break;
        hz.push_back((std::min)(f,0.45*fs));
    }
    std::vector<double> db(hz.size(),0.0);
    for(const auto& eq:blocks){
        const auto response=dsp::evaluate_parametric_eq_response(eq,hz,*rate.value());
        if(!response||response.value()->size()!=db.size())return {};
        for(std::size_t k=0;k<db.size();++k)db[k]+=(*response.value())[k].magnitude_db;
    }
    auto shaped=source;
    for(std::size_t k=0;k<db.size();++k){
        const double power=std::pow(10.0,db[k]/10.0);
        if(!std::isfinite(power)||power<=0.0)return {};
        shaped.mean_linear_psd[k]*=power;
    }
    const auto predicted=can::predict_m20_tonal(shaped,common,floor,grid);
    if(!predicted||!(predicted->common_energy>0.0)||!(zero->common_energy>0.0))return {};
    const double delta=10.0*std::log10(predicted->common_energy/zero->common_energy);
    return std::isfinite(delta)?std::optional{delta}:std::nullopt;
}
} // namespace rgsml::tests::known_solution::global_eq
