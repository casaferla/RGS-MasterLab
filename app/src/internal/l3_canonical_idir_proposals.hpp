#pragma once
#include "l3_canonical_coordinate_decode.hpp"
#include "l3_canonical_idir_interactions.hpp"
#include <algorithm>
#include <cmath>
namespace rgsml::app::l3_automatch::canonical {
struct IDIRCoordinateProposal final {
    Slot slot;
    std::vector<double> normalized;
    m10_frozen::ExactCacheBytes center_identity;
};
// Bounded one-coordinate +/- probes, no repeated centre or cross-centre
// rebase. These can be dispatched independently; accepted edits must be
// remeasured before any dependent proposal is derived.
[[nodiscard]] inline std::optional<std::vector<IDIRCoordinateProposal>> idir_proposals(
    const CoordinateInventory& inventory,Slot block,double step,std::size_t budget) {
    if(!slot_index(block)||inventory.center_identity.empty()||inventory.bindings.empty()||
       inventory.bindings.size()>m10_frozen::kMaxActiveCoordinates||
       !std::isfinite(step)||step<=0.0||step>0.25||budget==0U)return {};
    std::vector<double> center;
    for(const auto& item:inventory.bindings) {
        if(!std::isfinite(item.initial_u)||item.initial_u<0.0||item.initial_u>1.0)return {};
        center.push_back(item.initial_u);
    }
    std::vector<IDIRCoordinateProposal> out;
    for(std::size_t i=0;i<center.size();++i) {
        if(inventory.bindings[i].request.slot!=block)continue;
        for(double direction:{-1.0,1.0}) {
            if(out.size()>=budget)return out;
            auto next=center;
            next[i]=std::clamp(next[i]+direction*step,0.0,1.0);
            if(next[i]==center[i])continue;
            out.push_back({block,std::move(next),inventory.center_identity});
        }
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
