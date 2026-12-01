#pragma once
#include "l3_canonical_project_chain_codec.hpp"
#include "l3_m12_project_transaction_draft.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Independent decode of persisted MANUAL graph: no candidate bindings
// or GUI default values are used to reconstruct the stored DSP state.
[[nodiscard]] inline std::optional<Baseline> decode_ordinary_project_chain(
    const project::Chain& stored,std::shared_ptr<const dsp::ModuleRegistry> registry) {
    if(!registry||stored.chainId.is_nil()||stored.stage!="MASTER"||stored.segment!="MANUAL")return {};
    std::vector<dsp::ModuleInstance> nodes;
    std::vector<dsp::ModuleExecutionBinding> bindings;
    for(const auto& module:stored.modules) {
        if(module.owner!="USER"||module.provenance!="MANUAL"||module.linkState!="UNLINKED"||
           module.semanticNodeId||!module.algorithmVersion||!module.parameterSchemaId)return {};
        const auto id=dsp::ModuleInstanceId::from_uuid(module.instanceId);
        const auto descriptor=registry->find_descriptor(module.typeId);
        if(!id||!descriptor)return {};
        const auto& d=descriptor.value()->get();
        if(!d.algorithm_version()||!d.parameter_schema_id()||
           *d.algorithm_version()!=*module.algorithmVersion||*d.parameter_schema_id()!=*module.parameterSchemaId)return {};
        auto parameters=dsp::decode_module_parameters_json(*module.parameterSchemaId,module.parameters.canonical_utf8());
        if(!parameters||!registry->create_module(module.typeId,*parameters.value()))return {};
        auto node=dsp::ModuleInstance::create({*id.value(),module.typeId,module.enabled,module.userBypass,
            module.controllerSuspended,module.domainSuspended,dsp::ModuleProvenance::MANUAL,
            dsp::ModuleOwner::USER,dsp::ModuleLinkState::UNLINKED,std::nullopt,{}});
        if(!node)return {};
        nodes.push_back(std::move(*node.value()));
        bindings.push_back({*id.value(),std::move(*parameters.value())});
    }
    auto graph=dsp::ProcessingChain::restore(*registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL},stored.revision,std::move(nodes));
    if(!graph)return {};
    auto result=capture(registry,*graph.value(),bindings);
    if(!result)return {};
    const auto encoded=encode_project_chain(stored.chainId,result->chain,result->bindings,*registry);
    if(!encoded||!m12_frozen::exact_project_chain_equal(stored,*encoded))return {};
    return result;
}
} // namespace rgsml::app::l3_automatch::canonical
