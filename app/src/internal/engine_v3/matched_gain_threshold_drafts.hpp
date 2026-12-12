#pragma once
#include "translated_gain_threshold_proposal.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

struct MatchedGainThresholdDrafts final {
    canonical::CandidateDraft gain_only,translated;
};
// Two alternatives, identical immutable anchor and Gain displacement.
// All other payloads are frozen. No ranking by model or hidden budget.
[[nodiscard]] inline std::optional<MatchedGainThresholdDrafts>
matched_gain_threshold_drafts(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::size_t gain_index,
    std::size_t threshold_index,double delta_db,const canonical::SeedPermissions& permissions) {
    auto pair=translated_gain_threshold_proposal(baseline,center,inventory,
        gain_index,threshold_index,delta_db,permissions);
    if(!pair)return {};
    std::vector<double> u;
    u.reserve(inventory.bindings.size());
    for(const auto& item:inventory.bindings)u.push_back(item.initial_u);
    const auto& g=inventory.bindings[gain_index];
    const auto changed=g.transform.to_normalized(g.initial_physical+delta_db);
    if(!changed)return {};
    u[gain_index]=*changed;
    auto only=canonical::decode_coordinates(baseline,center,inventory,u);
    if(!only||only->candidate_identity==center.candidate_identity||
       only->candidate_identity==pair->candidate_identity||
       !canonical::delta_permitted(baseline,*only,permissions))return {};
    return MatchedGainThresholdDrafts{std::move(*only),std::move(*pair)};
}
} // namespace rgsml::app::l3_automatch::engine_v3
