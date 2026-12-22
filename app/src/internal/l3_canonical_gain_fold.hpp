#pragma once
#include "l3_automatch_typed_gain_trial.hpp"
#include <cmath>
namespace rgsml::app::l3_automatch::canonical {
struct GainFold final {
    dsp::ModuleInstanceId removed_gain, target;
    dsp::ModuleParameterPayload proposed_target;
    [[nodiscard]] constexpr bool proves_equivalence()const noexcept{return false;}
};
// Actual adjacent nodes only, both active, typed and correctly bound.
// Never move a gain across an EQ, dynamics, stereo stage or bypassed
// slot; no guess about equivalent controller state or rounding.
[[nodiscard]] inline std::optional<GainFold> adjacent_gain_fold(
    std::span<const dsp::ModuleInstance> nodes,
    std::span<const dsp::ModuleExecutionBinding> bindings,std::size_t source) {
    if(nodes.size()!=bindings.size()||source>=nodes.size()||nodes.size()-source<2)return {};
    for(std::size_t i=0;i<nodes.size();++i)
        if(!binding_matches_instance(nodes[i],bindings[i]))return {};
    const auto next=source+1;
    if(!nodes[source].active()||!nodes[next].active()||
       nodes[source].instance_id()==nodes[next].instance_id())return {};
    const auto* gain=std::get_if<dsp::GainParameters>(&bindings[source].parameters);
    if(!gain)return {};
    if(const auto* other=std::get_if<dsp::GainParameters>(&bindings[next].parameters)){
        const auto proposed=dsp::GainParameters::create(gain->gain_db()+other->gain_db());
        if(!proposed)return {};
        return GainFold{nodes[source].instance_id(),nodes[next].instance_id(),*proposed.value()};
    }
    if(const auto* p2=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&bindings[next].parameters)){
        if(next+1!=nodes.size())return {};
        const auto proposed=dsp::StreamingTruePeakLimiterParameters::create(
            p2->ceiling_db_tp(),gain->gain_db()+p2->drive_db(),p2->margin_percent());
        if(!proposed)return {};
        return GainFold{nodes[source].instance_id(),nodes[next].instance_id(),*proposed.value()};
    }
    return {};
}
} // namespace rgsml::app::l3_automatch::canonical
