#pragma once
#include "l3_canonical_delta_permissions.hpp"
#include <algorithm>
namespace rgsml::app::l3_automatch::canonical {
// A composition hypothesis, not a combination of measured scores.
// Both exact drafts must share the same baseline; overlapping slots
// (including tonal and SIDE PEQ) are refused. Render afresh.
[[nodiscard]] inline std::optional<CandidateDraft> merge_disjoint_seed_drafts(
    const Baseline& baseline,const CandidateDraft& a,const CandidateDraft& b,
    const SeedPermissions& permissions) {
    if(!delta_permitted(baseline,a,permissions)||!delta_permitted(baseline,b,permissions))return {};
    const auto left=draft_delta(baseline,a),right=draft_delta(baseline,b);
    if(!left||!right)return {};
    std::array<bool,7> used{};
    std::vector<SlotDelta> merged;
    for(const auto* source:{&*left,&*right}) {
        for(const auto& item:*source) {
            const auto i=slot_index(item.slot);
            if(!i||used[*i])return {};
            used[*i]=true;merged.push_back(item);
        }
    }
    std::sort(merged.begin(),merged.end(),[](const auto& x,const auto& y){
        return static_cast<unsigned>(x.slot)<static_cast<unsigned>(y.slot);
    });
    auto result=reconstruct_delta(baseline,merged);
    if(!result||!delta_permitted(baseline,*result,permissions)||
       result->candidate_identity==a.candidate_identity||result->candidate_identity==b.candidate_identity)return {};
    return result;
}
} // namespace rgsml::app::l3_automatch::canonical
