#pragma once
// Immutable native M09 seed graph + exact canonical coordinate map.
// All transforms, reference anchors and stable parameter IDs come from
// M09's accepted inventory, not the current incumbent or GUI defaults.
#include "l3_m09_native_coordinate_payload.hpp"
#include "l3_m10_preserved_native_refinement.hpp"
#include "l3_m10_frozen_coordinate_transform.hpp"
#include <set>
#include <algorithm>

namespace rgsml::app::l3_automatch::m09_frozen {
struct NativeSeedCoordinate final {
    m10_frozen::Coordinate canonical;
    m10_frozen::CoordinateTransform transform;
    dsp::ModuleInstanceId instance_id;
    NativeField field;
    std::optional<core::Uuid> band_id;
    double immutable_reference_u{};
    double reference_weight{};
    core::Uuid exact_allocated_semantic_node_id;
};
struct NativeTypedSeed final {
    std::shared_ptr<const dsp::ModuleRegistry> registry;
    m10_frozen::PreservedNativeGraph seed;
    std::vector<NativeSeedCoordinate> coordinates;
};
struct DecodedNativeSeedTrial final {
    m10_frozen::PreservedNativeGraph graph;
    std::vector<m10_frozen::ActiveReferenceCoordinate> references;
};
[[nodiscard]] inline std::optional<DecodedNativeSeedTrial>
decode_native_typed_seed(
    const NativeTypedSeed& seed,
    std::span<const m10_frozen::Coordinate> canonical_inventory,
    std::span<const double> normalized)
{
    if(!seed.registry||
       seed.seed.linked.context()!=dsp::ProcessingChainContext{
           dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED}||
       seed.seed.linked.instances().size()!=seed.seed.bindings.size()||
       seed.coordinates.size()!=canonical_inventory.size()||
       canonical_inventory.size()!=normalized.size()||
       !m10_frozen::m10_valid_sorted_coordinate_inventory(canonical_inventory))
        return std::nullopt;
    const auto nodes=seed.seed.linked.instances();
    auto bindings=seed.seed.bindings;
    std::vector<std::vector<NativePhysicalField>> fields(nodes.size());
    std::vector<m10_frozen::ActiveReferenceCoordinate> reference;
    reference.reserve(normalized.size());
    std::set<std::pair<std::vector<std::uint8_t>,std::vector<std::uint8_t>>> used;
    for(std::size_t i=0;i<canonical_inventory.size();++i) {
        const auto& c=canonical_inventory[i];
        const auto same=[&](const NativeSeedCoordinate& x){
            return x.canonical.semantic_node_id==c.semantic_node_id&&
                   x.canonical.stable_parameter_id==c.stable_parameter_id;
        };
        const auto found=std::find_if(seed.coordinates.begin(),seed.coordinates.end(),same);
        if(found==seed.coordinates.end()||
           found->canonical.normalized_u!=c.normalized_u||
           std::count_if(seed.coordinates.begin(),seed.coordinates.end(),same)!=1||
           !used.emplace(c.semantic_node_id,c.stable_parameter_id).second||
           !std::isfinite(found->reference_weight)||found->reference_weight<=0.0||
           !std::isfinite(found->immutable_reference_u)||
           found->immutable_reference_u<0.0||found->immutable_reference_u>1.0)
            return std::nullopt;
        const auto node=std::find_if(nodes.begin(),nodes.end(),[&](const auto& n){
            return n.instance_id()==found->instance_id;
        });
        if(node==nodes.end()||!node->active()||!node->semantic_node_id()||
           found->exact_allocated_semantic_node_id.is_nil()||
           *node->semantic_node_id()!=found->exact_allocated_semantic_node_id)
            return std::nullopt;
        const auto index=static_cast<std::size_t>(node-nodes.begin());
        const auto physical_seed=read_native_physical_field(
            bindings[index].parameters,found->field,found->band_id);
        if(!physical_seed||
           found->transform.to_normalized(*physical_seed)!=
               std::optional<double>{found->canonical.normalized_u})
            return std::nullopt;
        const auto physical=normalized[i]==found->canonical.normalized_u
            ?physical_seed:found->transform.from_normalized(normalized[i]);
        if(!physical)return std::nullopt;
        fields[index].push_back({found->field,found->band_id,*physical});
        reference.push_back({normalized[i],found->immutable_reference_u,found->reference_weight});
    }
    for(std::size_t i=0;i<nodes.size();++i) {
        if(!binding_matches_instance(nodes[i],bindings[i])||
           nodes[i].owner()!=dsp::ModuleOwner::REFERENCE_MATCH||
           nodes[i].provenance()!=dsp::ModuleProvenance::REFERENCE_MATCH||
           nodes[i].link_state()!=dsp::ModuleLinkState::REF_LINKED)
            return std::nullopt;
        auto payload=apply_native_physical_fields(bindings[i].parameters,fields[i]);
        if(!payload||!seed.registry->has_factory(nodes[i].module_type_id())||
           !seed.registry->create_module(nodes[i].module_type_id(),*payload))
            return std::nullopt;
        bindings[i].parameters=std::move(*payload);
    }
    return DecodedNativeSeedTrial{
        {seed.seed.linked,std::move(bindings)},std::move(reference)};
}
[[nodiscard]] inline std::optional<std::vector<m10_frozen::Coordinate>>
native_seed_inventory(const NativeTypedSeed& seed)
{
    std::vector<m10_frozen::Coordinate> inventory;
    inventory.reserve(seed.coordinates.size());
    for(const auto& coordinate:seed.coordinates)
        inventory.push_back(coordinate.canonical);
    const auto sorted=m10_frozen::m10_sort_exact_inventory(inventory);
    if(!sorted)return std::nullopt;
    std::vector<double> u;
    for(const auto& coordinate:*sorted)u.push_back(coordinate.normalized_u);
    const auto decoded=decode_native_typed_seed(seed,*sorted,u);
    if(!decoded||decoded->graph.bindings!=seed.seed.bindings)
        return std::nullopt;
    return sorted;
}
struct NativeArtisticComplexity final {
    std::uint32_t modules{},bands{};
};
[[nodiscard]] inline std::optional<NativeArtisticComplexity>
native_artistic_complexity(const m10_frozen::PreservedNativeGraph& graph)
{
    NativeArtisticComplexity out;
    const auto nodes=graph.linked.instances();
    if(nodes.size()!=graph.bindings.size())return std::nullopt;
    for(std::size_t i=0;i<nodes.size();++i) {
        if(!binding_matches_instance(nodes[i],graph.bindings[i])||
           nodes[i].owner()!=dsp::ModuleOwner::REFERENCE_MATCH||
           nodes[i].link_state()!=dsp::ModuleLinkState::REF_LINKED)
            return std::nullopt;
        if(!nodes[i].active())continue;
        ++out.modules;
        const auto& p=graph.bindings[i].parameters;
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&p))
            for(const auto& band:eq->bands()) {
                if(band.enabled())++out.bands;
            }
        if(const auto* deq=std::get_if<dsp::DynamicEqParameters>(&p))
            for(const auto& band:deq->bands()) {
                if(band.spec().enabled)++out.bands;
            }
    }
    if(!m10_frozen::complexity_cost(out.modules,out.bands))return std::nullopt;
    return out;
}
// The existing canonical M07-M09 serializer is supplied as the
// exact-key producer. It receives the actual decoded typed graph;
// it cannot inject a numerical objective or an artificial DSP count.
template<class SerializeCanonicalCurrent>
[[nodiscard]] inline std::optional<m10_frozen::PreservedNativeTrial>
build_native_typed_trial(
    const NativeTypedSeed& seed,
    std::span<const m10_frozen::Coordinate> inventory,
    std::span<const double> normalized,
    const m10_frozen::AuthoritativeCostInput& frozen_constraints,
    SerializeCanonicalCurrent&& serialize_current)
{
    auto decoded=decode_native_typed_seed(seed,inventory,normalized);
    if(!decoded)return std::nullopt;
    const auto complexity=native_artistic_complexity(decoded->graph);
    if(!complexity)return std::nullopt;
    auto key=std::invoke(std::forward<SerializeCanonicalCurrent>(serialize_current),
                         decoded->graph,inventory,normalized);
    if(!key||key->immutable_generation_and_policy.empty()||
       key->candidate_execution_content.empty()||key->canonical_current_tuple.empty()||
       key->topology_evidence_identity.empty())return std::nullopt;
    // Use actual typed coordinate-to-instance ownership rather than
    // parsing opaque semantic IDs or relying on module order.
    std::vector<unsigned> roles;
    roles.reserve(inventory.size());
    for(const auto& c:inventory) {
        const auto it=std::find_if(seed.coordinates.begin(),seed.coordinates.end(),[&](const auto& x){
            return x.canonical.semantic_node_id==c.semantic_node_id&&
                   x.canonical.stable_parameter_id==c.stable_parameter_id;
        });
        if(it==seed.coordinates.end())return {};
        const auto nodes=decoded->graph.linked.instances();
        const auto node=std::find_if(nodes.begin(),nodes.end(),[&](const auto& n){
            return n.instance_id()==it->instance_id;
        });
        if(node==nodes.end())return {};

        const auto index=static_cast<std::size_t>(node-nodes.begin());
        const auto& payload=decoded->graph.bindings[index].parameters;
        unsigned role=0U;
        if(std::holds_alternative<dsp::GainParameters>(payload))role=1U;
        else if(std::holds_alternative<dsp::StreamingTruePeakLimiterParameters>(payload))role=2U;
        else if(std::holds_alternative<dsp::DynamicEqParameters>(payload)||
                std::holds_alternative<dsp::CompressorParameters>(payload)||
                std::holds_alternative<dsp::TransientShaperParameters>(payload))role=3U;
        else if(std::holds_alternative<dsp::StereoMsParameters>(payload))role=4U;
        else if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&payload)) {
            if(!it->band_id)return {};
            const auto bands=eq->bands();
            const auto band=std::find_if(bands.begin(),bands.end(),[&](const auto& b){
                return b.band_id()==*it->band_id;
            });
            if(band==bands.end())return {};
            role=band->routing()==dsp::EqRouting::SIDE?4U:0U;
        }
        roles.push_back(role);
    }
    auto cost=frozen_constraints;
    cost.active_coordinates=std::move(decoded->references);
    cost.active_owned_modules=complexity->modules;
    cost.enabled_artistic_bands=complexity->bands;
    cost.canonical_current_tuple=key->canonical_current_tuple;
    cost.exact_topology_evidence_identity=key->topology_evidence_identity;
    return m10_frozen::PreservedNativeTrial{
        std::move(decoded->graph),std::move(*key),std::move(cost),true,std::move(roles)};
}
} // namespace rgsml::app::l3_automatch::m09_frozen
