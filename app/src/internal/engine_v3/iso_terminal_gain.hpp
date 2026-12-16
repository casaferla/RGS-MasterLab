#pragma once
#include "multi_secant_nomination.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {
// Research fixture only. Both placement arms use the same explicitly
// captured neutral second Gain. No product topology or Apply authority.
// Reject an existing P2 rather than put a gain after its ceiling.
[[nodiscard]] inline std::optional<canonical::Baseline> iso_terminal_gain_baseline(
    const canonical::Baseline& original,dsp::ModuleInstanceId terminal) {
    namespace c=canonical;
    if(!original.inventory.usable()||original.inventory.has_p2()||
       !c::inspect(original.chain,original.bindings).usable())return {};
    const auto zero=dsp::GainParameters::create(0.0);
    if(!zero)return {};
    const c::OrdinaryAddition add{original.chain.instances().size(),terminal,
        "rgsml.dsp.gain",*zero.value()};
    const auto expanded=c::stage_ordinary_additions(original.registry,original.chain,original.bindings,
        std::span<const c::OrdinaryAddition>{&add,1});
    if(!expanded||expanded->bindings.size()!=original.bindings.size()+1U||
       expanded->bindings.back().instance_id!=terminal)return {};
    std::array<std::optional<dsp::ModuleInstanceId>,7> primary{};
    for(std::size_t k=0;k<6U;++k){
        if(!original.inventory.positions[k])return {};
        primary[k]=original.bindings[*original.inventory.positions[k]].instance_id;
    }
    return c::capture_additive_baseline(original.registry,expanded->chain,expanded->bindings,primary);
}
[[nodiscard]] inline std::optional<std::vector<canonical::CoordinateRequest>> iso_terminal_gain_requests(
    const canonical::Baseline& baseline,std::vector<canonical::CoordinateRequest> requests,
    dsp::ModuleInstanceId terminal,bool use_terminal) {
    namespace c=canonical;
    if(baseline.inventory.has_p2()||baseline.bindings.empty()||
       baseline.bindings.back().instance_id!=terminal||!baseline.inventory.positions[0])return {};
    const auto primary=baseline.bindings[*baseline.inventory.positions[0]].instance_id;
    if(primary==terminal||!std::holds_alternative<dsp::GainParameters>(baseline.bindings.back().parameters))return {};
    std::size_t count=0;
    for(auto& req:requests){
        if(req.slot!=c::Slot::input_gain)continue;
        if(req.field!=m09_frozen::NativeField::gain_db||req.instance!=primary||
           req.band||req.frequency_bounds||req.p2_policy)return {};
        if(use_terminal)req.instance=terminal;
        ++count;
    }
    if(count!=1U)return {};
    return requests;
}
} // namespace rgsml::app::l3_automatch::engine_v3
