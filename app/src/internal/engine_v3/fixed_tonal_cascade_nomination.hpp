#pragma once
#include "fixed_tonal_bell_nomination.hpp"
#include "fixed_mbeq_tonal_projection.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Qualification-only greedy cascade. Every prediction uses the SAME
// authenticated Fixed PSD, never a proxy promoted to a measured receipt.
// The first round is the unchanged CI032 control.
enum class TonalCascadeResolution { coarse_control, fine };
struct FixedTonalCascade final {
    canonical::AnchoredOrdinarySeed seed;
    std::vector<FixedTonalNomination> steps;
    std::size_t projections{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<FixedTonalCascade> nominate_fixed_tonal_cascade(
    const canonical::EngineSeedRequest& request,const m11_frozen::NativeFixedPopulation& fixed,
    const m08_frozen::AmountConfig& amount,const m10_frozen::P2NativeProductWorkerScope& owners,
    const std::string& generation,std::span<const core::Uuid> band_ids,dsp::ModuleInstanceId instance,
    const std::atomic<bool>* cancellation=nullptr,
    TonalCascadeResolution resolution=TonalCascadeResolution::coarse_control) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||band_ids.empty()||band_ids.size()>(resolution==TonalCascadeResolution::fine?dsp::MultiBandEqParameters::maximum_bands:4U)||
       (resolution!=TonalCascadeResolution::coarse_control&&resolution!=TonalCascadeResolution::fine))return {};
    const std::array<double,3> coarse{0.75,1.5,3.0};
    const std::array<double,7> fine{0.0625,0.125,0.25,0.5,0.75,1.5,3.0};
    const auto radii=resolution==TonalCascadeResolution::fine?std::span<const double>{fine}:std::span<const double>{coarse};
    std::set<core::Uuid> unique;
    const auto protected_ids=c::seed_protected_ids(request.baseline,request.project_ids);
    if(!protected_ids)return {};
    for(const auto& id:band_ids)
        if(id.is_nil()||!unique.insert(id).second||
           std::find(protected_ids->begin(),protected_ids->end(),id)!=protected_ids->end())return {};
    const auto first=nominate_fixed_tonal_bell(request,fixed,amount,owners,generation,band_ids[0],instance,cancellation);
    if(!first||stopped()||!first->seed.entry.candidate)return {};
    FixedTonalCascade out{first->seed,{*first},first->projections};
    const auto& candidate=*first->seed.entry.candidate;
    const auto found=std::find_if(candidate.bindings.begin(),candidate.bindings.end(),
        [&](const auto& b){return b.instance_id==instance;});
    if(found==candidate.bindings.end())return {};
    const auto* payload=std::get_if<dsp::MultiBandEqParameters>(&found->parameters);
    if(!payload||payload->bands().size()!=1U||payload->bands()[0].band_id()!=band_ids[0])return {};
    auto bands=payload->bands();
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    const auto& defs=*fixed.original_definition_authority;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto zero=c::predict_m20_tonal(source,common,floor,grid);
    const auto targets=zero?c::tonal_prediction_targets(fixed,amount,*zero):std::nullopt;
    if(!targets)return {};
    const auto predict=[&](const std::vector<dsp::EqBandParameters>& curve){
        // Preserve the qualified <=4-band controls exactly. Larger
        // curves use the real typed MBEQ response, not PEQ's six-band cap.
        if(curve.size()<=4U){
            const auto peq=dsp::ParametricEqParameters::create(curve);
            return peq?c::predict_m20_tonal(source,common,floor,grid,&*peq.value()):std::nullopt;
        }
        const auto mb=dsp::MultiBandEqParameters::create(curve);
        return mb?predict_fixed_mbeq_tonal(source,common,floor,grid,*mb.value()):std::nullopt;
    };
    auto current=predict(bands);
    if(!current)return {};
    for(std::size_t round=1U;round<band_ids.size();++round){
        if(stopped())return {};
        struct Direction {std::size_t component;double residual,priority;};
        std::vector<Direction> directions;
        for(const auto& cell:*targets){
            if(cell.binding!=0U||cell.guard||cell.component>=grid.size())continue;
            const auto z=c::predicted_tonal_cell(*current,0U,cell.component);
            if(!z)continue;
            const double hz=grid[cell.component].center_hz;
            const double residual=cell.target-(*z-cell.baseline);
            const double priority=cell.weight*std::abs(residual/cell.scale);
            if(hz<200.0||hz<common.low_hz||hz>common.high_hz||!std::isfinite(priority)||priority<=0.0)continue;
            // Do not stack duplicate-center bands in this pilot.
            if(std::any_of(bands.begin(),bands.end(),[&](const auto& b){
                const auto* p=std::get_if<dsp::BellPayload>(&b.payload());
                return p&&p->frequency_hz==hz;
            }))continue;
            directions.push_back({cell.component,residual,priority});
        }
        std::stable_sort(directions.begin(),directions.end(),[](const auto& a,const auto& b){return a.priority>b.priority;});
        const double anchor_loss=out.steps.back().selected_proxy;
        double best_loss=anchor_loss;
        std::optional<FixedTonalNomination> best;
        std::optional<c::PredictedM20Tonal> best_prediction;
        std::vector<dsp::EqBandParameters> best_bands;
        std::size_t projections=0U;
        for(std::size_t j=0;j<(std::min)(directions.size(),std::size_t{8});++j){
            const auto& d=directions[j];const double hz=grid[d.component].center_hz;
            for(double radius:radii){
                if(stopped())return {};
                const double gain=std::copysign((std::min)(std::abs(d.residual),radius),d.residual);
                const auto band=dsp::EqBandParameters::create(band_ids[round],true,dsp::EqFilterType::BELL,
                    dsp::EqRouting::STEREO,dsp::BellPayload{hz,gain,1.4});
                if(!band)continue;
                auto trial=bands;trial.push_back(*band.value());
                ++projections;
                const auto pred=predict(trial);
                if(!pred)continue;
                const auto guard=c::predictive_tonal_max_guard_excess(*targets,*pred);
                const auto loss=c::predictive_tonal_loss(*targets,*pred);
                if(!guard||!loss||*guard>1e-9||*loss+1e-12>=best_loss)continue;
                const auto mb=dsp::MultiBandEqParameters::create(trial);
                if(!mb)continue;
                const auto seed=c::stage_v2_mbeq_seed(request,*mb.value(),instance);
                if(!seed)continue;
                best_loss=*loss;
                best=FixedTonalNomination{*seed,d.component,0U,d.residual,hz,gain,anchor_loss,*loss,*guard};
                best_prediction=pred;best_bands=std::move(trial);
            }
        }
        out.projections+=projections;
        if(!best)break;
        best->projections=projections;
        out.seed=best->seed;out.steps.push_back(*best);
        current=std::move(best_prediction);bands=std::move(best_bands);
    }
    if(stopped())return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::engine_v3
