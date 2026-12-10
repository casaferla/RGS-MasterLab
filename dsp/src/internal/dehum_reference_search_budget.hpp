#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace rgsml::dsp::internal {
// GH2 exact bounded bank count for one explicit hypothesis/grid node.
// Each weight is the number of already validated centre/option choices for
// that original line. Counts only: no enumeration, default or eligibility.
[[nodiscard]] inline std::optional<std::size_t> dehum_reference_bank_count(
    std::span<const std::size_t> weights,std::size_t section_cap,
    std::size_t routes,std::size_t scopes,std::size_t plan_cap) noexcept
{
    if(section_cap==0||section_cap>12||routes==0||scopes==0||plan_cap==0)return {};
    std::array<std::size_t,13> e{};
    e[0]=1;
    std::size_t active=0;
    for(const auto weight:weights){
        if(weight==0)continue;
        if(active<section_cap)++active;
        for(std::size_t j=active;j>0;--j){
            if(e[j-1]>(plan_cap-e[j])/weight)return {};
            e[j]+=weight*e[j-1];
        }
    }
    std::size_t count=0;
    for(std::size_t j=1;j<=active;++j){
        if(e[j]>plan_cap-count)return {};
        count+=e[j];
    }
    if(count==0)return count;
    if(routes>plan_cap/count)return {};
    count*=routes;
    if(scopes>plan_cap/count)return {};
    return count*scopes;
}
// GQ1 seven cumulative abstract work dimensions, in ratified order.
// Not a byte/lease/time bound. A rejected charge changes no counter.
using DehumReferenceWorkCounts=std::array<std::size_t,7>;
struct DehumReferenceSearchBudget final {
    DehumReferenceWorkCounts caps{};
    DehumReferenceWorkCounts used{};
    [[nodiscard]] bool charge(const DehumReferenceWorkCounts& delta) noexcept {
        for(std::size_t i=0;i<caps.size();++i)
            if(caps[i]==0||used[i]>caps[i]||delta[i]>caps[i]-used[i])return false;
        for(std::size_t i=0;i<caps.size();++i)used[i]+=delta[i];
        return true;
    }
};
}
