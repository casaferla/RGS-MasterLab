#pragma once
#include "l3_canonical_seed_stream.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Diagnostic role, not a physical DSP identity: tonal and SIDE share
// ordinary PEQ, and Input Gain and P2 Drive are distinct hypotheses.
[[nodiscard]] inline std::optional<std::size_t> standalone_role_key(const SeedRequest& request) {
    using R=m09_frozen::IntentRole;
    const auto roles=m09_frozen::ordered_abstract_roles(request.family);
    if(roles.size()!=1U||request.gain_fraction!=1.0)return {};
    if(roles.front()==R::loudness_gain) {
        if(request.gain_destination==GainDestination::input_gain)return 6U;
        if(request.gain_destination==GainDestination::p2_drive)return 8U;
        return {};
    }
    return static_cast<std::size_t>(roles.front());
}
// Opt-in equal-cap experiment. Preserve the entire original menu, but
// move the first distinct legal standalone hypothesis for each role
// before joint hypotheses. No render, measured ranking or admission here.
[[nodiscard]] inline bool prioritize_standalone_roles(const Baseline& baseline,
    const m09_frozen::NativeFamilySeedBank& bank,const SeedPermissions& permissions,
    std::vector<SeedRequest>& order) {
    if(order.empty()||order.size()>800U)return false;
    std::array<bool,9> reserved{};
    std::vector<bool> selected(order.size(),false);
    std::vector<m10_frozen::ExactCacheBytes> seen;
    std::vector<SeedRequest> reordered;
    reordered.reserve(order.size());
    for(std::size_t i=0;i<order.size();++i) {
        const auto& req=order[i];const auto key=standalone_role_key(req);
        if(!key||*key>=reserved.size()||reserved[*key])continue;
        const auto draft=canonical_seed_family(baseline,bank,req.family,permissions,
            req.gain_destination,req.allow_combined_stereo_hypothesis,req.gain_fraction);
        if(!draft||std::find(seen.begin(),seen.end(),draft->candidate_identity)!=seen.end())continue;
        seen.push_back(draft->candidate_identity);
        reserved[*key]=true;selected[i]=true;reordered.push_back(req);
    }
    for(std::size_t i=0;i<order.size();++i)if(!selected[i])reordered.push_back(order[i]);
    order=std::move(reordered);
    return true;
}
} // namespace rgsml::app::l3_automatch::canonical
