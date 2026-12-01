#pragma once
#include "l3_canonical_coordinate_pairs.hpp"
#include <algorithm>
namespace rgsml::app::l3_automatch::canonical {
[[nodiscard]] inline std::optional<std::vector<CandidateDraft>> decode_coordinate_pair(
    const Baseline& baseline,const CandidateDraft& center,const CoordinateInventory& inventory,
    std::size_t index,double step,const std::vector<m10_frozen::ExactCacheBytes>& seen) {
    if(inventory.center_identity!=center.candidate_identity||
       !exact_draft_current(baseline,center,baseline.chain,baseline.bindings))return {};
    // Verify the whole inventory even if a particular direction has no
    // legal draft (e.g. it would return exactly to Fixed).
    std::vector<double> center_values;
    for(const auto& item:inventory.bindings)center_values.push_back(item.initial_u);
    const auto checked=decode_coordinates(baseline,center,inventory,center_values);
    if(!checked||checked->candidate_identity!=center.candidate_identity)return {};
    const auto proposals=canonical_coordinate_pair(inventory,index,step);
    if(!proposals)return {};
    std::vector<CandidateDraft> out;
    for(const auto& proposal:proposals->directions) {
        auto draft=decode_coordinates(baseline,center,inventory,proposal.normalized);
        if(!draft||draft->candidate_identity==center.candidate_identity||
           std::find(seen.begin(),seen.end(),draft->candidate_identity)!=seen.end()||
           std::any_of(out.begin(),out.end(),[&](const auto& existing){
               return existing.candidate_identity==draft->candidate_identity;}))continue;
        out.push_back(std::move(*draft));
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
