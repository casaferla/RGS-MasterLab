#pragma once
#include <rgsml/dsp/processing_chain.hpp>
#include <rgsml/dsp/module_execution_binding.hpp>
#include <algorithm>
#include <array>
#include <span>
#include <optional>
#include <variant>
namespace rgsml::app::l3_automatch {
using TrialRoleMask=std::array<bool,8>;
[[nodiscard]] inline std::optional<TrialRoleMask> native_trial_role_mask(
    const dsp::ProcessingChain& chain,std::span<const dsp::ModuleExecutionBinding> bindings) noexcept {
    TrialRoleMask mask{};
    for(const auto& node:chain.instances()){
        if(!node.active())continue;
        const auto found=std::find_if(bindings.begin(),bindings.end(),[&](const auto& b){
            return b.instance_id==node.instance_id();});
        if(found==bindings.end()||std::count_if(bindings.begin(),bindings.end(),[&](const auto& b){
            return b.instance_id==node.instance_id();})!=1)return {};
        const auto& p=found->parameters;
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&p)){
            for(const auto& band:eq->bands())if(band.enabled()){
                if(band.routing()==dsp::EqRouting::SIDE)mask[4]=true;
                if(band.routing()==dsp::EqRouting::STEREO)mask[0]=true;
            }
        }else if(std::holds_alternative<dsp::DynamicEqParameters>(p))mask[1]=true;
        else if(std::holds_alternative<dsp::CompressorParameters>(p))mask[2]=true;
        else if(std::holds_alternative<dsp::TransientShaperParameters>(p))mask[3]=true;
        else if(std::holds_alternative<dsp::StereoMsParameters>(p))mask[5]=true;
        else if(std::holds_alternative<dsp::GainParameters>(p))mask[6]=true;
        else if(std::holds_alternative<dsp::StreamingTruePeakLimiterParameters>(p))mask[7]=true;
        else return {};
    }
    return mask;
}
} // namespace rgsml::app::l3_automatch
