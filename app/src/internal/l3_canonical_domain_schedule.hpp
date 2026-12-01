#pragma once
#include "l3_canonical_domain_requests.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Round-robin across requested domains, with an explicit initial domain
// order. Missing or forbidden hypotheses do not spend a physical trial.
[[nodiscard]] inline std::optional<std::vector<SeedRequest>> schedule_domain_requests(
    const DomainSeedRequests& requests,const std::array<std::size_t,4>& domain_order={0U,1U,2U,3U}) {
    std::array<bool,4> seen{};
    std::size_t count=0U,max_depth=0U;
    for(const auto domain:domain_order) {
        if(domain>=seen.size()||seen[domain]||requests[domain].size()>800U-count)return {};
        seen[domain]=true;count+=requests[domain].size();
        max_depth=(std::max)(max_depth,requests[domain].size());
    }
    if(count==0U)return {};
    std::vector<SeedRequest> result;result.reserve(count);
    for(std::size_t row=0;row<max_depth;++row)
        for(const auto domain:domain_order)
            if(row<requests[domain].size())result.push_back(requests[domain][row]);
    return result;
}
} // namespace rgsml::app::l3_automatch::canonical
