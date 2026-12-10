#pragma once
#include <algorithm>
#include <atomic>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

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

// GH2 canonical ordinal expansion for a single already validated hypothesis.
// Choice index is centre-major/option-minor supplied by the caller; no
// physical frequency, parameter, scope, routing or persistent ID is issued.
struct DehumReferenceBankChoice final {
    std::size_t line_index,choice_index;
    bool operator==(const DehumReferenceBankChoice&) const = default;
};
struct DehumReferenceBankOrdinal final {
    std::size_t ordinal;
    std::vector<DehumReferenceBankChoice> choices;
    std::size_t route_index,scope_index;
    bool operator==(const DehumReferenceBankOrdinal&) const = default;
};
[[nodiscard]] inline std::optional<std::vector<DehumReferenceBankOrdinal>>
dehum_reference_bank_ordinals(std::span<const std::size_t> weights,std::size_t section_cap,
    std::size_t routes,std::size_t scopes,std::size_t plan_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    if(stopped())return {};
    const auto count=dehum_reference_bank_count(weights,section_cap,routes,scopes,plan_cap);
    if(!count||stopped())return {};
    try{
        std::vector<DehumReferenceBankOrdinal> out;
        out.reserve(*count);
        if(*count==0)return out;
        std::vector<std::size_t> lines;
        for(std::size_t i=0;i<weights.size();++i){
            if(stopped())return {};
            if(weights[i])lines.push_back(i);
        }
        std::vector<DehumReferenceBankChoice> bank;
        bank.reserve(section_cap);
        const auto expand=[&](auto&& self,std::size_t depth)->bool{
            if(stopped())return false;
            if(depth==bank.size()){
                for(std::size_t r=0;r<routes;++r)
                    for(std::size_t s=0;s<scopes;++s){
                        if(stopped()||out.size()>=*count)return false;
                        out.push_back({out.size(),bank,r,s});
                    }
                return true;
            }
            for(std::size_t k=0;k<weights[bank[depth].line_index];++k){
                bank[depth].choice_index=k;
                if(!self(self,depth+1))return false;
            }
            return true;
        };
        const auto subsets=[&](auto&& self,std::size_t begin,std::size_t remaining)->bool{
            if(stopped())return false;
            if(remaining==0)return expand(expand,0);
            if(begin>lines.size()||remaining>lines.size()-begin)return true;
            const auto last=lines.size()-remaining;
            for(std::size_t i=begin;i<=last;++i){
                bank.push_back({lines[i],0});
                if(!self(self,i+1,remaining-1))return false;
                bank.pop_back();
            }
            return true;
        };
        const auto maximum=std::min(section_cap,lines.size());
        for(std::size_t k=1;k<=maximum;++k)
            if(!subsets(subsets,0,k))return {};
        if(stopped()||out.size()!=*count)return {};
        return out;
    }catch(...){return {};}
}
}
