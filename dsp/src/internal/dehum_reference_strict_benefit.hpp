#pragma once
#include "dehum_reference_impact.hpp"
#include <bit>
#include <cmath>

namespace rgsml::dsp::internal {
// RE1 exact strict-benefit study predicate on represented binary64
// inputs. This is not a certified numeric upper endpoint, causal
// evidence provider, production selector, or authenticated binding.
struct DehumReferenceStrictBenefit final {
    bool nonzero_delta;
    bool strictly_negative_upper;
};
[[nodiscard]] inline std::optional<DehumReferenceStrictBenefit>
dehum_reference_strict_benefit(std::span<const double> x,std::span<const double> y,
    std::span<const double> estimated_hum,double radius,std::size_t sample_cap,
    bool independent_bound_premises,
    const std::atomic<bool>* cancellation=nullptr) noexcept
{
    using namespace dehum_impact_exact_detail;
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!independent_bound_premises||x.empty()||x.size()!=y.size()||
       x.size()!=estimated_hum.size()||x.size()>sample_cap||
       !std::isfinite(radius)||radius<0.)return {};
    Energy norm{},positive{},negative{};
    const std::array<std::uint32_t,1> two{2};
    for(std::size_t i=0;i<x.size();++i){
        if(stopped())return {};
        DcReferenceExactSum sum;
        if(!sum.add(y[i],2)||!sum.add(-x[i],2))return {};
        const auto sign=sum.sum_units().negative;
        const auto v=delta(x[i],y[i]),hum=delta(0.,estimated_hum[i]);
        if(!v||!hum)return {};
        if(!add_product(norm,*v,*v))return {};
        Energy term{};
        if(!add_product(term,*v,*hum))return {};
        const bool opposite=sign!=((std::bit_cast<std::uint64_t>(estimated_hum[i])>>63)!=0);
        auto& dst=opposite?negative:positive;
        if(!add_product(dst,term,two))return {};
    }
    const Energy zero{};
    if(compare(norm,zero)==0)return DehumReferenceStrictBenefit{false,false};
    // C = norm + 2<h,d>. Strict negativity requires C<0 first.
    const std::array<std::uint32_t,1> one{1};
    if(!add_product(positive,norm,one))return {};
    if(compare(negative,positive)<=0)return DehumReferenceStrictBenefit{true,false};
    Energy magnitude{};
    std::uint64_t borrow=0;
    for(std::size_t i=0;i<magnitude.size();++i){
        const auto sub=std::uint64_t(positive[i])+borrow;
        magnitude[i]=static_cast<std::uint32_t>(std::uint64_t(negative[i])-sub);
        borrow=std::uint64_t(negative[i])<sub?1U:0U;
    }
    if(borrow!=0)return {};
    const auto r=delta(0.,radius);
    Energy radius_squared{},four_r_squared{};
    const std::array<std::uint32_t,1> four{4};
    if(!r||!add_product(radius_squared,*r,*r)||
       !add_product(four_r_squared,radius_squared,four))return {};
    // Both sides have units 2^-4296. Strict comparison, no sqrt,
    // rounded radius threshold, epsilon, or floating overflow.
    using Wide=std::array<std::uint32_t,272>;
    Wide lhs{},rhs{};
    if(!add_product(lhs,magnitude,magnitude)||
       !add_product(rhs,four_r_squared,norm)||stopped())return {};
    return DehumReferenceStrictBenefit{true,compare(lhs,rhs)>0};
}
}
