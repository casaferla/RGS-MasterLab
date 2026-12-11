#pragma once
#include "dehum_reference_impact.hpp"
#include <bit>
#include <cmath>

namespace rgsml::dsp::internal {
// RE1 exact strict-benefit study predicate on represented binary64
// inputs. Optional projection is a conditional mathematical upper only,
// not a causal evidence provider, production selector, or authenticated binding.
struct DehumReferenceStrictBenefit final {
    bool nonzero_delta;
    bool strictly_negative_upper;
    std::optional<double> finite_negative_upper{};
};
[[nodiscard]] inline std::optional<DehumReferenceStrictBenefit>
dehum_reference_strict_benefit(std::span<const double> x,std::span<const double> y,
    std::span<const double> estimated_hum,double radius,std::size_t sample_cap,
    bool independent_bound_premises,
    const std::atomic<bool>* cancellation=nullptr,
    bool project_negative_upper=false) noexcept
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
    if(stopped())return {};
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
    const bool strict=compare(lhs,rhs)>0;
    DehumReferenceStrictBenefit out{true,strict,{}};
    if(!strict||!project_negative_upper)return out;
    // For C=-A and q=-Q, U<=q iff A>=Q and (A-Q)^2>=4R²D.
    // Search positive finite binary64 encodings monotonically for the
    // greatest Q satisfying that condition; -Q is the least finite
    // outward upper. If no strictly negative double encloses U, leave
    // projection unavailable (never issue a rounded-to-zero winner).
    constexpr std::uint64_t max_finite=0x7fefffffffffffffULL;
    std::uint64_t lo=0,hi=max_finite;
    while(lo<hi){
        if(stopped())return {};
        const auto mid=lo+(hi-lo+1)/2;
        const auto q=mean_square_bound(std::bit_cast<double>(mid),1);
        if(!q)return {};
        bool admissible=false;
        if(compare(magnitude,*q)>=0){
            Energy difference{};
            std::uint64_t carry=0;
            for(std::size_t j=0;j<difference.size();++j){
                const auto sub=std::uint64_t((*q)[j])+carry;
                difference[j]=static_cast<std::uint32_t>(std::uint64_t(magnitude[j])-sub);
                carry=std::uint64_t(magnitude[j])<sub?1U:0U;
            }
            if(carry!=0)return {};
            Wide square{};
            if(!add_product(square,difference,difference))return {};
            admissible=compare(square,rhs)>=0;
        }
        if(admissible)lo=mid;else hi=mid-1;
    }
    if(stopped())return {};
    if(lo!=0)out.finite_negative_upper=std::bit_cast<double>(lo|(std::uint64_t{1}<<63));
    return out;
}
}
