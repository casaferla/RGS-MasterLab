#pragma once
#include "l3_ordinary_primary_project_identity.hpp"
#include "l3_canonical_project_chain_decode.hpp"
#include <rgsml/project/project_snapshot.hpp>

namespace rgsml::app::l3_automatch::canonical {
// Private clean-project preparation only. A successful typed roundtrip
// never grants live Project Open, Apply or M13 authority.
[[nodiscard]] inline OrdinaryPrimaryIdentity ordinary_primary_identity_of(const MasteringChainState& s) {
    return {s.chain_id(),{s.gain_instance_id(),s.eq_instance_id(),s.compressor_instance_id(),
        s.dynamic_eq_instance_id(),s.transient_shaper_instance_id(),s.stereo_ms_instance_id(),
        s.streaming_p2_preview_instance_id(),s.native_mbeq_instance_id()}};
}
[[nodiscard]] inline bool ordinary_primary_identity_equal(const OrdinaryPrimaryIdentity& a,
    const OrdinaryPrimaryIdentity& b) {
    return a.chain_id==b.chain_id&&a.ids.gain==b.ids.gain&&a.ids.eq==b.ids.eq&&
        a.ids.compressor==b.ids.compressor&&a.ids.dynamic_eq==b.ids.dynamic_eq&&
        a.ids.transient==b.ids.transient&&a.ids.stereo==b.ids.stereo&&a.ids.p2==b.ids.p2&&a.ids.native_mbeq==b.ids.native_mbeq;
}
// A newly materialized streaming limiter may fill the previously absent
// primary identity. All already installed primary identities are immutable.
[[nodiscard]] inline bool ordinary_primary_identity_preserved(const OrdinaryPrimaryIdentity& before,
    const OrdinaryPrimaryIdentity& after) {
    auto expected=after;
    if(!before.ids.p2)expected.ids.p2.reset();
    return ordinary_primary_identity_equal(before,expected);
}
[[nodiscard]] inline std::vector<core::Uuid> ordinary_external_project_ids(const project::ProjectDocument& doc) {
    std::vector<core::Uuid> result{doc.projectId};
    const auto append=[&](core::Uuid id){
        if(std::find(result.begin(),result.end(),id)==result.end())result.push_back(id);
    };
    for(const auto& resource:doc.resources)append(resource.resourceId);
    for(const auto& reference:doc.references.items)append(reference.referenceId);
    for(const auto& region:doc.timeSelections.auditionRegions)append(region.regionId);
    return result;
}
[[nodiscard]] inline bool clean_ordinary_project_scope(const project::ProjectDocument& doc) {
    // Existing owned legacy segments and foreign pipelines need their own
    // migration authority. Never delete them just to create an expanded chain.
    return doc.pipeline.masteringChainId&&doc.chains.size()==1U&&
        doc.chains.front().chainId==*doc.pipeline.masteringChainId&&
        doc.chains.front().stage=="MASTER"&&doc.chains.front().segment=="MANUAL"&&
        !doc.pipeline.repairChainId&&!doc.pipeline.conditioningChainId&&
        !doc.activeProfileApplication&&doc.referenceMatch==project::OpaqueJsonValue::empty_object();
}

[[nodiscard]] inline std::optional<MasteringChainState> stage_expanded_ordinary_project_restore(
    const project::ProjectSnapshot& saved,std::shared_ptr<const dsp::ModuleRegistry> registry) {
    const auto& doc=saved.document();
    if(!clean_ordinary_project_scope(doc)||!registry)return {};
    const auto primary=read_ordinary_primary_identity(doc.extensions);
    if(!primary||!primary.value()->has_value()||primary.value()->value().chain_id!=doc.chains.front().chainId)return {};
    const auto decoded=decode_ordinary_instance_graph_carrier(doc.chains.front(),registry);
    if(!decoded)return {};
    const auto reserved=ordinary_external_project_ids(doc);
    auto restored=MasteringChainState::restore_ordinary_instance_graph(registry,decoded->chain_id,
        decoded->chain,decoded->bindings,primary.value()->value().ids,reserved);
    if(!restored)return {};
    const auto exact=encode_instance_graph_carrier(restored.value()->chain_id(),restored.value()->chain(),
        restored.value()->execution_bindings(),*registry);
    if(!exact||!m12_frozen::exact_project_chain_equal(doc.chains.front(),*exact))return {};
    return std::move(*restored.value());
}

struct ExpandedOrdinaryProjectDraft final {
    project::ProjectSnapshot before,after;
    MasteringChainState staged_state;
    [[nodiscard]] bool before_matches(const project::ProjectSnapshot& current) const {
        return m12_frozen::m12_exact_project_snapshot_equal(before,current);
    }
    [[nodiscard]] constexpr bool authorizes_project_commit()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<ExpandedOrdinaryProjectDraft> prepare_expanded_ordinary_additions_project(
    const project::ProjectSnapshot& before,const MasteringChainState& live,
    const dsp::ProcessingChain& proposed_graph,std::span<const dsp::ModuleExecutionBinding> proposed_bindings) {
    const auto& original=before.document();
    const auto registry=live.registry_snapshot();
    if(!registry||!clean_ordinary_project_scope(original)||*original.pipeline.masteringChainId!=live.chain_id())return {};
    const auto prior=encode_instance_graph_carrier(live.chain_id(),live.chain(),live.execution_bindings(),*registry);
    if(!prior||!m12_frozen::exact_project_chain_equal(*prior,original.chains.front()))return {};
    const auto primary=read_ordinary_primary_identity(original.extensions);
    if(!primary)return {};
    if(primary.value()->has_value()&&!ordinary_primary_identity_equal(primary.value()->value(),ordinary_primary_identity_of(live)))return {};
    const auto reserved=ordinary_external_project_ids(original);
    auto staged=live.prepare_ordinary_additions_state(proposed_graph,proposed_bindings,reserved);
    if(!staged)return {};
    const auto carrier=encode_instance_graph_carrier(staged.value()->chain_id(),staged.value()->chain(),
        staged.value()->execution_bindings(),*registry);
    const auto extensions=with_ordinary_primary_identity(original.extensions,ordinary_primary_identity_of(*staged.value()));
    if(!carrier||!extensions)return {};
    auto proposed=original;
    proposed.chains.front()=*carrier;
    proposed.extensions=*extensions.value();
    auto after=project::ProjectSnapshot::create(std::move(proposed),before.optional_entries());
    if(!after)return {};
    const auto independent=stage_expanded_ordinary_project_restore(*after.value(),registry);
    if(!independent||!ordinary_primary_identity_equal(ordinary_primary_identity_of(*independent),
         ordinary_primary_identity_of(*staged.value()))||
       independent->execution_bindings()!=staged.value()->execution_bindings())return {};
    return ExpandedOrdinaryProjectDraft{before,std::move(*after.value()),std::move(*staged.value())};
}
} // namespace rgsml::app::l3_automatch::canonical
