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
        result.push_back({static_cast<Slot>(i),prior.instance_id(),old_payload,new_payload,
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
        const auto index=slot_index(item.slot);
        if(!index||*index>=baseline.bindings.size()||
           baseline.bindings[*index].instance_id!=item.instance||
           baseline.bindings[*index].parameters!=item.before||
           baseline.chain.instances()[*index].user_bypass()!=item.prior_bypass)return {};
        edits.push_back({item.slot,item.instance,item.after,item.next_bypass});
    }
    return draft(baseline,edits);
}
} // namespace rgsml::app::l3_automatch::canonical
