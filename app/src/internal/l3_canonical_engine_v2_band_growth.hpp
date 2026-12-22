#pragma once
#include "l3_canonical_engine_seed_contract.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"

// Research primitive. Accept a measured-bank band payload supplied by
// the strategy, not an unmeasured assertion of improvement.
namespace rgsml::app::l3_automatch::canonical {
using V2BandProposal=std::variant<dsp::EqBandParameters,dsp::DynamicEqBandParameters>;
[[nodiscard]] inline std::optional<AnchoredOrdinarySeed> build_v2_band_growth_seed(
    const EngineSeedRequest& request,dsp::ModuleInstanceId instance,std::span<const V2BandProposal> proposals) {
    if(!valid_search_budget(request.budget)||!request.permissions.allow_existing_band_addition||proposals.empty())return {};
    const auto& base=request.baseline;
    const auto ids=seed_protected_ids(base,request.project_ids);
    if(!ids)return {};
    const auto nodes=base.chain.instances();
    const auto found=std::find_if(nodes.begin(),nodes.end(),[&](const auto& n){return n.instance_id()==instance;});
    if(found==nodes.end()||!found->active())return {};
    const auto i=static_cast<std::size_t>(found-nodes.begin());
    const auto slot=slot_for_type(found->module_type_id());
    if(!slot)return {};
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    if(!allowed.allow_payload_change[*slot_index(*slot)])return {};
    auto used=*ids;
    const auto fresh=[&](core::Uuid id){
        if(id.is_nil()||std::find(used.begin(),used.end(),id)!=used.end())return false;
        used.push_back(id);return true;
    };
    auto payload=base.bindings[i].parameters;
    if(*slot==Slot::peq){
        const auto* eq=std::get_if<dsp::ParametricEqParameters>(&payload);
        if(!eq)return {};
        auto bands=eq->bands();
        if(proposals.size()>6U||bands.size()>6U-proposals.size())return {};
        for(const auto& band:proposals){
            const auto* proposed=std::get_if<dsp::EqBandParameters>(&band);
            if(!proposed||!proposed->enabled()||!fresh(proposed->band_id())||
               !direct_endpoint_peq_routing_permitted(proposed->routing(),request.corrective))return {};
            bands.push_back(*proposed);
        }
        auto next=dsp::ParametricEqParameters::create(std::move(bands));
        if(!next)return {};
        payload=std::move(*next.value());
    }else if(*slot==Slot::dynamic_eq){
        const auto* eq=std::get_if<dsp::DynamicEqParameters>(&payload);
        if(!eq)return {};
        auto bands=eq->bands();
        if(proposals.size()>6U||bands.size()>6U-proposals.size())return {};
        for(const auto& band:proposals){
            const auto* proposed=std::get_if<dsp::DynamicEqBandParameters>(&band);
            if(!proposed||!proposed->spec().enabled||!fresh(proposed->spec().band_id)||
               proposed->spec().routing!=dsp::EqRouting::STEREO||
               !proposed->validate_for_audio(static_cast<std::uint32_t>(request.sample_rate),2U))return {};
            bands.push_back(*proposed);
        }
        auto next=dsp::DynamicEqParameters::create(std::move(bands));
        if(!next)return {};
        payload=std::move(*next.value());
    }else return {};
    const SlotEdit edit{*slot,instance,std::move(payload),false};
    const auto candidate=draft_by_instance(base,std::span<const SlotEdit>{&edit,1});
    if(!candidate||!direct_endpoint_candidate_permitted(base,*candidate,allowed,request.corrective))return {};
    const auto anchor=seed_strength_coordinates(base,*candidate,request.sample_rate,allowed,
        request.p2_policy,request.corrective[3]);
    if(!anchor)return {};
    return AnchoredOrdinarySeed{{{},SeedDisposition::ready,*candidate},*anchor};
}
[[nodiscard]] inline std::optional<AnchoredOrdinarySeed> build_v2_band_growth_seed(
    const EngineSeedRequest& request,dsp::ModuleInstanceId instance,const V2BandProposal& band) {
    return build_v2_band_growth_seed(request,instance,std::span<const V2BandProposal>{&band,1U});
}
} // namespace rgsml::app::l3_automatch::canonical
