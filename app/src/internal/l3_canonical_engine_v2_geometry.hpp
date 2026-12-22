#pragma once
#include "l3_canonical_engine_seed_contract.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_coordinate_payload.hpp"
#include "l3_canonical_search_coordinates.hpp"
#include "l3_canonical_host_seed_output.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Add typed shape coordinates only for bands already present in an
// admitted strength inventory. Preserve its existing coordinates and
// native bounds; no fabricated frequency interval or change of graph.
[[nodiscard]] inline std::optional<CoordinateInventory> v2_shape_inventory(
    const EngineSeedRequest& request,const CandidateDraft& center,const CoordinateInventory& initial) {
    using F=m09_frozen::NativeField;
    const auto& base=request.baseline;
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    if(initial.center_identity!=center.candidate_identity||initial.sample_rate!=request.sample_rate||
       !direct_endpoint_candidate_permitted(base,center,allowed,request.corrective))return {};
    std::vector<CoordinateRequest> requests;
    for(const auto& item:initial.bindings)requests.push_back(item.request);
    const auto validated=search_coordinates(base,center,requests,request.sample_rate,allowed);
    if(!validated||validated->bindings.size()!=initial.bindings.size())return {};
    for(const auto& item:initial.bindings){
        const auto& req=item.request;
        if(requests.size()>=m10_frozen::kMaxActiveCoordinates)break;
        if(!req.band||!((req.slot==Slot::peq&&req.field==F::gain_db)||
            (req.slot==Slot::dynamic_eq&&req.field==F::range_db)))continue;
        const auto pos=coordinate_instance_position(center,req);
        if(!pos)return {};
        const auto& payload=center.bindings[*pos].parameters;
        for(const auto field:{F::q,F::shelf_slope}){
            CoordinateRequest shape{req.slot,req.instance,field,req.band,{},{}};
            if(std::any_of(requests.begin(),requests.end(),[&](const auto& prior){return same_coordinate(prior,shape);}))continue;
            const auto bound=bind_coordinate(center,shape,request.sample_rate);
            if(!bound)continue;
            const m09_frozen::NativePhysicalField unchanged{field,req.band,bound->initial_physical};
            const auto decoded=apply_canonical_physical_fields(payload,
                std::span<const m09_frozen::NativePhysicalField>{&unchanged,1});
            if(!decoded||*decoded!=payload)continue;
            requests.push_back(shape);break;
        }
    }
    // Dynamics timing is a separate, bounded refinement dimension:
    // keep the seed's strength coordinates, then offer attack/release
    // across already admitted compressor and DEQ bands. Never authorize
    // a new band, another instance, makeup gain, or a terminal edit.
    for(const auto field:{F::attack_ms,F::release_ms,F::rms_ms,F::knee_db}){
        for(const auto& item:initial.bindings){
            if(requests.size()>=m10_frozen::kMaxActiveCoordinates)break;
            const auto& req=item.request;
            if(!((req.slot==Slot::compressor&&!req.band&&req.field==F::threshold_dbfs)||
                (req.slot==Slot::dynamic_eq&&req.band&&req.field==F::range_db)))continue;
            CoordinateRequest timing{req.slot,req.instance,field,req.band,{},{}};
            if(std::any_of(requests.begin(),requests.end(),[&](const auto& prior){return same_coordinate(prior,timing);}))continue;
            const auto pos=coordinate_instance_position(center,req);
            if(!pos)return {};
            const auto bound=bind_coordinate(center,timing,request.sample_rate);
            if(!bound)continue;
            const auto& payload=center.bindings[*pos].parameters;
            const m09_frozen::NativePhysicalField unchanged{field,req.band,bound->initial_physical};
            const auto decoded=apply_canonical_physical_fields(payload,
                std::span<const m09_frozen::NativePhysicalField>{&unchanged,1});
            if(decoded&&*decoded==payload)requests.push_back(timing);
        }
    }
    return search_coordinates(base,center,requests,request.sample_rate,allowed);
}
// Extend only the already scheduled V2 anchors. This does not spend a
// seed render, change seed identity/order, or modify V1 refinement.
[[nodiscard]] inline bool extend_v2_shape_inventories(const EngineSeedRequest& request,
    MixedOrdinarySeedStream& stream,const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_host_seed_output(request,stream))return false;
    auto anchors=stream.anchors;
    for(std::size_t i=0;i<stream.entries.size();++i){
        if(cancellation&&cancellation->load(std::memory_order_acquire))return false;
        const auto shape=v2_shape_inventory(request,*stream.entries[i].candidate,anchors[i]);
        if(shape)anchors[i]=*shape; // retain original legal anchor when no extension is available
    }
    if(cancellation&&cancellation->load(std::memory_order_acquire))return false;
    stream.anchors=std::move(anchors);
    return valid_host_seed_output(request,stream);
}
} // namespace rgsml::app::l3_automatch::canonical
