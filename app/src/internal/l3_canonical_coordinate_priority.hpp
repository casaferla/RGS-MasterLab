#pragma once
#include "l3_canonical_coordinate_inventory.hpp"
#include <algorithm>
namespace rgsml::app::l3_automatch::canonical {
// Seeded gain/range and threshold coordinates first. Frequency is only
// eligible when the existing inventory has an exact authorized interval.
// This orders legal coordinates, never adds or relaxes one.
[[nodiscard]] constexpr unsigned coordinate_probe_rank(m09_frozen::NativeField field) noexcept {
    using F=m09_frozen::NativeField;
    switch(field) {
    case F::gain_db:case F::range_db:case F::p2_drive_db:
    case F::attack_amount_db:case F::sustain_amount_db:
    case F::mid_gain_db:case F::side_gain_db:return 0U;
    case F::threshold_dbfs:case F::ratio:case F::low_width_percent:return 1U;
    case F::q:case F::shelf_slope:case F::frequency_hz:return 2U;
    default:return 3U;
    }
}
[[nodiscard]] inline std::vector<std::size_t> ordered_slot_coordinates(
    const CoordinateInventory& inventory,Slot slot) {
    std::vector<std::size_t> indices;
    for(std::size_t i=0;i<inventory.bindings.size();++i)
        if(inventory.bindings[i].request.slot==slot)indices.push_back(i);
    std::stable_sort(indices.begin(),indices.end(),[&](auto a,auto b){
        return coordinate_probe_rank(inventory.bindings[a].request.field)<
            coordinate_probe_rank(inventory.bindings[b].request.field);
    });
    return indices;
}
} // namespace rgsml::app::l3_automatch::canonical
