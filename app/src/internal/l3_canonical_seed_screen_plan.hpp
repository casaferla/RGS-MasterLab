#pragma once
#include "l3_canonical_seed_screen_reduce.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct SeedScreenPlan final {
    std::vector<std::size_t> indices;
    bool budget_exhausted{};
};
// Owner constructs immutable ordered jobs before dispatch. Invalid
// identities and malformed dispositions cannot consume a render slot.
[[nodiscard]] inline std::optional<SeedScreenPlan> plan_seed_screen(
    const std::vector<SeedStreamEntry>& stream,const m10_frozen::TargetCost& fixed,std::size_t limit) {
    if(!fixed.valid_measured()||stream.empty()||limit==0U||limit>32U)return {};
    SeedScreenPlan out;
    std::vector<m10_frozen::ExactCacheBytes> seen;
    for(std::size_t i=0;i<stream.size();++i) {
        const auto& item=stream[i];
        if(item.disposition!=SeedDisposition::ready&&item.disposition!=SeedDisposition::not_available&&
           item.disposition!=SeedDisposition::duplicate&&item.disposition!=SeedDisposition::budget_excluded)return {};
        if((item.disposition==SeedDisposition::ready)!=item.candidate.has_value())return {};
        if(item.disposition==SeedDisposition::budget_excluded)out.budget_exhausted=true;
        if(!item.candidate)continue;
        const auto& identity=item.candidate->candidate_identity;
        if(identity.empty()||std::find(seen.begin(),seen.end(),identity)!=seen.end())return {};
        seen.push_back(identity);
        if(out.indices.size()>=limit){out.budget_exhausted=true;continue;}
        out.indices.push_back(i);
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
