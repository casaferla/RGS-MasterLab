#pragma once
#include "l3_canonical_slots.hpp"
#include "l3_m10_exact_native_graph_content.hpp"
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <algorithm>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rgsml::app::l3_automatch::canonical {
// All seven streaming families must exist in the actual ordinary
// registry before a full legacy recovery search is admitted. A private
// search registry can extend capabilities but cannot install a Product
// factory after the owner has been captured.
[[nodiscard]] inline bool ordinary_streaming_registry_complete(const dsp::ModuleRegistry& registry) {
    for(const auto type:slot_types){
        const auto descriptor=registry.find_descriptor(type);
        if(!descriptor||!registry.has_factory(type))return false;
        const auto& d=descriptor.value()->get();
        const auto segments=d.allowed_segments();
        if(std::find(segments.begin(),segments.end(),dsp::ChainSegment::MANUAL)==segments.end()||
           !d.algorithm_version()||!d.parameter_schema_id())return false;
    }
    return true;
}
// Private topology staging: reuse the existing ordinary ModuleInstance,
// typed binding, registry and graph identity. Position is a gap in the
// original graph, not an index mutated by an earlier insertion.
inline constexpr std::size_t kMaxAdditionalOrdinaryProcessors=8U;
struct OrdinaryAddition final {
    std::size_t original_gap{};
    dsp::ModuleInstanceId instance;
    std::string type;
    dsp::ModuleParameterPayload parameters;
};
struct StagedOrdinaryAdditions final {
    std::shared_ptr<const dsp::ModuleRegistry> registry;
    dsp::ProcessingChain chain;
    std::vector<dsp::ModuleExecutionBinding> bindings;
    m10_frozen::ExactCacheBytes before_identity,after_identity;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
[[nodiscard]] inline std::optional<StagedOrdinaryAdditions> stage_ordinary_additions(
    std::shared_ptr<const dsp::ModuleRegistry> registry,
    const dsp::ProcessingChain& before,
    std::span<const dsp::ModuleExecutionBinding> bindings,
    std::span<const OrdinaryAddition> additions,
    std::span<const core::Uuid> protected_ids={},std::string* diagnostic=nullptr) {
    if(diagnostic)diagnostic->clear();
    const auto reject=[&](const char* reason)->std::optional<StagedOrdinaryAdditions>{
        if(diagnostic)*diagnostic=reason;
        return {};
    };
    if(!registry||additions.empty()||
       before.context()!=dsp::ProcessingChainContext{dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL}||
       before.revision()==(std::numeric_limits<std::uint64_t>::max)())return reject("ADDITIONS_INPUT_INVALID");
    const auto identity=m10_frozen::exact_native_graph_content(before,bindings,*registry);
    if(!identity)return reject("ADDITIONS_BASELINE_IDENTITY_UNAVAILABLE");
    const auto prior=before.instances();
    std::vector<core::Uuid> used(protected_ids.begin(),protected_ids.end());
    if(std::any_of(used.begin(),used.end(),[](const auto& value){return value.is_nil();}))return reject("ADDITIONS_NIL_PROTECTED_ID");
    const auto remember=[&](core::Uuid value,bool require_fresh) {
        if(value.is_nil())return false;
        if(std::find(used.begin(),used.end(),value)!=used.end())return !require_fresh;
        used.push_back(value);return true;
    };
    const auto remember_bands=[&](const dsp::ModuleParameterPayload& payload,bool require_fresh) {
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&payload))
            for(const auto& band:eq->bands())if(!remember(band.band_id(),require_fresh))return false;
        if(const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&payload))
            for(const auto& band:eq->bands())if(!remember(band.band_id(),require_fresh))return false;
        if(const auto* eq=std::get_if<dsp::DynamicEqParameters>(&payload))
            for(const auto& band:eq->bands())if(!remember(band.spec().band_id,require_fresh))return false;
        return true;
    };
    for(std::size_t i=0;i<prior.size();++i) {
        if(prior[i].owner()!=dsp::ModuleOwner::USER||
           prior[i].provenance()!=dsp::ModuleProvenance::MANUAL||
           prior[i].link_state()!=dsp::ModuleLinkState::UNLINKED||
           prior[i].semantic_node_id()||!ordinary_streaming_type(prior[i].module_type_id())||
           !remember(prior[i].instance_id().uuid(),false)||
           !remember_bands(bindings[i].parameters,false))return reject("ADDITIONS_BASELINE_NODE_INVALID");
    }
    std::vector<dsp::ModuleInstance> nodes;
    std::vector<dsp::ModuleExecutionBinding> next;
    nodes.reserve(prior.size()+additions.size());
    next.reserve(bindings.size()+additions.size());
    std::size_t cursor=0;
    for(std::size_t gap=0;gap<=prior.size();++gap) {
        while(cursor<additions.size()&&additions[cursor].original_gap==gap) {
            const auto& add=additions[cursor++];
            const auto role=slot_for_type(add.type);
            if(!ordinary_streaming_type(add.type))return reject("ADDITIONS_UNKNOWN_STREAMING_TYPE");
            if(!remember(add.instance.uuid(),true))return reject("ADDITIONS_INSTANCE_ID_COLLISION");
            if(!remember_bands(add.parameters,true))return reject("ADDITIONS_BAND_ID_COLLISION");
            // Existing P2 remains untouched. At most one newly proposed
            // streaming limiter, and only at the terminal gap.
            if(role==Slot::p2&&(gap!=prior.size()||
               std::any_of(prior.begin(),prior.end(),[](const auto& n){return slot_for_type(n.module_type_id())==Slot::p2;})||
               cursor!=additions.size()))return reject("ADDITIONS_STREAMING_LIMITER_PLACEMENT_CONFLICT");
            auto instance=dsp::ModuleInstance::create_manual(add.instance,add.type);
            if(!instance)return reject("ADDITIONS_MANUAL_INSTANCE_CREATION_FAILED");
            dsp::ModuleExecutionBinding binding{add.instance,add.parameters};
            if(!binding_matches_instance(*instance.value(),binding))return reject("ADDITIONS_TYPED_BINDING_INVALID");
            if(!registry->has_factory(add.type))return reject("ADDITIONS_LIVE_FACTORY_UNAVAILABLE");
            if(!registry->create_module(add.type,binding.parameters))return reject("ADDITIONS_LIVE_FACTORY_REJECTED_PAYLOAD");
            nodes.push_back(std::move(*instance.value()));
            next.push_back(std::move(binding));
        }
        if(gap<prior.size()){nodes.push_back(prior[gap]);next.push_back(bindings[gap]);}
    }
    if(cursor!=additions.size())return reject("ADDITIONS_INVALID_GAP");
    auto graph=dsp::ProcessingChain::restore(*registry,before.context(),before.revision()+1U,std::move(nodes));
    if(!graph)return reject("ADDITIONS_CHAIN_RESTORE_REJECTED"); // registry placement and single-active rules
    const auto after=m10_frozen::exact_native_graph_content(*graph.value(),next,*registry);
    if(!after)return reject("ADDITIONS_CANDIDATE_IDENTITY_UNAVAILABLE");
    return StagedOrdinaryAdditions{std::move(registry),std::move(*graph.value()),std::move(next),*identity,*after};
}
// Recover a proposal from the exact graph delta, not from caller-provided
// addition claims. Existing nodes and their typed bindings must be unchanged.
// This also protects previously materialized ordinary processors.
[[nodiscard]] inline std::optional<std::vector<OrdinaryAddition>> reconstruct_ordinary_additions(
    std::shared_ptr<const dsp::ModuleRegistry> registry,
    const dsp::ProcessingChain& before,std::span<const dsp::ModuleExecutionBinding> before_bindings,
    const dsp::ProcessingChain& after,std::span<const dsp::ModuleExecutionBinding> after_bindings,
    std::span<const core::Uuid> protected_ids={}) {
    const auto old=before.instances(),next=after.instances();
    if(!registry||before_bindings.size()!=old.size()||after_bindings.size()!=next.size()||
       next.size()<=old.size()||before.context()!=after.context())return {};
    std::vector<OrdinaryAddition> additions;
    std::size_t cursor=0;
    for(std::size_t i=0;i<next.size();++i){
        if(after_bindings[i].instance_id!=next[i].instance_id())return {};
        if(cursor<old.size()&&old[cursor].instance_id()==next[i].instance_id()){
            if(old[cursor]!=next[i]||before_bindings[cursor]!=after_bindings[i])return {};
            ++cursor;
        }else additions.push_back({cursor,next[i].instance_id(),
            std::string(next[i].module_type_id()),after_bindings[i].parameters});
    }
    if(cursor!=old.size())return {};
    const auto staged=stage_ordinary_additions(registry,before,before_bindings,additions,protected_ids);
    if(!staged||staged->chain.revision()!=after.revision()||
       !std::equal(staged->chain.instances().begin(),staged->chain.instances().end(),next.begin(),next.end())||
       !std::equal(staged->bindings.begin(),staged->bindings.end(),after_bindings.begin(),after_bindings.end()))return {};
    return additions;
}
} // namespace rgsml::app::l3_automatch::canonical
