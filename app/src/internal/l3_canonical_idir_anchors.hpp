#pragma once
#include "l3_canonical_coordinate_inventory.hpp"
#include "l3_m10_frozen_total_cost.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Current coordinates may be rebound after a measured improvement. Their
// eligibility, transform and original reference anchors may not change.
[[nodiscard]] inline std::optional<CoordinateInventory> idir_rebind_inventory(
    const Baseline& baseline,const CandidateDraft& center,const CoordinateInventory& original) {
    std::vector<CoordinateRequest> requests;
    for(const auto& item:original.bindings)requests.push_back(item.request);
    const auto now=coordinate_inventory(baseline,center,requests,original.sample_rate);
    if(!now||now->bindings.size()!=original.bindings.size())return {};
    for(std::size_t i=0;i<now->bindings.size();++i) {
        const auto& a=original.bindings[i];const auto& b=now->bindings[i];
        if(!same_coordinate(a.request,b.request)||a.request.slot!=b.request.slot||
           a.transform.kind()!=b.transform.kind()||a.transform.lower()!=b.transform.lower()||
           a.transform.upper()!=b.transform.upper()||a.weight!=b.weight)return {};
    }
    return now;
}
[[nodiscard]] inline std::optional<double> idir_reference_distance(
    const CoordinateInventory& original,const CoordinateInventory& current) {
    if(original.bindings.empty()||original.bindings.size()!=current.bindings.size()||
       original.sample_rate!=current.sample_rate)return {};
    std::vector<m10_frozen::ActiveReferenceCoordinate> coordinates;
    for(std::size_t i=0;i<original.bindings.size();++i) {
        const auto& a=original.bindings[i];const auto& b=current.bindings[i];
        if(!same_coordinate(a.request,b.request)||a.request.slot!=b.request.slot||
           a.transform.kind()!=b.transform.kind()||a.transform.lower()!=b.transform.lower()||
           a.transform.upper()!=b.transform.upper()||a.weight!=b.weight)return {};
        coordinates.push_back({b.initial_u,a.reference_u,a.weight});
    }
    return m10_frozen::normalized_reference_distance(coordinates);
}
} // namespace rgsml::app::l3_automatch::canonical
