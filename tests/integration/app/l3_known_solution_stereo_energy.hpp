#pragma once
// Mission C: test-only full-resource energy geometry and analytical M/S
// alternatives. Neither the ideal geometry nor this test grants admission.
#include "l3_known_solution_generator.hpp"
#include <algorithm>
#include <cmath>
#include <optional>

namespace rgsml::tests::known_solution {
struct StereoEnergy final {
    double mid{},side{};
    [[nodiscard]] double total()const noexcept{return mid+side;}
    [[nodiscard]] std::optional<double> width()const noexcept{
        if(!(mid>0.0)||!std::isfinite(mid)||!std::isfinite(side)||side<0.0)return {};
        const double w=std::sqrt(side/mid);
        return std::isfinite(w)?std::optional<double>{w}:std::nullopt;
    }
};
[[nodiscard]] inline std::optional<StereoEnergy> stereo_energy(audio::AudioBufferView pcm){
    if(pcm.format().channel_count()!=2U)return {};
    const auto l=pcm.channel(0),r=pcm.channel(1);
    if(!l||!r||l.value()->empty()||l.value()->size()!=r.value()->size())return {};
    long double em=0,es=0;
    for(std::size_t i=0;i<l.value()->size();++i){
        const long double a=(*l.value())[i],b=(*r.value())[i];
        if(!std::isfinite(a)||!std::isfinite(b))return {};
        const auto m=(a+b)*0.5L,s=(a-b)*0.5L;
        em+=m*m;es+=s*s;
    }
    const auto n=static_cast<long double>(l.value()->size());
    const StereoEnergy e{static_cast<double>(em/n),static_cast<double>(es/n)};
    if(!std::isfinite(e.total())||!(e.total()>0.0))return {};
    return e;
}
struct StereoEnergySeed final {double mid_db{},side_db{};bool mute{},limited{};};
[[nodiscard]] inline std::optional<StereoEnergySeed> stereo_energy_seed(double w,double target,bool neutral){
    if(!std::isfinite(w)||!std::isfinite(target)||w<0.0||target<0.0||
       (w==0.0&&target>0.0))return {};
    if(w==0.0)return StereoEnergySeed{0,0,false,false};
    const double ratioDb=target==0.0?0.0:20.0*(std::log10(target)-std::log10(w));
    const double midDb=neutral?20.0*(std::log10(std::hypot(1.0,w))-std::log10(std::hypot(1.0,target))):-ratioDb/2.0;
    const double sideDb=target==0.0?0.0:midDb+ratioDb;
    if(!std::isfinite(midDb)||!std::isfinite(sideDb))return {};
    // Same typed schema limits used by the existing M09 seed. Report
    // clamping explicitly; a clamped neutral seed is not exact neutrality.
    const double m=(std::clamp)(midDb,-12.0,12.0),s=(std::clamp)(sideDb,-3.0,1.5);
    return StereoEnergySeed{m,s,target==0.0,m!=midDb||s!=sideDb};
}
[[nodiscard]] inline bool stereo_energy_seed_contract(){
    const auto close=[](double a,double b){return std::abs(a-b)<=1e-12;};
    for(const double w:{0.2,0.5,1.0}){
        for(const double target:{w*0.9,w,w*1.1,0.0}){
            const auto v=stereo_energy_seed(w,target,true);
            if(!v||v->limited)return false;
            const double gm=std::pow(10.0,v->mid_db/20.0);
            const double gs=v->mute?0.0:std::pow(10.0,v->side_db/20.0);
            if(!close(w*gs/gm,target)||!close(gm*gm+w*w*gs*gs,1.0+w*w))return false;
        }
    }
    const auto mono=stereo_energy_seed(0.0,0.0,true);
    const auto limited=stereo_energy_seed(0.1,10.0,true);
    return mono&&!mono->mute&&mono->mid_db==0.0&&mono->side_db==0.0&&
        !stereo_energy_seed(0.0,0.1,true)&&!stereo_energy_seed(-0.1,0.2,true)&&
        !stereo_energy_seed(0.2,-0.1,true)&&limited&&limited->limited;
}
} // namespace rgsml::tests::known_solution
