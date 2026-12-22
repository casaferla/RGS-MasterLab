#pragma once
#include "l3_canonical_inventory.hpp"
#include "l3_m10_exact_native_graph_content.hpp"
#include <memory>
namespace rgsml::app::l3_automatch::canonical {
struct Baseline final {
    // Shared registry outlives ProcessingChain's non-owning registry.
    std::shared_ptr<const dsp::ModuleRegistry> registry;
    dsp::ProcessingChain chain;
    std::vector<dsp::ModuleExecutionBinding> bindings;
    m10_frozen::ExactCacheBytes graph_identity;
    Inventory inventory;
    std::optional<dsp::ModuleInstanceId> native_mbeq{};
    [[nodiscard]] bool matches(const dsp::ProcessingChain& current,
        std::span<const dsp::ModuleExecutionBinding> current_bindings)const {
        if(!registry)return false;
        const auto exact=m10_frozen::exact_native_graph_content(current,current_bindings,*registry);
        return exact&&*exact==graph_identity;
    }
};
// No resource/epoch/owner attestation and no render permission.
[[nodiscard]] inline std::optional<Baseline> capture(
    std::shared_ptr<const dsp::ModuleRegistry> registry,const dsp::ProcessingChain& chain,
    std::span<const dsp::ModuleExecutionBinding> bindings) {
    if(!registry)return {};
    const auto inventory=inspect(chain,bindings);
    if(!inventory.usable())return {};
    const auto identity=m10_frozen::exact_native_graph_content(chain,bindings,*registry);
    if(!identity)return {};
    const auto nodes=chain.instances();
    auto copy=dsp::ProcessingChain::restore(*registry,chain.context(),chain.revision(),
        {nodes.begin(),nodes.end()});
    if(!copy)return {};
    return Baseline{std::move(registry),std::move(*copy.value()),
        {bindings.begin(),bindings.end()},*identity,inventory};
}
// The additive engine may run again on a previously expanded project.
// Primary slot UUIDs are explicit persisted roles, never inferred from
// the first occurrence of a module type. Do not feed this inventory to
// the original singleton-slot coordinate solver.
[[nodiscard]] inline std::optional<Baseline> capture_additive_baseline(
    std::shared_ptr<const dsp::ModuleRegistry> registry,const dsp::ProcessingChain& chain,
    std::span<const dsp::ModuleExecutionBinding> bindings,
    const std::array<std::optional<dsp::ModuleInstanceId>,7>& primary,
    std::optional<dsp::ModuleInstanceId> native_mbeq={}) {
    if(!registry||chain.context()!=dsp::ProcessingChainContext{dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL})return {};
    const auto nodes=chain.instances();
    if(nodes.size()!=bindings.size()||nodes.size()<6U)return {};
    Inventory inventory;
    for(std::size_t k=0;k<6U;++k)if(!primary[k])return {};
    for(std::size_t i=0;i<nodes.size();++i){
        const auto& node=nodes[i];
        if(node.owner()!=dsp::ModuleOwner::USER||node.provenance()!=dsp::ModuleProvenance::MANUAL||
           node.link_state()!=dsp::ModuleLinkState::UNLINKED||node.semantic_node_id()||
           !binding_matches_instance(node,bindings[i]))return {};
        const auto slot=slot_for_type(node.module_type_id());
        if(!slot){
            // A typed MBEQ is a variable ordinary addition, never a
            // replacement for the explicitly identified primary PEQ.
            if(node.module_type_id()==multiband_eq_type&&
                std::none_of(primary.begin(),primary.end(),[&](const auto& id){
                    return id&&*id==node.instance_id();}))continue;
            return {};
        }
        const auto k=*slot_index(*slot);
        if(primary[k]&&node.instance_id()==*primary[k]){
            if(inventory.positions[k])return {};
            inventory.positions[k]=i;
        }else if(*slot==Slot::p2)return {};
        if(*slot==Slot::p2&&i+1U!=nodes.size())return {};
    }
    std::optional<std::size_t> last;
    for(std::size_t k=0;k<7U;++k){
        if(primary[k].has_value()!=inventory.positions[k].has_value())return {};
        if(inventory.positions[k]){
            if(last&&*last>=*inventory.positions[k])return {};
            last=inventory.positions[k];
        }
    }
    if(native_mbeq){
        const auto node=std::find_if(nodes.begin(),nodes.end(),[&](const auto& n){
            return n.instance_id()==*native_mbeq&&n.module_type_id()==multiband_eq_type;
        });
        if(node==nodes.end())return {};
    }
    inventory.status=inventory.positions[6]?InventoryStatus::ready:InventoryStatus::missing_p2;
    const auto identity=m10_frozen::exact_native_graph_content(chain,bindings,*registry);
    if(!identity)return {};
    auto copy=dsp::ProcessingChain::restore(*registry,chain.context(),chain.revision(),{nodes.begin(),nodes.end()});
    if(!copy)return {};
    return Baseline{std::move(registry),std::move(*copy.value()),{bindings.begin(),bindings.end()},*identity,inventory,native_mbeq};
}
} // namespace rgsml::app::l3_automatch::canonical
