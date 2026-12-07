#pragma once
#include "l3_canonical_mbeq_v2_d10.hpp"
#include "l3_canonical_host_seed_output.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_coordinate_decode.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A typed hypothesis, not a measured result. The ordinary owner-issued
// IDs and original graph are mandatory; no legacy PEQ role is repurposed.
[[nodiscard]] inline std::optional<AnchoredOrdinarySeed> stage_v2_mbeq_seed(
    const EngineSeedRequest& request,const dsp::MultiBandEqParameters& payload,
    dsp::ModuleInstanceId instance) {
    const auto& base=request.baseline;
    if(!base.registry||!base.registry->has_factory(multiband_eq_type)||
       !request.corrective[0]||!request.permissions.allow_ordinary_additions)return {};
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    if(!allowed.allow_payload_change[1]||!allowed.allow_activation[1])return {};
    const auto protected_ids=seed_protected_ids(base,request.project_ids);
    if(!protected_ids)return {};
    const auto gap=base.chain.instances().size()-(base.inventory.has_p2()?1U:0U);
    const OrdinaryAddition add{gap,instance,std::string(multiband_eq_type),payload};
    const auto graph=stage_ordinary_additions(base.registry,base.chain,base.bindings,
        std::span<const OrdinaryAddition>{&add,1},*protected_ids);
    if(!graph)return {};
    const CandidateDraft draft{graph->registry,graph->chain,graph->bindings,
        graph->before_identity,graph->after_identity};
    if(!direct_endpoint_candidate_permitted(base,draft,allowed,request.corrective))return {};
    std::vector<CoordinateRequest> requests;
    for(const auto& band:payload.bands()){
        if(!band.enabled()||band.routing()!=dsp::EqRouting::STEREO||
           band.filter_type()!=dsp::EqFilterType::BELL)return {};
        requests.push_back({Slot::peq,instance,m09_frozen::NativeField::gain_db,band.band_id(),{},{}});
    }
    const auto anchor=search_coordinates(base,draft,requests,request.sample_rate,allowed);
    if(!anchor||anchor->bindings.size()!=payload.bands().size())return {};
    std::vector<double> center;
    for(const auto& c:anchor->bindings)center.push_back(c.initial_u);
    const auto decoded=decode_coordinates(base,draft,*anchor,center);
    if(!decoded||decoded->candidate_identity!=draft.candidate_identity)return {};
    return AnchoredOrdinarySeed{{{},SeedDisposition::ready,draft},*anchor};
}
} // namespace rgsml::app::l3_automatch::canonical
