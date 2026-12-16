#pragma once
#include "fixed_tonal_cascade_nomination.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Revisit existing shapes after greedy addition stalls. Distinct from
// candidate-measured IDIR: all trials are hypotheses on the original
// Fixed spectrum. No intermediate graph can reach the renderer.
struct FixedTonalRefit final {
    canonical::AnchoredOrdinarySeed seed;
    std::size_t bands{},projections{},accepted{};
    double anchor_proxy{},selected_proxy{},guard_excess{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<FixedTonalRefit> refit_fixed_tonal_cascade(
    const canonical::EngineSeedRequest& request,const m11_frozen::NativeFixedPopulation& fixed,
    const m08_frozen::AmountConfig& amount,const m10_frozen::P2NativeProductWorkerScope& owners,
    const std::string& generation,std::span<const core::Uuid> ids,dsp::ModuleInstanceId instance,
    const std::atomic<bool>* cancellation=nullptr) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto anchor=nominate_fixed_tonal_cascade(request,fixed,amount,owners,generation,ids,instance,
        cancellation,TonalCascadeResolution::fine);
    if(!anchor||!anchor->seed.entry.candidate||anchor->steps.empty()||stopped())return {};
    const auto& candidate=*anchor->seed.entry.candidate;
    const auto found=std::find_if(candidate.bindings.begin(),candidate.bindings.end(),
        [&](const auto& b){return b.instance_id==instance;});
    if(found==candidate.bindings.end())return {};
    const auto* payload=std::get_if<dsp::MultiBandEqParameters>(&found->parameters);
    if(!payload||payload->bands().empty())return {};
    auto bands=payload->bands();
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    const auto& defs=*fixed.original_definition_authority;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto zero=c::predict_m20_tonal(source,common,floor,grid);
    const auto targets=zero?c::tonal_prediction_targets(fixed,amount,*zero):std::nullopt;
    if(!targets)return {};
    const auto initial=predict_fixed_mbeq_tonal(source,common,floor,grid,*payload);
    const auto initialLoss=initial?c::predictive_tonal_loss(*targets,*initial):std::nullopt;
    const auto initialGuard=initial?c::predictive_tonal_max_guard_excess(*targets,*initial):std::nullopt;
    if(!initialLoss||!initialGuard||*initialGuard>1e-9||
       std::abs(*initialLoss-anchor->steps.back().selected_proxy)>1e-9)return {};
    FixedTonalRefit out{anchor->seed,bands.size(),0U,0U,*initialLoss,*initialLoss,*initialGuard};
    const auto trial=[&](std::size_t index,const dsp::BellPayload& p){
        if(stopped())return;
        const auto band=dsp::EqBandParameters::create(bands[index].band_id(),true,
            dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,p);
        if(!band||*band.value()==bands[index])return;
        auto next=bands;next[index]=*band.value();
        const auto eq=dsp::MultiBandEqParameters::create(next);
        if(!eq)return;
        ++out.projections;
        const auto prediction=predict_fixed_mbeq_tonal(source,common,floor,grid,*eq.value());
        if(!prediction)return;
        const auto loss=c::predictive_tonal_loss(*targets,*prediction);
        const auto guard=c::predictive_tonal_max_guard_excess(*targets,*prediction);
        if(!loss||!guard||*guard>1e-9||*loss+1e-12>=out.selected_proxy)return;
        bands=std::move(next);out.selected_proxy=*loss;out.guard_excess=*guard;++out.accepted;
    };
    for(double gainStep:{0.5,0.125,0.0625}){
        for(std::size_t k=0;k<bands.size();++k){
            if(stopped())return {};
            const auto prior=std::get<dsp::BellPayload>(bands[k].payload());
            for(double sign:{-1.0,1.0}){
                auto p=prior;p.gain_db=(std::clamp)(prior.gain_db+sign*gainStep,-3.0,3.0);
                if(p.gain_db!=0.0)trial(k,p);
            }
            const auto shape=std::get<dsp::BellPayload>(bands[k].payload());
            for(double sign:{-1.0,1.0}){
                auto p=shape;p.frequency_hz=(std::clamp)(shape.frequency_hz*std::exp2(sign/24.0),
                    (std::max)(200.0,common.low_hz),common.high_hz);
                trial(k,p);
                p=shape;p.q=(std::clamp)(shape.q*std::exp2(sign/4.0),0.35,4.0);
                trial(k,p);
            }
        }
    }
    if(stopped())return {};
    if(out.accepted){
        const auto eq=dsp::MultiBandEqParameters::create(bands);
        if(!eq)return {};
        const auto staged=c::stage_v2_mbeq_seed(request,*eq.value(),instance);
        if(!staged)return {};
        out.seed=*staged;
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::engine_v3
