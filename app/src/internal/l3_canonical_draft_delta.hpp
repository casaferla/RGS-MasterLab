#pragma once
#include "l3_canonical_apply_preflight.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct SlotDelta final {
    Slot slot;
    dsp::ModuleInstanceId instance;
    dsp::ModuleParameterPayload before,after;
    bool prior_bypass{},next_bypass{};
};
[[nodiscard]] inline std::optional<std::vector<SlotDelta>> draft_delta(
    const Baseline& baseline,const CandidateDraft& candidate) {
    if(!exact_draft_current(baseline,candidate,baseline.chain,baseline.bindings))return {};
    std::vector<SlotDelta> result;
    for(std::size_t i=0;i<baseline.bindings.size();++i) {
        const auto& prior=baseline.chain.instances()[i];
        const auto& next=candidate.chain.instances()[i];
        const auto& old_payload=baseline.bindings[i].parameters;
        const auto& new_payload=candidate.bindings[i].parameters;
        if(old_payload==new_payload&&prior.user_bypass()==next.user_bypass())continue;
        const auto role=ordinary_edit_slot(prior.module_type_id());
        if(prior.module_type_id()==multiband_eq_type&&
           !valid_mbeq_reuse_delta(old_payload,new_payload,prior.user_bypass(),next.user_bypass(),
               baseline.native_mbeq==prior.instance_id()))return {};
        if(!role)return {};
        result.push_back({*role,prior.instance_id(),old_payload,new_payload,
            prior.user_bypass(),next.user_bypass()});
    }
    if(result.empty())return {};
    return result;
}
[[nodiscard]] inline std::optional<CandidateDraft> reconstruct_delta(
    const Baseline& baseline,std::span<const SlotDelta> changes) {
    if(!baseline.matches(baseline.chain,baseline.bindings)||changes.empty())return {};
    std::vector<SlotEdit> edits;
    for(const auto& item:changes) {
        const auto nodes=baseline.chain.instances();
        const auto found=std::find_if(nodes.begin(),nodes.end(),[&](const auto& node){
            return node.instance_id()==item.instance;
        });
        if(found==nodes.end()||ordinary_edit_slot(found->module_type_id())!=item.slot)return {};
        const auto index=static_cast<std::size_t>(found-nodes.begin());
        if(index>=baseline.bindings.size()||baseline.bindings[index].instance_id!=item.instance||
           baseline.bindings[index].parameters!=item.before||found->user_bypass()!=item.prior_bypass)return {};
        edits.push_back({item.slot,item.instance,item.after,item.next_bypass});
    }
    return inspect(baseline.chain,baseline.bindings).usable()?draft(baseline,edits):draft_by_instance(baseline,edits);
}
} // namespace rgsml::app::l3_automatch::canonical
