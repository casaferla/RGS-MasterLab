#pragma once
#include "l3_canonical_idir_proposals.hpp"
namespace rgsml::app::l3_automatch::canonical {
struct CoordinatePair final {
    std::size_t coordinate_index{};
    std::vector<IDIRCoordinateProposal> directions;
};
// One coordinate is the indivisible unit of comparison. Large PEQ and
// Dynamic EQ blocks can therefore be examined without consuming their
// entire block budget up front. No dependent center is changed here.
[[nodiscard]] inline std::optional<CoordinatePair> canonical_coordinate_pair(
    const CoordinateInventory& inventory,std::size_t index,double step) {
    if(inventory.center_identity.empty()||inventory.bindings.empty()||
       inventory.bindings.size()>m10_frozen::kMaxActiveCoordinates||index>=inventory.bindings.size()||
       !std::isfinite(step)||step<=0.0||step>0.25)return {};
    std::vector<double> center;
    for(const auto& c:inventory.bindings) {
        if(!slot_index(c.request.slot)||!std::isfinite(c.initial_u)||c.initial_u<0.0||c.initial_u>1.0)return {};
        center.push_back(c.initial_u);
    }
    CoordinatePair out{index,{}};
    for(double sign:{-1.0,1.0}) {
        const double moved=center[index]+sign*step;
        if(moved<0.0||moved>1.0||moved==center[index])continue;
        auto next=center;next[index]=moved;
        out.directions.push_back({inventory.bindings[index].request.slot,std::move(next),inventory.center_identity});
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
