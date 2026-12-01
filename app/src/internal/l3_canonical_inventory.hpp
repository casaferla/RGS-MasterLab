#pragma once
#include "l3_canonical_slots.hpp"
#include "l3_automatch_typed_gain_trial.hpp"
namespace rgsml::app::l3_automatch::canonical {
enum class InventoryStatus:std::uint8_t {
    ready,missing_p2,wrong_segment,binding_mismatch,unknown_type,
    duplicate_slot,unexpected_order,missing_slot,nonmanual_owner
};
struct Inventory final {
    InventoryStatus status{InventoryStatus::missing_slot};
    std::array<std::optional<std::size_t>,7> positions{};
    [[nodiscard]] bool complete()const noexcept{return status==InventoryStatus::ready;}
    [[nodiscard]] bool usable()const noexcept{return complete()||status==InventoryStatus::missing_p2;}
    [[nodiscard]] bool has_p2()const noexcept{return usable()&&positions[6].has_value();}
};
// Observes the CURRENT ordinary order, not a decision to freeze that
// order for the future solver. Six ordinary slots are valid; absent
// optional P2 remains observable, never synthesized.
[[nodiscard]] inline Inventory inspect(const dsp::ProcessingChain& chain,
    std::span<const dsp::ModuleExecutionBinding> bindings) noexcept {
    Inventory out;
    if(chain.context()!=dsp::ProcessingChainContext{dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL}){
        out.status=InventoryStatus::wrong_segment;return out;
    }
    const auto nodes=chain.instances();
    if(nodes.size()!=bindings.size()){out.status=InventoryStatus::binding_mismatch;return out;}
    for(std::size_t i=0;i<nodes.size();++i){
        const auto& n=nodes[i];
        if(n.owner()!=dsp::ModuleOwner::USER||n.provenance()!=dsp::ModuleProvenance::MANUAL||
           n.link_state()!=dsp::ModuleLinkState::UNLINKED||n.semantic_node_id()){
            out.status=InventoryStatus::nonmanual_owner;return out;
        }
        const auto slot=slot_for_type(n.module_type_id());
        if(!slot){out.status=InventoryStatus::unknown_type;return out;}
        const auto k=*slot_index(*slot);
        if(out.positions[k]){out.status=InventoryStatus::duplicate_slot;return out;}
        if(!binding_matches_instance(n,bindings[i])){out.status=InventoryStatus::binding_mismatch;return out;}
        out.positions[k]=i;
    }
    for(std::size_t k=0;k<6;++k)
        if(!out.positions[k]){out.status=InventoryStatus::missing_slot;return out;}
    for(std::size_t k=0;k<out.positions.size();++k)
        if(out.positions[k]&&*out.positions[k]!=k){out.status=InventoryStatus::unexpected_order;return out;}
    out.status=out.positions[6]?InventoryStatus::ready:InventoryStatus::missing_p2;
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
