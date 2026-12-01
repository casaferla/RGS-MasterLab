#pragma once
#include "l3_canonical_coordinate_inventory.hpp"
#include "l3_canonical_delta_permissions.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A seed activation permission is NOT a general payload-edit permission.
// Coordinates must be explicitly supplied with their original M09 bounds.
[[nodiscard]] inline std::optional<CoordinateInventory> search_coordinates(
    const Baseline& baseline,const CandidateDraft& seed,
    std::span<const CoordinateRequest> requests,std::int64_t sample_rate,
    const SeedPermissions& permissions) {
    if(!delta_permitted(baseline,seed,permissions))return {};
    for(const auto& req:requests) {
        const auto i=slot_index(req.slot);
        if(!i||!permissions.allow_payload_change[*i])return {};
    }
    return coordinate_inventory(baseline,seed,requests,sample_rate);
}
} // namespace rgsml::app::l3_automatch::canonical
