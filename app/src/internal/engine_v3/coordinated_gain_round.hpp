#pragma once
#include "matched_gain_threshold_drafts.hpp"
#include "../l3_canonical_direct_endpoint_scope.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Research round planner; no extra host budget, no selection, no Apply.
// A pair is indivisible: if either arm is unavailable or not authorized,
// leave that displacement to the ordinary measured search. Joint must
// have both corrective domains; a Sequential single-domain endpoint
// never acquires the compressor's mutation authority via a prediction.
struct CoordinatedGainPair final {
    double delta_db{};
    MatchedGainThresholdDrafts drafts;
};
struct CoordinatedGainRound final {
    std::vector<CoordinatedGainPair> pairs;
    std::size_t deferred{},unavailable{};
    [[nodiscard]] std::size_t planned_claims()const noexcept{return pairs.size()*2U;}
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
[[nodiscard]] inline std::optional<CoordinatedGainRound> plan_coordinated_gain_round(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::size_t gain_index,
    std::size_t threshold_index,std::span<const double> displacements,
    const canonical::SeedPermissions& permissions,const std::array<bool,4>& corrective,
    std::span<const m10_frozen::ExactCacheBytes> seen,std::size_t remaining_exploration) {
    namespace c=canonical;
    if(displacements.empty()||displacements.size()>32U||
       remaining_exploration>m10_frozen::kMaxRenderAnalyzeAttempts||
       gain_index>=inventory.bindings.size()||threshold_index>=inventory.bindings.size()||
       inventory.center_identity!=center.candidate_identity||
       !c::exact_coordinate_draft_current(baseline,center))return {};
    for(std::size_t i=0;i<displacements.size();++i){
        if(!std::isfinite(displacements[i])||displacements[i]==0.0||
           std::find(displacements.begin(),displacements.begin()+static_cast<std::ptrdiff_t>(i),
               displacements[i])!=displacements.begin()+static_cast<std::ptrdiff_t>(i))return {};
    }
    CoordinatedGainRound out;
    // Not available is distinct from insufficient budget.
    if(!corrective[1]||!corrective[3]||
       !c::direct_endpoint_candidate_permitted(baseline,center,permissions,corrective)){
        out.unavailable=displacements.size();return out;
    }
    const auto allowed=c::direct_endpoint_permissions(permissions,corrective);
    for(const double delta:displacements){
        auto pair=matched_gain_threshold_drafts(baseline,center,inventory,gain_index,
            threshold_index,delta,allowed);
        if(!pair||!c::direct_endpoint_candidate_permitted(baseline,pair->gain_only,permissions,corrective)||
           !c::direct_endpoint_candidate_permitted(baseline,pair->translated,permissions,corrective)){
            ++out.unavailable;continue;
        }
        const auto duplicate=[&](const auto& id){
            if(std::find(seen.begin(),seen.end(),id)!=seen.end())return true;
            return std::any_of(out.pairs.begin(),out.pairs.end(),[&](const auto& p){
                return p.drafts.gain_only.candidate_identity==id||p.drafts.translated.candidate_identity==id;
            });
        };
        if(duplicate(pair->gain_only.candidate_identity)||duplicate(pair->translated.candidate_identity)){
            ++out.unavailable;continue;
        }
        if(remaining_exploration-out.planned_claims()<2U){++out.deferred;continue;}
        out.pairs.push_back({delta,std::move(*pair)});
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::engine_v3
