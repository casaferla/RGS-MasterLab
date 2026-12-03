#pragma once
#include "l3_canonical_ordinary_additions.hpp"
#include <span>

namespace rgsml::app::l3_automatch::canonical {
// A legacy M10 winner is measured as MANUAL prefix, then REF_LINKED
// correction, then the existing user terminal (if present). Translate
// its exact active processors into real ordinary instances at the same
// execution positions. No projection into six singleton slots, no new
// parameter optimization, and no inferred numerical equivalence.
struct LegacyCorrectionOrdinaryBridge final {
    StagedOrdinaryAdditions staged;
    std::vector<OrdinaryAddition> additions;
    m10_frozen::ExactCacheBytes source_linked_identity;
    [[nodiscard]] constexpr bool requires_fresh_native_verification()const noexcept{return true;}
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<LegacyCorrectionOrdinaryBridge> stage_legacy_correction_as_ordinary(
    std::shared_ptr<const dsp::ModuleRegistry> registry,
    const dsp::ProcessingChain& manual,std::span<const dsp::ModuleExecutionBinding> manual_bindings,
    const dsp::ProcessingChain& correction,std::span<const dsp::ModuleExecutionBinding> correction_bindings,
    std::span<const dsp::ModuleInstanceId> new_instance_ids,
    std::span<const core::Uuid> protected_project_ids={},std::string* diagnostic=nullptr) {
    if(diagnostic)diagnostic->clear();
    const auto reject=[&](const char* reason)->std::optional<LegacyCorrectionOrdinaryBridge>{
        if(diagnostic)*diagnostic=reason;
        return {};
    };
    if(!registry||manual.context()!=dsp::ProcessingChainContext{dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL}||
       correction.context()!=dsp::ProcessingChainContext{dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED})return reject("BRIDGE_CONTEXT_INVALID");
    const auto fixed=manual.instances(),nodes=correction.instances();
    if(fixed.empty()||nodes.empty()||nodes.size()!=correction_bindings.size()||
       nodes.size()!=new_instance_ids.size())return reject("BRIDGE_GRAPH_GEOMETRY_INVALID");
    const auto identity=m10_frozen::exact_native_graph_content(correction,correction_bindings,*registry);
    if(!identity)return reject("BRIDGE_LEGACY_GRAPH_UNAVAILABLE_IN_LIVE_REGISTRY");
    const bool user_terminal=fixed.back().module_type_id()=="rgsml.dsp.streaming-true-peak-limiter";
    const auto gap=fixed.size()-(user_terminal?1U:0U);
    std::vector<core::Uuid> reserved(protected_project_ids.begin(),protected_project_ids.end());
    std::vector<core::Uuid> semantics;
    const auto remember=[](std::vector<core::Uuid>& ids,core::Uuid id){
        if(id.is_nil()||std::find(ids.begin(),ids.end(),id)!=ids.end())return false;
        ids.push_back(id);return true;
    };
    for(const auto& n:nodes){
        if(n.owner()!=dsp::ModuleOwner::REFERENCE_MATCH||n.provenance()!=dsp::ModuleProvenance::REFERENCE_MATCH||
           n.link_state()!=dsp::ModuleLinkState::REF_LINKED||!n.semantic_node_id()||
           !remember(semantics,*n.semantic_node_id())||
           !remember(reserved,n.instance_id().uuid())||
           !remember(reserved,*n.semantic_node_id()))return reject("BRIDGE_LEGACY_OWNER_OR_ID_CONFLICT");
        // An inactive legacy processor is not an active correction.
        // Do not change its disposition by silently activating it.
        if(!n.active())return reject("BRIDGE_INACTIVE_LEGACY_NODE");
    }
    std::vector<OrdinaryAddition> additions;
    additions.reserve(nodes.size());
    for(std::size_t i=0;i<nodes.size();++i){
        const auto& node=nodes[i];
        const auto slot=slot_for_type(node.module_type_id());
        if(!slot||(*slot==Slot::p2&&(user_terminal||i+1U!=nodes.size())))return reject("BRIDGE_UNSUPPORTED_TYPE_OR_LIMITER_POSITION");
        additions.push_back({gap,new_instance_ids[i],std::string(node.module_type_id()),correction_bindings[i].parameters});
    }
    auto staged=stage_ordinary_additions(registry,manual,manual_bindings,additions,reserved,diagnostic);
    if(!staged)return {};
    return LegacyCorrectionOrdinaryBridge{std::move(*staged),std::move(additions),*identity};
}
} // namespace rgsml::app::l3_automatch::canonical
