#pragma once
#include "l3_m09_native_eq_atom.hpp"
#include <algorithm>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// Research proxy only. Fit an already authorized stereo seed on its
// exact T01 support; optional local geometry research retains IDs and bands.
struct TonalRefitResult final {
    dsp::ParametricEqParameters payload;
    double initial_proxy_cost{}, final_proxy_cost{};
    std::size_t accepted_moves{};
    std::size_t geometry_moves{};
    double gain_only_proxy_cost{};
};
[[nodiscard]] inline std::optional<TonalRefitResult> refit_tonal_seed(
    const dsp::ParametricEqParameters& initial,
    std::span<const m09_frozen::NativeEqFitCell> cells,core::SampleRate rate,bool refine_geometry=false) {
    if(cells.empty()||initial.bands().empty()||initial.bands().size()>6U)return {};
    std::vector<double> frequencies;
    double mass=0.0;
    for(const auto& c:cells) {
        if(!std::isfinite(c.frequency_hz)||c.frequency_hz<20.0||
           c.frequency_hz>std::min(20000.0,0.45*static_cast<double>(rate.value()))||
           !std::isfinite(c.residual_db)||!std::isfinite(c.frozen_normalized_weight)||
           c.frozen_normalized_weight<=0.0||(c.protected_cell&&c.residual_db!=0.0))return {};
        frequencies.push_back(c.frequency_hz);
        mass+=c.frozen_normalized_weight*(c.protected_cell?4.0:1.0);
    }
    if(!std::isfinite(mass)||mass<=0.0)return {};
    // T01 is a power fraction, not an absolute level. Use the actual
    // Fixed energy distribution when available. Unobserved band mass is
    // held unchanged in this proxy; native M11/M16 remain independent.
    const bool has_energy=std::all_of(cells.begin(),cells.end(),
        [](const auto& c){return c.fixed_power_fraction_db.has_value();});
    if(!has_energy&&std::any_of(cells.begin(),cells.end(),
        [](const auto& c){return c.fixed_power_fraction_db.has_value();}))return {};
    std::vector<double> energy;
    double remainder=0.0;
    if(has_energy) {
        double sum=0.0;
        for(const auto& c:cells) {
            const double db=*c.fixed_power_fraction_db;
            if(!std::isfinite(db)||db>1e-8)return {};
            const double p=std::pow(10.0,db/10.0);
            if(!std::isfinite(p)||p<=0.0)return {};
            energy.push_back(p);sum+=p;
        }
        if(!std::isfinite(sum)||sum<=0.0||sum>1.0+1e-6)return {};
        if(sum>1.0)for(auto& p:energy)p/=sum;
        remainder=std::max(0.0,1.0-sum);
    }
    const auto gain=[](const dsp::EqBandParameters& band)->std::optional<double>{
        if(!band.enabled()||band.routing()!=dsp::EqRouting::STEREO)return {};
        if(const auto* b=std::get_if<dsp::BellPayload>(&band.payload()))return b->gain_db;
        if(const auto* s=std::get_if<dsp::ShelfPayload>(&band.payload()))return s->gain_db;
        return {};
    };
    // Each unchanged band response is reused across coordinate probes.
    // Cache is local to this exact cell population and native rate.
    struct ResponseCacheEntry final {
        dsp::EqBandParameters band;
        std::vector<double> response;
    };
    std::vector<ResponseCacheEntry> cache;
    const auto response_for=[&](const dsp::EqBandParameters& band)->const std::vector<double>* {
        const auto found=std::find_if(cache.begin(),cache.end(),
            [&](const auto& entry){return entry.band==band;});
        if(found!=cache.end())return &found->response;
        const auto curve=dsp::evaluate_band_response(band,frequencies,rate);
        if(!curve||curve.value()->size()!=cells.size())return nullptr;
        std::vector<double> values;
        values.reserve(cells.size());
        for(const auto& point:*curve.value()) {
            if(!std::isfinite(point.magnitude_db))return nullptr;
            values.push_back(point.magnitude_db);
        }
        cache.push_back({band,std::move(values)});
        return &cache.back().response;
    };
    const auto score=[&](const std::vector<dsp::EqBandParameters>& bands)->std::optional<double>{
        std::vector<double> response(cells.size(),0.0);
        double penalty=0.0;
        for(const auto& band:bands) {
            const auto g=gain(band);
            if(!g||!std::isfinite(*g)||std::abs(*g)>3.0)return {};
            penalty+=0.01*(*g)*(*g);
            const auto* curve=response_for(band);
            if(!curve)return {};
            for(std::size_t i=0;i<cells.size();++i)response[i]+=(*curve)[i];
        }
        // T01 is a normalized shape: a common response offset is not
        // tonal correction. Estimate it on the same supported cells.
        double offset=0.0;
        if(has_energy) {
            double total=remainder;
            for(std::size_t i=0;i<cells.size();++i)
                total+=energy[i]*std::pow(10.0,response[i]/10.0);
            if(!std::isfinite(total)||total<=0.0)return {};
            offset=10.0*std::log10(total);
        }else {
            for(std::size_t i=0;i<cells.size();++i)
                offset+=cells[i].frozen_normalized_weight*(cells[i].protected_cell?4.0:1.0)*
                    (response[i]-cells[i].residual_db)/mass;
        }
        double loss=penalty;
        for(std::size_t i=0;i<cells.size();++i) {
            const double r=response[i]-offset-cells[i].residual_db;
            loss+=cells[i].frozen_normalized_weight*(cells[i].protected_cell?4.0:1.0)*
                (2.0*(std::hypot(1.0,r)-1.0))/mass;
        }
        if(!std::isfinite(loss))return {};
        return loss;
    };
    auto bands=initial.bands();
    const auto first=score(bands);
    if(!first)return {};
    double best=*first;
    std::size_t accepted=0U;
    for(const double step:{1.0,0.5,0.25}) {
        for(std::size_t i=0;i<bands.size();++i) {
            const auto g=gain(bands[i]);if(!g)return {};
            auto selected=bands[i];
            double selected_score=best;
            for(const double direction:{-1.0,1.0}) {
                const double value=std::clamp(*g+direction*step,-3.0,3.0);
                if(value==*g)continue;
                auto payload=bands[i].payload();
                if(auto* b=std::get_if<dsp::BellPayload>(&payload))b->gain_db=value;
                else if(auto* s=std::get_if<dsp::ShelfPayload>(&payload))s->gain_db=value;
                else return {};
                const auto changed=dsp::EqBandParameters::create(bands[i].band_id(),true,
                    bands[i].filter_type(),bands[i].routing(),std::move(payload));
                if(!changed)return {};
                auto trial=bands;trial[i]=*changed.value();
                const auto cost=score(trial);if(!cost)return {};
                if(*cost+1e-12<selected_score){selected=*changed.value();selected_score=*cost;}
            }
            if(selected_score<best){bands[i]=std::move(selected);best=selected_score;++accepted;}
        }
    }
    // Separate opt-in research phase: start from the gain-only fit,
    // permit local geometry moves, retain IDs and routing, and never
    // worsen the exact same proxy. Not enabled by the existing refit arm.
    const double gain_only_cost=best;
    std::size_t geometry_moves=0U;
    if(refine_geometry)for(const double octaves:{0.25,0.125}) {
        for(std::size_t i=0;i<bands.size();++i) {
            for(const bool adjust_q:{false,true}) {
                auto selected=bands[i];
                double selected_score=best;
                for(const double direction:{-1.0,1.0}) {
                    auto p=bands[i].payload();
                    const auto anchor=initial.bands()[i].payload();
                    const auto move_frequency=[&](double value,double origin) {
                        const double lower=(std::max)(20.0,origin/std::sqrt(2.0));
                        const double upper=(std::min)({20000.0,0.45*static_cast<double>(rate.value()),origin*std::sqrt(2.0)});
                        return lower<=upper?std::clamp(value*std::exp2(direction*octaves),lower,upper):value;
                    };
                    if(auto* bell=std::get_if<dsp::BellPayload>(&p)) {
                        const auto& original=std::get<dsp::BellPayload>(anchor);
                        if(adjust_q) {
                            const double lower=(std::max)(0.1,original.q/2.0);
                            const double upper=(std::min)(1.5,original.q*2.0);
                            if(lower>upper)continue;
                            bell->q=std::clamp(bell->q*std::exp2(direction*octaves*2.0),lower,upper);
                        }else bell->frequency_hz=move_frequency(bell->frequency_hz,original.frequency_hz);
                    }else if(auto* shelf=std::get_if<dsp::ShelfPayload>(&p)) {
                        if(adjust_q)continue;
                        shelf->frequency_hz=move_frequency(shelf->frequency_hz,std::get<dsp::ShelfPayload>(anchor).frequency_hz);
                    }else continue;
                    if(p==bands[i].payload())continue;
                    const auto next=dsp::EqBandParameters::create(bands[i].band_id(),true,
                        bands[i].filter_type(),bands[i].routing(),std::move(p));
                    if(!next)continue;
                    auto trial=bands;trial[i]=*next.value();
                    const auto cost=score(trial);if(!cost)return {};
                    if(*cost+1e-12<selected_score){selected=*next.value();selected_score=*cost;}
                }
                if(selected_score<best){bands[i]=std::move(selected);best=selected_score;++geometry_moves;}
            }
        }
    }
    auto payload=dsp::ParametricEqParameters::create(std::move(bands));
    if(!payload)return {};
    return TonalRefitResult{std::move(*payload.value()),*first,best,accepted,geometry_moves,gain_only_cost};
}
} // namespace rgsml::app::l3_automatch::canonical
