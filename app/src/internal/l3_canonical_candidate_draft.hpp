#pragma once
#include "l3_canonical_baseline.hpp"
#include <limits>
namespace rgsml::app::l3_automatch::canonical {
struct SlotEdit final {
    Slot slot;
    dsp::ModuleInstanceId instance;
    dsp::ModuleParameterPayload payload;
    bool bypass;
};
struct CandidateDraft final {
    std::shared_ptr<const dsp::ModuleRegistry> registry;
    dsp::ProcessingChain chain;
    std::vector<dsp::ModuleExecutionBinding> bindings;
    m10_frozen::ExactCacheBytes baseline_identity, candidate_identity;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Complete new graph on the same IDs and order. Explicit edits only;
// no transfer from REF_LINKED, no automatic enabling of suspended nodes.
[[nodiscard]] inline std::optional<CandidateDraft> draft(
    const Baseline& baseline,std::span<const SlotEdit> edits) {
    if(!baseline.registry||edits.empty()||edits.size()>slot_types.size()||
       baseline.chain.revision()==(std::numeric_limits<std::uint64_t>::max)()||
       !baseline.matches(baseline.chain,baseline.bindings))return {};
    const auto inventory=inspect(baseline.chain,baseline.bindings);
    if(!inventory.complete())return {};
    const auto before=baseline.chain.instances();
    std::vector<dsp::ModuleInstance> nodes(before.begin(),before.end());
    auto bindings=baseline.bindings;
    std::array<bool,7> seen{};
    bool changed=false;
    for(const auto& edit:edits){
        const auto k=slot_index(edit.slot);
        if(!k||seen[*k]||!inventory.positions[*k])return {};
        seen[*k]=true;
        const auto i=*inventory.positions[*k];
        auto& node=nodes[i];
        if(node.instance_id()!=edit.instance||!node.enabled()||
           node.controller_suspended()||node.domain_suspended())return {};
        const dsp::ModuleExecutionBinding next{edit.instance,edit.payload};
        if(!binding_matches_instance(node,next)||
           !baseline.registry->create_module(node.module_type_id(),next.parameters))return {};
        if(edit.slot==Slot::p2){
            const auto& old=std::get<dsp::StreamingTruePeakLimiterParameters>(bindings[i].parameters);
            const auto& proposed=std::get<dsp::StreamingTruePeakLimiterParameters>(next.parameters);
            if(old.ceiling_db_tp()!=proposed.ceiling_db_tp()||
               old.margin_percent()!=proposed.margin_percent())return {};
        }
        changed|=node.user_bypass()!=edit.bypass||bindings[i]!=next;
        node.set_user_bypass(edit.bypass);
        bindings[i]=next;
    }
    if(!changed)return {};
    auto chain=dsp::ProcessingChain::restore(*baseline.registry,baseline.chain.context(),
        baseline.chain.revision()+1U,std::move(nodes));
    if(!chain)return {};
    auto exact=m10_frozen::exact_native_graph_content(*chain.value(),bindings,*baseline.registry);
    if(!exact)return {};
    return CandidateDraft{baseline.registry,std::move(*chain.value()),std::move(bindings),
        baseline.graph_identity,std::move(*exact)};
}
} // namespace rgsml::app::l3_automatch::canonical
