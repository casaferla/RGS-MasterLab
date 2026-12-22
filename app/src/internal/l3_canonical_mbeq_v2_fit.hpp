#pragma once
// V2 MBEQ-specific, bounded whole-curve prediction ported from D2.
// This produces a typed hypothesis only; no PCM or admission authority.
#include "l3_canonical_m20_tonal_prediction.hpp"
#include "l3_m10_original_definition_authority.hpp"
#include <rgsml/dsp/multiband_eq_parameters.hpp>
#include <atomic>
#include <span>
#include <set>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <vector>

namespace rgsml::app::l3_automatch::canonical::mbeq_v2 {
namespace can=rgsml::app::l3_automatch::canonical;
namespace a=rgsml::app::l3_automatch;
struct Band final {
    core::Uuid id;
    double hz{},gain{},q{};
};
[[nodiscard]] inline auto payload(const Band& b){
    return dsp::EqBandParameters::create(b.id,true,dsp::EqFilterType::BELL,
        dsp::EqRouting::STEREO,dsp::BellPayload{b.hz,b.gain,b.q});
}
enum class FitGeometry { legacy_bass_flat, multiscale };
struct Fit final {
    std::size_t cap{},evaluations{};
    std::optional<dsp::MultiBandEqParameters> payload;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
    double zero_loss{},loss{},penalty{},energy_delta_db{},guard_excess{};
    long long elapsed_ms{};
};
[[nodiscard]] inline std::optional<Fit> fit(
    const a::m11_frozen::NativeFixedPopulation& fixed,
    const a::m08_frozen::AmountConfig& amount,std::span<const core::Uuid> owner_band_ids,
    const std::atomic<bool>* cancellation=nullptr,
    FitGeometry geometry=FitGeometry::legacy_bass_flat){
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto cap=owner_band_ids.size();
    const bool conservative=geometry==FitGeometry::legacy_bass_flat;
    constexpr double gainLimit=3.0;
    if(stopped()||cap==0U||cap>32U)return {};
    std::set<core::Uuid> unique;
    for(const auto& id:owner_band_ids)if(id.is_nil()||!unique.insert(id).second)return {};
    if(!fixed.measured_fixed_tonal_spectrum||!fixed.original_definition_authority||
       fixed.exact_definition_authority_content.empty()||
       a::m10_frozen::exact_original_native_definition_content(*fixed.original_definition_authority)!=fixed.exact_definition_authority_content)return {};
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    const auto& defs=*fixed.original_definition_authority;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto zero=can::predict_m20_tonal(source,common,floor,grid);
    if(!zero)return {};
    const auto targets=can::tonal_prediction_targets(fixed,amount,*zero);
    if(!targets)return {};
    const auto zeroLoss=can::predictive_tonal_loss(*targets,*zero);
    const auto rate=core::SampleRate::create(source.sample_rate_hz);
    if(!zeroLoss||!rate||source.mean_linear_psd.size()<3U)return {};
    const auto started=std::chrono::steady_clock::now();
    const double fs=static_cast<double>(source.sample_rate_hz);
    const double df=fs/static_cast<double>(2U*(source.mean_linear_psd.size()-1U));
    std::vector<double> frequencies;
    for(std::size_t k=0;k<source.mean_linear_psd.size();++k){
        const auto hz=static_cast<double>(k)*df;
        if(hz-df/2.0>=common.high_hz)break;
        frequencies.push_back((std::min)(hz,0.45*fs));
    }
    if(frequencies.empty())return {};
    std::vector<double> centers;
    for(std::size_t i=0;i<grid.size();++i)
        if(zero->t01_db[i]&&grid[i].center_hz>=common.low_hz&&grid[i].center_hz<=common.high_hz&&
           (!conservative||grid[i].center_hz>=200.0))
            centers.push_back(grid[i].center_hz);
    if(centers.size()<cap)return {};
    // Residual module capacity can be any integer 1..32. The original
    // unrestricted 6/24/32 fits retain the same spacing and initialization.
    std::vector<Band> bands;
    if(cap==1U){
        // Pick the strongest weighted corrective T01 residual, never
        // a protected cell; the full M20 objective still decides gains.
        std::optional<double> hz;
        double priority=0.0;
        for(const auto& cell:*targets){
            if(cell.binding!=0U||cell.guard||cell.component>=grid.size())continue;
            const auto f=grid[cell.component].center_hz;
            if(std::find(centers.begin(),centers.end(),f)==centers.end()||cell.scale<=0.0)continue;
            const auto p=cell.weight*std::abs(cell.target/cell.scale);
            if(std::isfinite(p)&&p>priority){hz=f;priority=p;}
        }
        if(!hz)return {};
        bands.push_back({owner_band_ids.front(),*hz,0.0,1.4});
    }else{
        const double spacing=std::log2(centers.back()/centers.front())/static_cast<double>(cap-1U);
        const double q=(std::clamp)(1.0/(2.0*std::sinh(std::log(2.0)*spacing/2.0)),0.35,4.0);
        for(std::size_t i=0;i<cap;++i)
            bands.push_back({owner_band_ids[i],centers[i*(centers.size()-1U)/(cap-1U)],0.0,
                conservative?q:(i%4U==0U?(std::max)(0.35,q*0.5):q)});
    }
    std::vector<double> cascade(frequencies.size(),0.0);
    std::vector<std::vector<double>> response(cap,cascade);
    const std::vector<double> bassHz{0.,20.,40.,60.,80.,100.,120.,160.,200.};
    std::vector<double> bass(bassHz.size(),0.0);
    std::vector<std::vector<double>> bassResponse(cap,bass);
    auto evaluate=[&](const std::vector<double>& db){
        auto shaped=source;
        for(std::size_t k=0;k<db.size();++k){
            const auto power=std::pow(10.0,db[k]/10.0);
            if(!std::isfinite(power)||power<=0.0)return std::optional<can::PredictedM20Tonal>{};
            shaped.mean_linear_psd[k]*=power;
        }
        return can::predict_m20_tonal(shaped,common,floor,grid);
    };
    double best=*zeroLoss,penalty=0.0;
    std::size_t evaluations=0;
    // Complexity regularization is a diagnostic proxy choice, not a
    // publication threshold. Report the unpenalized loss separately.
    constexpr double lambda=0.0001;
    auto try_band=[&](std::size_t index,const Band& trial){
        if(stopped())return;
        const auto p=payload(trial);
        if(!p)return;
        const auto r=dsp::evaluate_band_response(*p.value(),frequencies,*rate.value());
        if(!r||r.value()->size()!=cascade.size())return;
        auto next=cascade;
        std::vector<double> fresh;
        fresh.reserve(next.size());
        for(std::size_t k=0;k<next.size();++k){
            const double v=(*r.value())[k].magnitude_db;
            if(!std::isfinite(v))return;
            fresh.push_back(v);
            next[k]+=v-response[index][k];
        }
        auto bassNext=bass;
        std::vector<double> bassFresh;
        if(conservative){
            const auto low=dsp::evaluate_band_response(*p.value(),bassHz,*rate.value());
            if(!low||low.value()->size()!=bass.size())return;
            for(std::size_t k=0;k<bass.size();++k){
                const double v=(*low.value())[k].magnitude_db;
                if(!std::isfinite(v))return;
                bassFresh.push_back(v);
                bassNext[k]+=v-bassResponse[index][k];
            }
            const auto bounds=std::minmax_element(bassNext.begin(),bassNext.end());
            // A proposed response constraint only, not a stereo gate.
            if(*bounds.second-*bounds.first>0.10)return;
        }
        const auto pred=evaluate(next);
        ++evaluations;
        if(!pred)return;
        // All geometries retain the same full predicted tonal guard.
        const auto excess=can::predictive_tonal_max_guard_excess(*targets,*pred);
        if(!excess||*excess>1e-9)return;
        const auto loss=can::predictive_tonal_loss(*targets,*pred);
        const double nextPenalty=penalty+lambda*(std::abs(trial.gain)-std::abs(bands[index].gain));
        if(!loss||!std::isfinite(nextPenalty)||*loss+nextPenalty+1e-12>=best+penalty)return;
        best=*loss;penalty=nextPenalty;
        bands[index]=trial;response[index]=std::move(fresh);cascade=std::move(next);
        if(conservative){bass=std::move(bassNext);bassResponse[index]=std::move(bassFresh);}
    };
    // Each coordinate uses the residual of the entire current cascade.
    // Revisit ALL gains, then bounded local center and Q refinements,
    // then refit gains again. No audio rendering in the optimizer.
    const auto sweep=[&](double step){
        for(std::size_t i=0;i<bands.size();++i){
            if(stopped())return;
            const auto anchor=bands[i];
            for(double sign:{-1.0,1.0}){
                auto trial=anchor;
                trial.gain=(std::clamp)(anchor.gain+sign*step,-gainLimit,gainLimit);
                if(trial.gain!=anchor.gain)try_band(i,trial);
            }
        }
    };
    if(!conservative)sweep(gainLimit);
    for(double step:{2.0,1.0,0.5,0.25})sweep(step);
    for(std::size_t i=0;i<bands.size();++i){
        if(stopped())return {};
        if(bands[i].gain==0.0)continue;
        const auto anchor=bands[i];
        for(double sign:{-1.0,1.0}){
            auto trial=anchor;
            trial.hz=(std::clamp)(anchor.hz*std::exp2(sign/12.0),conservative?(std::max)(200.0,common.low_hz):common.low_hz,common.high_hz);
            try_band(i,trial);
            trial=anchor;
            trial.q=(std::clamp)(anchor.q*std::exp2(sign/2.0),0.35,4.0);
            try_band(i,trial);
        }
    }
    for(double step:{0.5,0.25,0.125})sweep(step);
    if(stopped())return {};
    const auto final=evaluate(cascade);
    if(!final)return {};
    const auto loss=can::predictive_tonal_loss(*targets,*final);
    const auto excess=can::predictive_tonal_max_guard_excess(*targets,*final);
    if(!loss||!excess||!(final->common_energy>0.0)||!(zero->common_energy>0.0))return {};
    Fit result;
    result.cap=cap;result.evaluations=evaluations;result.zero_loss=*zeroLoss;
    result.loss=*loss;result.penalty=penalty;result.guard_excess=*excess;
    result.energy_delta_db=10.0*std::log10(final->common_energy/zero->common_energy);
    std::vector<dsp::EqBandParameters> active;
    for(const auto& band:bands){
        if(band.gain==0.0)continue;
        const auto p=payload(band);
        if(!p)return {};
        active.push_back(*p.value());
    }
    if(!active.empty()){
        const auto eq=dsp::MultiBandEqParameters::create(std::move(active));
        if(!eq)return {};
        result.payload=*eq.value();
    }
    result.elapsed_ms=std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now()-started).count();
    return result;
}
} // namespace rgsml::app::l3_automatch::canonical::mbeq_v2
