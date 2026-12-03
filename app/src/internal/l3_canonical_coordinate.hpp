#pragma once
#include "l3_canonical_apply_preflight.hpp"
#include "l3_m09_native_automatic_coordinate.hpp"
namespace rgsml::app::l3_automatch::canonical {
struct CoordinateRequest final {
    Slot slot;
    dsp::ModuleInstanceId instance;
    m09_frozen::NativeField field;
    std::optional<core::Uuid> band;
    std::optional<m09_frozen::NativeFrequencyBounds> frequency_bounds;
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy;
};
struct CoordinateBinding final {
    CoordinateRequest request;
    m10_frozen::CoordinateTransform transform;
    double initial_physical{},initial_u{},reference_u{},weight{};
};
// Address a processor by its immutable instance ID, not its family position.
[[nodiscard]] inline std::optional<std::size_t> coordinate_instance_position(
    const CandidateDraft& center,const CoordinateRequest& request) {
    const auto nodes=center.chain.instances();
    if(center.chain.context()!=dsp::ProcessingChainContext{dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL}||
       nodes.size()!=center.bindings.size()||!slot_index(request.slot))return {};
    std::optional<std::size_t> position;
    for(std::size_t i=0;i<nodes.size();++i){
        const auto& node=nodes[i];
        if(node.instance_id()!=request.instance)continue;
        if(position||slot_for_type(node.module_type_id())!=request.slot||
           node.owner()!=dsp::ModuleOwner::USER||node.provenance()!=dsp::ModuleProvenance::MANUAL||
           node.link_state()!=dsp::ModuleLinkState::UNLINKED||node.semantic_node_id()||
           !binding_matches_instance(node,center.bindings[i]))return {};
        position=i;
    }
    return position;
}
[[nodiscard]] inline std::optional<CoordinateBinding> bind_coordinate(
    const CandidateDraft& center,const CoordinateRequest& request,std::int64_t sample_rate) {
    using F=m09_frozen::NativeField;
    if(request.field==F::p2_ceiling_db_tp||
       (request.field==F::frequency_hz)!=request.frequency_bounds.has_value()||
       (request.band&&request.band->is_nil()))return {};
    if(sample_rate!=44100&&sample_rate!=48000&&sample_rate!=88200&&sample_rate!=96000&&
       sample_rate!=176400&&sample_rate!=192000)return {};
    const auto position=coordinate_instance_position(center,request);
    if(!position)return {};
    const auto i=*position;
    const auto& node=center.chain.instances()[i];
    if(!node.active()||node.instance_id()!=request.instance||
       (request.slot==Slot::p2)!=request.p2_policy.has_value())return {};
    const auto& payload=center.bindings[i].parameters;
    const auto rule=m09_frozen::native_automatic_coordinate_rule(payload,request.field,request.band,
        request.frequency_bounds,sample_rate,request.p2_policy?&*request.p2_policy:nullptr);
    const auto physical=m09_frozen::read_native_physical_field(payload,request.field,request.band);
    if(!rule||!physical)return {};
    const auto transform=m10_frozen::CoordinateTransform::create(rule->kind,rule->lower,rule->upper);
    if(!transform)return {};
    const auto u=transform->to_normalized(*physical);
    const auto ref=transform->to_normalized(rule->fixed_reference.value_or(*physical));
    if(!u||!ref||!std::isfinite(rule->reference_weight)||rule->reference_weight<=0.0)return {};
    return CoordinateBinding{request,*transform,*physical,*u,*ref,rule->reference_weight};
}
} // namespace rgsml::app::l3_automatch::canonical
