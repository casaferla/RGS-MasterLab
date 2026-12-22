#pragma once
#include "l3_canonical_seed_family.hpp"
#include <algorithm>
namespace rgsml::app::l3_automatch::canonical {
struct SeedRequest final {
    m09_frozen::AbstractFamilyChoice family;
    GainDestination gain_destination{GainDestination::input_gain};
    bool allow_combined_stereo_hypothesis{};
    double gain_fraction{1.0};
};
enum class SeedDisposition:std::uint8_t {ready,not_available,duplicate,budget_excluded};
struct SeedStreamEntry final {
    SeedRequest request;
    SeedDisposition disposition{SeedDisposition::not_available};
    std::optional<CandidateDraft> candidate;
};
// Explicit request order only, not a surrogate for M09 ranking.
[[nodiscard]] inline std::optional<std::vector<SeedStreamEntry>> canonical_seed_stream(
    const Baseline& baseline,const m09_frozen::NativeFamilySeedBank& bank,
    std::span<const SeedRequest> requests,const SeedPermissions& permissions,std::size_t limit) {
    if(requests.empty()||requests.size()>800U||limit==0U||limit>32U||
       !inspect(baseline.chain,baseline.bindings).usable()||!baseline.matches(baseline.chain,baseline.bindings))return {};
    std::vector<SeedStreamEntry> result;
    std::vector<m10_frozen::ExactCacheBytes> seen;
    result.reserve(requests.size());
    std::size_t ready=0U;
    for(const auto& req:requests) {
        auto candidate=canonical_seed_family(baseline,bank,req.family,permissions,req.gain_destination,req.allow_combined_stereo_hypothesis,req.gain_fraction);
        SeedStreamEntry item{req,SeedDisposition::not_available,{}};
        if(candidate) {
            if(std::find(seen.begin(),seen.end(),candidate->candidate_identity)!=seen.end())
                item.disposition=SeedDisposition::duplicate;
            else {
                seen.push_back(candidate->candidate_identity);
                if(ready>=limit)item.disposition=SeedDisposition::budget_excluded;
                else {
                    ++ready;
                    item.disposition=SeedDisposition::ready;
                    item.candidate=std::move(candidate);
                }
            }
        }
        result.push_back(std::move(item));
    }
    return result;
}
} // namespace rgsml::app::l3_automatch::canonical
