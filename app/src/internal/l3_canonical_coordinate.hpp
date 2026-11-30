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
[[nodiscard]] inline std::optional<CoordinateBinding> bind_coordinate(
    const CandidateDraft& center,const CoordinateRequest& request,std::int64_t sample_rate) {
    using F=m09_frozen::NativeField;
    if(request.field==F::p2_ceiling_db_tp||
       (request.field==F::frequency_hz)!=request.frequency_bounds.has_value()||
       (request.band&&request.band->is_nil()))return {};
    if(sample_rate!=44100&&sample_rate!=48000&&sample_rate!=88200&&sample_rate!=96000&&
       sample_rate!=176400&&sample_rate!=192000)return {};
    const auto inventory=inspect(center.chain,center.bindings);
    const auto k=slot_index(request.slot);
    if(!inventory.complete()||!k||!inventory.positions[*k])return {};
    const auto i=*inventory.positions[*k];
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
