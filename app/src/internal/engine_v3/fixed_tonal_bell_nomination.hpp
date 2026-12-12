#pragma once
#include "native_binding_ledger.hpp"
#include "../l3_canonical_qualification_context.hpp"
#include "../l3_canonical_engine_v2_mbeq_seed.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Fixed-anchor pilot only: the native Fixed PSD is authoritative for
// this anchor, never for a later candidate. Reuse the V2 M20 projection
// kernel, but choose directions from signed canonical residuals and
// rank a bounded bank before scheduling a single native measurement.
struct FixedTonalNomination final {
    canonical::AnchoredOrdinarySeed seed;
    std::size_t component{},projections{};
    double signed_residual_db{},frequency_hz{},gain_db{},zero_proxy{},selected_proxy{},guard_excess{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<FixedTonalNomination> nominate_fixed_tonal_bell(
    const canonical::EngineSeedRequest& request,const m11_frozen::NativeFixedPopulation& fixed,
    const m08_frozen::AmountConfig& amount,const m10_frozen::P2NativeProductWorkerScope& owners,
    const std::string& generation,core::Uuid band_id,dsp::ModuleInstanceId instance,
    const std::atomic<bool>* cancellation=nullptr) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const std::array<bool,4> tonal{true,false,false,false};
    if(stopped()||request.corrective!=tonal||band_id.is_nil()||
       !fixed.measured_fixed_tonal_spectrum||!fixed.original_definition_authority||
       fixed.exact_definition_authority_content.empty()||
       m10_frozen::exact_original_native_definition_content(*fixed.original_definition_authority)!=fixed.exact_definition_authority_content)return {};
    // The pilot intentionally excludes a terminal nonlinear processor.
    // More general stage-local carriers need their own receipt contract.
    const auto& base=request.baseline;
    const auto context=c::qualification_context(owners,fixed,generation,amount,tonal,request.independent_ceiling);
    if(!context||base.registry!=owners.frozen_registry||!base.matches(owners.frozen_manual,owners.frozen_manual_bindings))return {};
    const auto empty=dsp::ProcessingChain::restore(*owners.frozen_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},1U,{});
    if(!empty)return {};
    const auto fixed_job=M10P2RealNativeProductJob::create_preserving_user_terminal(
        owners.current_owner,owners.current_prepared,owners.frozen_registry,owners.frozen_manual,
        owners.frozen_manual_bindings,*empty.value(),{},fixed.exact_fixed_ticket,owners.maximum_block_frames,true);
    if(!fixed_job||fixed_job.value()->exact_fixed_graph_content()!=
       std::optional<m10_frozen::ExactCacheBytes>{fixed.exact_fixed_graph_content})return {};
    for(const auto& n:base.chain.instances())
        if(n.active()&&n.module_type_id()!=c::slot_types[0])return {};
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,amount,tonal);
    if(!assessment.valid_current||assessment.corrective!=tonal)return {};
    const auto ledger=build_native_binding_ledger(fixed,fixed.measured_fixed,amount,tonal,tonal);
    if(!ledger||!ledger->authoritative_cost.valid_measured())return {};
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    if(source.sample_rate_hz!=request.sample_rate)return {};
    const auto& defs=*fixed.original_definition_authority;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto zero=c::predict_m20_tonal(source,common,floor,grid);
    const auto targets=zero?c::tonal_prediction_targets(fixed,amount,*zero):std::nullopt;
    const auto zeroLoss=targets?c::predictive_tonal_loss(*targets,*zero):std::nullopt;
    if(!zeroLoss)return {};
    struct Direction {std::size_t component;double residual,priority;};
    std::vector<Direction> directions;
    for(const auto& row:ledger->rows){
        if(row.binding_id!=m07_frozen::kBindings[0].binding_id||!row.requested||!row.corrective||
           !row.valid_current||!row.required_in_k||row.protected_component||
           !row.desired_minus_candidate||row.component>=grid.size()||
           !std::isfinite(row.scale)||row.scale<=0.0)continue;
        const auto hz=grid[row.component].center_hz;
        const auto residual=*row.desired_minus_candidate;
        const auto priority=std::abs(residual/row.scale)*row.support*row.configured_mass;
        if(hz<200.0||hz<common.low_hz||hz>common.high_hz||!std::isfinite(priority)||priority<=0.0)continue;
        directions.push_back({row.component,residual,priority});
    }
    std::stable_sort(directions.begin(),directions.end(),[](const auto& a,const auto& b){return a.priority>b.priority;});
    std::optional<FixedTonalNomination> best;
    std::size_t projections=0U;
    for(std::size_t j=0;j<(std::min)(directions.size(),std::size_t{8});++j){
        const auto& d=directions[j];const auto hz=grid[d.component].center_hz;
        for(double radius:{0.75,1.5,3.0}){
            if(stopped())return {};
            const double gain=std::copysign((std::min)(std::abs(d.residual),radius),d.residual);
            const auto band=dsp::EqBandParameters::create(band_id,true,dsp::EqFilterType::BELL,
                dsp::EqRouting::STEREO,dsp::BellPayload{hz,gain,1.4});
            if(!band)continue;
            const auto peq=dsp::ParametricEqParameters::create({*band.value()});
            if(!peq)continue;
            ++projections;
            const auto pred=c::predict_m20_tonal(source,common,floor,grid,&*peq.value());
            if(!pred)continue;
            const auto guard=c::predictive_tonal_max_guard_excess(*targets,*pred);
            const auto loss=c::predictive_tonal_loss(*targets,*pred);
            if(!guard||!loss||*guard>1e-9||*loss+1e-12>=(best?best->selected_proxy:*zeroLoss))continue;
            const auto mb=dsp::MultiBandEqParameters::create({*band.value()});
            if(!mb)continue;
            const auto seed=c::stage_v2_mbeq_seed(request,*mb.value(),instance);
            if(!seed)continue;
            best=FixedTonalNomination{*seed,d.component,0U,d.residual,hz,gain,*zeroLoss,*loss,*guard};
        }
    }
    if(stopped()||!best)return {};
    best->projections=projections;
    return best;
}
} // namespace rgsml::app::l3_automatch::engine_v3
