#pragma once
#include "l3_canonical_baseline.hpp"
#include <rgsml/dsp/module_parameter_codec.hpp>
#include <rgsml/project/project_document.hpp>
#include <rgsml/project/opaque_json_value.hpp>

namespace rgsml::app::l3_automatch::canonical {
// Nonpublishing carrier only. Project metadata and owner admission
// require a separate transaction; this is not a persistence receipt.
[[nodiscard]] inline std::optional<project::Chain> encode_instance_graph_carrier(
    core::Uuid chain_id,const dsp::ProcessingChain& chain,
    std::span<const dsp::ModuleExecutionBinding> bindings,const dsp::ModuleRegistry& registry) {
    const auto context=chain.context();
    if(chain_id.is_nil()||context.stage!=dsp::ProcessingStage::MASTER||
       (context.segment!=dsp::ChainSegment::MANUAL&&context.segment!=dsp::ChainSegment::REF_LINKED)||
       !m10_frozen::exact_native_graph_content(chain,bindings,registry))return {};
    const bool manual=context.segment==dsp::ChainSegment::MANUAL;
    project::Chain result;
    result.chainId=chain_id;result.stage="MASTER";result.segment=manual?"MANUAL":"REF_LINKED";
    result.revision=chain.revision();
    for(std::size_t i=0;i<bindings.size();++i) {
        const auto& node=chain.instances()[i];
        const auto& binding=bindings[i];
        if(manual?(node.owner()!=dsp::ModuleOwner::USER||
                   node.provenance()!=dsp::ModuleProvenance::MANUAL||
                   node.link_state()!=dsp::ModuleLinkState::UNLINKED||node.semantic_node_id().has_value()):
                  (node.owner()!=dsp::ModuleOwner::REFERENCE_MATCH||
                   node.provenance()!=dsp::ModuleProvenance::REFERENCE_MATCH||
                   node.link_state()!=dsp::ModuleLinkState::REF_LINKED||
                   !node.semantic_node_id()||node.semantic_node_id()->is_nil()))return {};
        const auto descriptor=registry.find_descriptor(node.module_type_id());
        if(!descriptor||!registry.create_module(node.module_type_id(),binding.parameters))return {};
        const auto& d=descriptor.value()->get();
        if(!d.algorithm_version()||!d.parameter_schema_id())return {};
        const auto encoded=dsp::encode_module_parameters_json(binding.parameters);
        if(!encoded)return {};
        const auto opaque=project::OpaqueJsonValue::parse(*encoded.value());
        if(!opaque)return {};
        const auto decoded=dsp::decode_module_parameters_json(*d.parameter_schema_id(),opaque.value()->canonical_utf8());
        if(!decoded||*decoded.value()!=binding.parameters)return {};
        project::Module module;
        module.instanceId=node.instance_id().uuid();module.typeId=std::string(node.module_type_id());
        module.enabled=node.enabled();module.userBypass=node.user_bypass();
        module.controllerSuspended=node.controller_suspended();module.domainSuspended=node.domain_suspended();
        module.owner=manual?"USER":"REFERENCE_MATCH";module.provenance=manual?"MANUAL":"REFERENCE_MATCH";
        module.linkState=manual?"UNLINKED":"REF_LINKED";module.semanticNodeId=node.semantic_node_id();
        module.algorithmVersion=std::string(*d.algorithm_version());module.parameterSchemaId=std::string(*d.parameter_schema_id());
        module.parameters=*opaque.value();
        result.modules.push_back(std::move(module));
    }
    return result;
}
// Keep the existing canonical Product admission intact. The instance
// carrier above is reusable for nonpublishing topology experiments.
[[nodiscard]] inline std::optional<project::Chain> encode_project_chain(
    core::Uuid chain_id,const dsp::ProcessingChain& chain,
    std::span<const dsp::ModuleExecutionBinding> bindings,const dsp::ModuleRegistry& registry) {
    if(chain.context().segment==dsp::ChainSegment::MANUAL&&!inspect(chain,bindings).usable())return {};
    return encode_instance_graph_carrier(chain_id,chain,bindings,registry);
}
} // namespace rgsml::app::l3_automatch::canonical
