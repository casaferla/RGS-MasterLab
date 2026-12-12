#pragma once
#include "fixed_tonal_cascade_nomination.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Qualification-only two-coordinate escape from a stalled one-band
// cascade. The intermediate curve is never staged or rendered: only
// the complete pair must satisfy the unchanged proxy guard and loss.
// No projected observation is substituted for a native receipt.
struct FixedTonalPairEscape final {
    canonical::AnchoredOrdinarySeed seed;
    std::size_t projections{},guard_rejections{},loss_rejections{};
    double anchor_proxy{},selected_proxy{},guard_excess{};
    double first_gain_db{},second_hz{},second_gain_db{},second_residual_db{};
    bool changed{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<FixedTonalPairEscape> nominate_fixed_tonal_pair_escape(
    const canonical::EngineSeedRequest& request,const m11_frozen::NativeFixedPopulation& fixed,
    const m08_frozen::AmountConfig& amount,const m10_frozen::P2NativeProductWorkerScope& owners,
    const std::string& generation,const std::array<core::Uuid,2>& ids,dsp::ModuleInstanceId instance,
    const std::atomic<bool>* cancellation=nullptr) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped())return {};
    const auto anchor=nominate_fixed_tonal_cascade(request,fixed,amount,owners,generation,ids,instance,cancellation);
    if(!anchor||!anchor->seed.entry.candidate||anchor->steps.empty())return {};
    FixedTonalPairEscape out{anchor->seed};
    out.anchor_proxy=out.selected_proxy=anchor->steps.back().selected_proxy;
    out.guard_excess=anchor->steps.back().guard_excess;
    // This bounded escape is deliberately limited to the one-band stall.
    if(anchor->steps.size()!=1U)return out;
    const auto& candidate=*anchor->seed.entry.candidate;
    const auto found=std::find_if(candidate.bindings.begin(),candidate.bindings.end(),
        [&](const auto& b){return b.instance_id==instance;});
    if(found==candidate.bindings.end())return {};
    const auto* payload=std::get_if<dsp::MultiBandEqParameters>(&found->parameters);
    if(!payload||payload->bands().size()!=1U)return {};
    const auto& first=payload->bands().front();
    const auto* bell=std::get_if<dsp::BellPayload>(&first.payload());
    if(!bell||first.band_id()!=ids[0])return {};
    out.first_gain_db=bell->gain_db;
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    const auto& defs=*fixed.original_definition_authority;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto zero=c::predict_m20_tonal(source,common,floor,grid);
    const auto targets=zero?c::tonal_prediction_targets(fixed,amount,*zero):std::nullopt;
    if(!targets)return {};
    const auto predict=[&](const std::vector<dsp::EqBandParameters>& curve){
        const auto peq=dsp::ParametricEqParameters::create(curve);
        return peq?c::predict_m20_tonal(source,common,floor,grid,&*peq.value()):std::nullopt;
    };
    // Small steps as well as backoff/strengthening of the original bell.
    // First perturbation has no independent feasibility requirement.
    std::vector<double> visited;
    for(double factor:{0.5,0.75,1.0,1.25,1.5,2.0}){
        if(stopped())return {};
        const double gain=(std::clamp)(bell->gain_db*factor,-3.0,3.0);
        if(std::find(visited.begin(),visited.end(),gain)!=visited.end())continue;
        visited.push_back(gain);
        auto p=*bell;p.gain_db=gain;
        const auto altered=dsp::EqBandParameters::create(ids[0],true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,p);
        if(!altered)continue;
        const auto intermediate=predict({*altered.value()});
        if(!intermediate)continue;
        struct Direction{std::size_t component;double residual,priority;};
        std::vector<Direction> directions;
        for(const auto& cell:*targets){
            if(cell.binding!=0U||cell.guard||cell.component>=grid.size())continue;
            const auto z=c::predicted_tonal_cell(*intermediate,0U,cell.component);
            if(!z)continue;
            const double hz=grid[cell.component].center_hz;
            const double residual=cell.target-(*z-cell.baseline);
            const double priority=cell.weight*std::abs(residual/cell.scale);
            if(hz<200.0||hz<common.low_hz||hz>common.high_hz||hz==bell->frequency_hz||
               !std::isfinite(priority)||priority<=0.0)continue;
            directions.push_back({cell.component,residual,priority});
        }
        std::stable_sort(directions.begin(),directions.end(),[](const auto& a,const auto& b){return a.priority>b.priority;});
        for(std::size_t j=0;j<(std::min)(directions.size(),std::size_t{8});++j){
            const auto& d=directions[j];const double hz=grid[d.component].center_hz;
            for(double radius:{0.125,0.25,0.5,1.5}){
                if(stopped())return {};
                const double delta=std::copysign((std::min)(std::abs(d.residual),radius),d.residual);
                const auto second=dsp::EqBandParameters::create(ids[1],true,dsp::EqFilterType::BELL,
                    dsp::EqRouting::STEREO,dsp::BellPayload{hz,delta,1.4});
                if(!second)continue;
                const std::vector<dsp::EqBandParameters> pair{*altered.value(),*second.value()};
                ++out.projections;
                const auto pred=predict(pair);
                if(!pred)continue;
                const auto guard=c::predictive_tonal_max_guard_excess(*targets,*pred);
                const auto loss=c::predictive_tonal_loss(*targets,*pred);
                if(!guard||!loss)continue;
                if(*guard>1e-9){++out.guard_rejections;continue;}
                if(*loss+1e-12>=out.selected_proxy){++out.loss_rejections;continue;}
                const auto mb=dsp::MultiBandEqParameters::create(pair);
                if(!mb)continue;
                const auto seed=c::stage_v2_mbeq_seed(request,*mb.value(),instance);
                if(!seed)continue;
                out.seed=*seed;out.selected_proxy=*loss;out.guard_excess=*guard;
                out.first_gain_db=gain;out.second_hz=hz;out.second_gain_db=delta;
                out.second_residual_db=d.residual;out.changed=true;
            }
        }
    }
    if(stopped())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::engine_v3
