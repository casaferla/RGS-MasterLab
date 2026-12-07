#pragma once
#include "l3_canonical_m20_tonal_prediction.hpp"
#include "l3_m09_native_eq_atom.hpp"
#include <atomic>
#include <limits>

namespace rgsml::app::l3_automatch::canonical {
// D2 bounded global refit on the owner's existing native dictionary.
// No new identity, DSP schema, render budget or safety authority.
// Low-frequency response flatness is a conservative PROPOSAL heuristic,
// NOT an estimate of actual Stereo width or an admission decision.
[[nodiscard]] inline std::optional<double> global_tonal_low_ripple(
    const dsp::ParametricEqParameters& eq,core::SampleRate rate) {
    constexpr std::array<double,8> hz{0.,20.,40.,60.,80.,120.,160.,200.};
    const auto response=dsp::evaluate_parametric_eq_response(eq,hz,rate);
    if(!response||response.value()->size()!=hz.size())return {};
    double lo=std::numeric_limits<double>::infinity(),hi=-lo;
    for(const auto& p:*response.value()){
        if(!std::isfinite(p.magnitude_db))return {};
        lo=(std::min)(lo,p.magnitude_db);hi=(std::max)(hi,p.magnitude_db);
    }
    return hi-lo;
}
[[nodiscard]] inline std::optional<dsp::ParametricEqParameters> fit_global_tonal_seed(
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    std::span<const m09_frozen::NativeEqAtom> dictionary,std::size_t cap,
    const std::atomic<bool>* cancellation=nullptr) {
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!cap||cap>6U||!fixed.measured_fixed_tonal_spectrum||
       !fixed.original_definition_authority)return {};
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    const auto& defs=*fixed.original_definition_authority;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto zero=predict_m20_tonal(source,common,floor,grid);
    const auto targets=zero?tonal_prediction_targets(fixed,amount,*zero):std::nullopt;
    const auto zeroLoss=targets?predictive_tonal_loss(*targets,*zero):std::nullopt;
    const auto rate=core::SampleRate::create(source.sample_rate_hz);
    if(!zeroLoss||!rate||!targets)return {};
    // The full M20 target remains in the loss, including protected and
    // low bands. Start from broadly distributed supported bell centers
    // above the largest protected bass cutoff; retain the ordinary
    // native seeds for corrections that need different geometry.
    using Atom=m09_frozen::NativeEqAtom;
    std::vector<const Atom*> centers;
    for(const auto& atom:dictionary){
        if(atom.filter!=m09_frozen::AtomFilter::bell||atom.q_or_slope!=1.4||
           atom.frequency_hz<200.0||atom.frequency_hz<common.low_hz||
           atom.frequency_hz>common.high_hz||atom.band_id.is_nil())continue;
        if(!std::isfinite(atom.frequency_hz))return {};
        centers.push_back(&atom);
    }
    std::sort(centers.begin(),centers.end(),[](auto x,auto y){return x->frequency_hz<y->frequency_hz;});
    if(centers.empty())return {};
    cap=(std::min)(cap,centers.size());
    std::vector<const Atom*> selected;
    for(std::size_t i=0;i<cap;++i)
        selected.push_back(centers[cap==1U?centers.size()/2U:i*(centers.size()-1U)/(cap-1U)]);
    std::vector<double> gains(cap,0.0);
    const auto make=[&](const std::vector<const Atom*>& atoms,const std::vector<double>& values)
        ->std::optional<dsp::ParametricEqParameters>{
        std::vector<dsp::EqBandParameters> bands;
        for(std::size_t i=0;i<atoms.size();++i){
            if(values[i]==0.0)continue;
            const auto& a=*atoms[i];
            const auto band=dsp::EqBandParameters::create(a.band_id,true,dsp::EqFilterType::BELL,
                dsp::EqRouting::STEREO,dsp::BellPayload{a.frequency_hz,values[i],a.q_or_slope});
            if(!band)return {};
            bands.push_back(*band.value());
        }
        if(bands.empty())return {};
        const auto eq=dsp::ParametricEqParameters::create(std::move(bands));
        return eq?std::optional{*eq.value()}:std::nullopt;
    };
    double best=*zeroLoss;
    std::optional<dsp::ParametricEqParameters> result;
    const auto consider=[&](const std::vector<const Atom*>& atoms,const std::vector<double>& values){
        if(stopped())return;
        const auto eq=make(atoms,values);
        if(!eq)return;
        const auto ripple=global_tonal_low_ripple(*eq,*rate.value());
        // Proposal-only flatness bound. Equal L/R response is not enough
        // to guarantee low-end width after filtering; actual M11 remains.
        if(!ripple||*ripple>0.10)return;
        const auto pred=predict_m20_tonal(source,common,floor,grid,&*eq);
        if(!pred)return;
        const auto loss=predictive_tonal_loss(*targets,*pred);
        const auto excess=predictive_tonal_max_guard_excess(*targets,*pred);
        if(!loss||!excess||*excess>1e-9)return;
        double regularizer=0.0;
        for(double g:values)regularizer+=0.0001*std::abs(g);
        const double cost=*loss+regularizer;
        if(cost+1e-12>=best)return;
        best=cost;selected=atoms;gains=values;result=*eq;
    };
    const auto sweep=[&](double step){
        for(std::size_t i=0;i<cap;++i){
            if(stopped())return;
            const auto anchor=gains[i];
            for(double sign:{-1.0,1.0}){
                auto values=gains;
                values[i]=(std::clamp)(anchor+sign*step,-3.0,3.0);
                if(values[i]!=gains[i])consider(selected,values);
            }
        }
    };
    for(double step:{2.0,1.0,0.5,0.25})sweep(step);
    // Geometry moves remain on the allocated dictionary; every other
    // band's response is included in the global loss. No fabricated
    // frequency interval or UUID borrowed from another geometry.
    for(std::size_t i=0;i<cap;++i){
        if(stopped())return {};
        if(gains[i]==0.0)continue;
        const auto anchor=selected[i];
        for(double shape:{0.707,1.0,1.4}){
            const auto found=std::find_if(dictionary.begin(),dictionary.end(),[&](const auto& a){
                return a.filter==m09_frozen::AtomFilter::bell&&a.frequency_hz==anchor->frequency_hz&&a.q_or_slope==shape;
            });
            if(found==dictionary.end()||&*found==selected[i])continue;
            auto atoms=selected;atoms[i]=&*found;consider(atoms,gains);
        }
        for(double sign:{-1.0,1.0}){
            const double targetHz=anchor->frequency_hz*std::exp2(sign/12.0);
            const auto found=std::find_if(dictionary.begin(),dictionary.end(),[&](const auto& a){
                return a.filter==m09_frozen::AtomFilter::bell&&a.q_or_slope==anchor->q_or_slope&&
                    a.frequency_hz>=200.0&&std::abs(std::log2(a.frequency_hz/targetHz))<1e-9;
            });
            if(found==dictionary.end()||std::find(selected.begin(),selected.end(),&*found)!=selected.end())continue;
            auto atoms=selected;atoms[i]=&*found;consider(atoms,gains);
        }
    }
    for(double step:{0.5,0.25,0.125})sweep(step);
    return stopped()?std::nullopt:result;
}
} // namespace rgsml::app::l3_automatch::canonical
