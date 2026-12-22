#pragma once
#include "l3_canonical_baseline.hpp"
#include "l3_canonical_mbeq_reuse_authority.hpp"
#include <limits>
#include <algorithm>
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
// Complete new graph on the same IDs and order. Explicit edits only.
// Multiple instances of the same family may coexist. Resolve by ID, not
// position or first matching type. This is a private draft, not Apply.
[[nodiscard]] inline std::optional<CandidateDraft> draft_by_instance(
    const Baseline& baseline,std::span<const SlotEdit> edits) {
    if(!baseline.registry||!baseline.inventory.usable()||edits.empty()||
       edits.size()>baseline.bindings.size()||
       baseline.chain.revision()==(std::numeric_limits<std::uint64_t>::max)()||
       !baseline.matches(baseline.chain,baseline.bindings))return {};
    const auto before=baseline.chain.instances();
    if(before.size()!=baseline.bindings.size())return {};
    std::array<std::optional<dsp::ModuleInstanceId>,7> primary{};
    for(std::size_t k=0;k<primary.size();++k)if(baseline.inventory.positions[k]){
        const auto i=*baseline.inventory.positions[k];
        if(i>=before.size())return {};
        primary[k]=before[i].instance_id();
    }
    const auto singleton=inspect(baseline.chain,baseline.bindings);
    if(singleton.usable()){
        if(singleton.positions!=baseline.inventory.positions)return {};
    }else{
        const auto checked=capture_additive_baseline(baseline.registry,baseline.chain,baseline.bindings,primary,baseline.native_mbeq);
        if(!checked||checked->graph_identity!=baseline.graph_identity||
           checked->inventory.positions!=baseline.inventory.positions)return {};
    }
    std::vector<dsp::ModuleInstance> nodes(before.begin(),before.end());
    auto bindings=baseline.bindings;
    std::vector<bool> seen(nodes.size(),false);
    bool changed=false;
    for(const auto& edit:edits){
        const auto found=std::find_if(nodes.begin(),nodes.end(),[&](const auto& node){
            return node.instance_id()==edit.instance;
        });
        if(found==nodes.end()||ordinary_edit_slot(found->module_type_id())!=edit.slot)return {};
        const auto i=static_cast<std::size_t>(found-nodes.begin());
        if(seen[i])return {};
        seen[i]=true;
        auto& node=nodes[i];
        if(node.instance_id()!=edit.instance||!node.enabled()||
           node.controller_suspended()||node.domain_suspended())return {};
        const dsp::ModuleExecutionBinding next{edit.instance,edit.payload};
        if(!binding_matches_instance(node,next)||
           !baseline.registry->create_module(node.module_type_id(),next.parameters))return {};
        if(node.module_type_id()==multiband_eq_type&&
           !valid_mbeq_reuse_delta(bindings[i].parameters,next.parameters,node.user_bypass(),edit.bypass,
               baseline.native_mbeq==node.instance_id()))return {};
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
// Preserve the current singleton coordinate solver contract. The expanded
// private seam is available for qualification without silently changing
// historical search topology or the existing Apply authority.
[[nodiscard]] inline std::optional<CandidateDraft> draft(
    const Baseline& baseline,std::span<const SlotEdit> edits) {
    if(edits.size()>slot_types.size())return {};
    const auto inventory=inspect(baseline.chain,baseline.bindings);
    if(!inventory.usable())return {};
    std::array<bool,7> seen{};
    for(const auto& edit:edits){
        const auto k=slot_index(edit.slot);
        if(!k||seen[*k]||!inventory.positions[*k]||
           baseline.chain.instances()[*inventory.positions[*k]].instance_id()!=edit.instance)return {};
        seen[*k]=true;
    }
    return draft_by_instance(baseline,edits);
}
} // namespace rgsml::app::l3_automatch::canonical
