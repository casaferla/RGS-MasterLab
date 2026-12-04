#pragma once
#include "l3_canonical_host_seed_output.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_search_coordinates.hpp"
#include "l3_canonical_coordinate_payload.hpp"
#include "l3_m09_native_family_inventory.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Derived only from the authenticated native bank for this operation.
// UUID + DSP family prevents an interval from being borrowed by an
// unrelated band. No transfer to a reidentified factory-default band.
struct V2FrequencyAuthority final {
    Slot slot;
    core::Uuid band;
    m09_frozen::NativeFrequencyBounds bounds;
};
[[nodiscard]] inline std::vector<V2FrequencyAuthority> v2_bank_frequency_authority(
    const m09_frozen::NativeFamilySeedBank& bank,const m09_frozen::NativeFixedSeedGeometry& geometry) {
    namespace m=m09_frozen;
    std::vector<V2FrequencyAuthority> out;
    const auto add=[&](Slot slot,core::Uuid band,const std::optional<m::NativeFrequencyBounds>& bounds){
        if(!bounds)return;
        const auto prior=std::find_if(out.begin(),out.end(),[&](const auto& item){return item.slot==slot&&item.band==band;});
        if(prior==out.end())out.push_back({slot,band,*bounds});
        else {
            // Conservatively intersect repeated prefix evidence.
            prior->bounds.lower=(std::max)(prior->bounds.lower,bounds->lower);
            prior->bounds.upper=(std::min)(prior->bounds.upper,bounds->upper);
        }
    };
    for(const auto& prefix:bank.tonal)for(const auto& band:prefix.payload.bands())
        add(Slot::peq,band.band_id(),m::native_eq_band_run_bounds(prefix,geometry.tonal,band.band_id(),
            geometry.common_low,geometry.common_high));
    for(const auto& prefix:bank.side)for(const auto& band:prefix.payload.bands())
        add(Slot::peq,band.band_id(),m::native_eq_band_run_bounds(prefix,geometry.side,band.band_id(),
            geometry.common_low,geometry.common_high));
    for(const auto& prefix:bank.spectral)for(const auto& band:prefix.payload.bands())
        add(Slot::dynamic_eq,band.spec().band_id,m::native_dynamic_band_cluster_bounds(prefix,
            band.spec().band_id,geometry.common_low,geometry.common_high));
    return out;
}
[[nodiscard]] inline bool extend_v2_frequency_inventories(const EngineSeedRequest& request,
    MixedOrdinarySeedStream& stream,std::span<const V2FrequencyAuthority> authority,
    const std::atomic<bool>* cancellation=nullptr) {
    using F=m09_frozen::NativeField;
    if(!valid_host_seed_output(request,stream))return false;
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    auto anchors=stream.anchors;
    for(std::size_t i=0;i<stream.entries.size();++i){
        if(cancellation&&cancellation->load(std::memory_order_acquire))return false;
        const auto& center=*stream.entries[i].candidate;
        if(!direct_endpoint_candidate_permitted(request.baseline,center,allowed,request.corrective))return false;
        std::vector<CoordinateRequest> requests;
        for(const auto& bound:anchors[i].bindings)requests.push_back(bound.request);
        for(const auto& item:anchors[i].bindings){
            if(requests.size()>=m10_frozen::kMaxActiveCoordinates)break;
            const auto& req=item.request;
            if(!req.band||!((req.slot==Slot::peq&&req.field==F::gain_db)||
                (req.slot==Slot::dynamic_eq&&req.field==F::range_db)))continue;
            const auto match=[&](const auto& key){return key.slot==req.slot&&key.band==*req.band;};
            const auto key=std::find_if(authority.begin(),authority.end(),match);
            if(key==authority.end()||std::count_if(authority.begin(),authority.end(),match)!=1)continue;
            CoordinateRequest freq{req.slot,req.instance,F::frequency_hz,req.band,key->bounds,{}};
            if(std::any_of(requests.begin(),requests.end(),[&](const auto& prior){return same_coordinate(prior,freq);}))continue;
            const auto position=coordinate_instance_position(center,freq);
            const auto bound=bind_coordinate(center,freq,request.sample_rate);
            if(!position||!bound)continue;
            const auto& payload=center.bindings[*position].parameters;
            const m09_frozen::NativePhysicalField unchanged{F::frequency_hz,req.band,bound->initial_physical};
            const auto decoded=apply_canonical_physical_fields(payload,
                std::span<const m09_frozen::NativePhysicalField>{&unchanged,1});
            if(decoded&&*decoded==payload)requests.push_back(freq);
        }
        const auto extended=search_coordinates(request.baseline,center,requests,request.sample_rate,allowed);
        if(!extended)return false;
        anchors[i]=*extended;
    }
    if(cancellation&&cancellation->load(std::memory_order_acquire))return false;
    stream.anchors=std::move(anchors);
    return valid_host_seed_output(request,stream);
}
} // namespace rgsml::app::l3_automatch::canonical
