#pragma once
// Mission C: test-only full-resource energy geometry and analytical M/S
// alternatives. Neither the ideal geometry nor this test grants admission.
#include "l3_known_solution_generator.hpp"
#include "internal/l3_m09_native_fixed_seed_geometry.hpp"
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
// Mission D: one predeclared coordinated broadband + low-Side shelf
// proposal. High-band target and shelf position are native S03/grid
// readings; S05 supplies current low-band evidence. No admission here.
struct SpectralStereoSeed final {
    StereoEnergySeed broadband;
    dsp::ParametricEqParameters side_eq;
    double center_hz{},shelf_db{},high_residual_db{};
    std::size_t supported_high_cells{};
};
[[nodiscard]] inline std::optional<SpectralStereoSeed> spectral_stereo_seed(
    const app::l3_automatch::m11_frozen::NativeFixedPopulation& fixed,
    const app::l3_automatch::m08_frozen::AmountConfig& amount,
    const app::l3_automatch::m09_frozen::NativeFixedSeedGeometry& geometry,
    double w,double target){
    namespace a=app::l3_automatch;
    if(!(w>0.0&&target>w)||geometry.side.empty())return {};
    const a::m08_frozen::AuthenticatedPairSlot* bands=nullptr;
    const a::m08_frozen::AuthenticatedPairSlot* low=nullptr;
    for(const auto& slot:fixed.measured_fixed){
        if(slot.binding_id=="rgsml.reference-match.binding.stereo.s03")bands=&slot;
        if(slot.binding_id=="rgsml.reference-match.binding.stereo.s05")low=&slot;
    }
    if(!bands||!low||bands->configured.size()!=geometry.side.size()||low->configured.size()!=3U)return {};
    for(std::size_t i=0;i<3U;++i){
        const auto& c=low->configured[i];
        if(!c.current_valid||!c.candidate_native.value||!std::isfinite(*c.candidate_native.value)||
           *c.candidate_native.value<=0.0||c.candidate_native.selector!=std::to_string(i==0?80:i==1?120:200))return {};
    }
    double weight=0.0,sum=0.0,center=0.0;
    std::size_t count=0;
    for(std::size_t i=0;i<geometry.side.size();++i){
        const auto& g=geometry.side[i];
        const auto& p=bands->configured[i];
        // One conservative transition above four times the highest
        // protected bass cutoff; no retuning after observing a veto.
        if(g.low_hz<800.0||g.high_hz>geometry.common_high||
           g.low_hz<geometry.common_low||!p.current_valid||p.paired_native_support<=0.0)continue;
        if(p.candidate_native.selector!=std::to_string(g.canonical_index)||
           !p.current_candidate_z||p.candidate_native.endpoint!=a::m08_frozen::Endpoint::ordinary)return {};
        const auto desired=a::m08_frozen::desired_for_component(amount,2,p.prepared,p.reference);
        if(!desired.value||desired.value->endpoint!=a::m08_frozen::Endpoint::ordinary)return {};
        const auto delta=20.0*std::log10(2.0)*(desired.value->constraint_adjusted_z.value_or(desired.value->desired_z)-*p.current_candidate_z);
        if(!std::isfinite(delta)||!std::isfinite(p.paired_native_support))return {};
        if(center==0.0)center=g.center_hz;
        sum+=delta*p.paired_native_support;weight+=p.paired_native_support;++count;
    }
    if(count<3U||!(weight>0.0)||!(sum>0.0))return {};
    const double high=sum/weight;
    const double k=(std::min)(target/w,std::pow(10.0,high/20.0));
    const auto seed=stereo_energy_seed(w,w*k,true);
    if(!seed||seed->mute||!(seed->side_db>seed->mid_db))return {};
    // 0.1 dB proposal reserve, not a change to the M11 tolerance.
    const double db=-(seed->side_db-seed->mid_db)-0.1;
    if(!std::isfinite(db)||db< -3.0||db>=0.0)return {};
    const auto id=core::Uuid::parse("e9500000-0000-4000-8000-000000000001");
    if(!id)return {};
    const auto band=dsp::EqBandParameters::create(*id.value(),true,dsp::EqFilterType::LOW_SHELF,
        dsp::EqRouting::SIDE,dsp::ShelfPayload{center,db,1.0});
    if(!band)return {};
    const auto eq=dsp::ParametricEqParameters::create({*band.value()});
    if(!eq)return {};
    return SpectralStereoSeed{*seed,*eq.value(),center,db,high,count};
}
} // namespace rgsml::tests::known_solution
