#pragma once
#include "l3_canonical_inventory.hpp"
namespace rgsml::app::l3_automatch::canonical {
struct LegacyAudit final {
    bool observed{};
    bool order_conflict{},duplicate_eq{},gain_without_adjacent_target{};
    std::array<std::size_t,7> active_roles{};
};
// Only the actual REF_LINKED graph is inspected. Counts do not
// authorize merging, mapping, moving or removing any processor.
[[nodiscard]] inline LegacyAudit audit_legacy(const dsp::ProcessingChain& chain,
    std::span<const dsp::ModuleExecutionBinding> bindings) noexcept {
    LegacyAudit out;
    if(chain.context()!=dsp::ProcessingChainContext{dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED})return out;
    const auto nodes=chain.instances();
    if(nodes.size()!=bindings.size())return out;
    std::optional<std::size_t> last;
    for(std::size_t i=0;i<nodes.size();++i){
        const auto& node=nodes[i];
        if(!binding_matches_instance(node,bindings[i])||
           node.owner()!=dsp::ModuleOwner::REFERENCE_MATCH||
           node.link_state()!=dsp::ModuleLinkState::REF_LINKED)return {};
        if(!node.active())continue;
        const auto slot=slot_for_type(node.module_type_id());
        if(!slot)return {};
        const auto k=*slot_index(*slot);
        ++out.active_roles[k];
        if(last&&k<*last)out.order_conflict=true;
        last=k;
        if(*slot==Slot::input_gain){
            if(i+1U>=nodes.size()||!nodes[i+1U].active()||
               (nodes[i+1U].module_type_id()!=slot_types[0]&&nodes[i+1U].module_type_id()!=slot_types[6]))
                out.gain_without_adjacent_target=true;
        }
    }
    out.duplicate_eq=out.active_roles[1]>1U;
    out.observed=true;
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
