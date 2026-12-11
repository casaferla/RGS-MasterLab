#pragma once
#include "dehum_reference_impact.hpp"
#include <bit>
#include <cmath>

namespace rgsml::dsp::internal {
namespace dehum_qo_detail {
using namespace dehum_impact_exact_detail;
constexpr std::uint64_t max_finite_bits=0x7fefffffffffffffULL;
inline bool nonnegative(double x) noexcept {return std::isfinite(x)&&x>=0.;}
// Least finite nonnegative binary64 that satisfies a monotone exact
// predicate, or no finite enclosure. No ambient FP rounding.
template<class Predicate> inline std::optional<double> upward(Predicate&& pass) noexcept {
    const auto maximum=pass(max_finite_bits);
    if(!maximum||!*maximum)return {};
    std::uint64_t lo=0,hi=max_finite_bits;
    while(lo<hi){
        const auto mid=lo+(hi-lo)/2;
        const auto yes=pass(mid);
        if(!yes)return {};
        if(*yes)hi=mid;else lo=mid+1;
    }
    return std::bit_cast<double>(lo);
}
inline std::optional<double> endpoint_ratio(double endpoint,double pivot) noexcept {
    const auto difference=delta(endpoint,pivot),denominator=delta(-endpoint,pivot),one=delta(0.,1.);
    Energy target{};
    if(!difference||!denominator||!one||!add_product(target,*difference,*one))return {};
    return upward([&](std::uint64_t bits)->std::optional<bool>{
        const auto q=delta(0.,std::bit_cast<double>(bits));
        Energy product{};
        if(!q||!add_product(product,*q,*denominator))return {};
        return compare(product,target)>=0;
    });
}
inline std::optional<double> product_upper(double a,double b) noexcept {
    const auto x=delta(0.,a),y=delta(0.,b);
    Energy exact{};
    if(!x||!y||!add_product(exact,*x,*y))return {};
    return upward([&](std::uint64_t bits)->std::optional<bool>{
        const auto q=mean_square_bound(std::bit_cast<double>(bits),1);
        if(!q)return {};
        return compare(*q,exact)>=0;
    });
}
}
// QO1 ideal-real common-Q transfer bound. Norm and cascade-factor
// upper bounds are independently supplied study premises. This does
// not establish the coefficient/state/rounding enclosure for a DSP.
struct DehumQOTransferPremises final {
    bool exact_study_binding,fixed_common_q_family,full_origin,
        norm_upper_justified,factor_upper_justified;
};
[[nodiscard]] inline std::optional<double> dehum_qo_reference_epsilon(
    double a,double b,double pivot,double target_norm_upper,double factor_sum_upper,
    const DehumQOTransferPremises& p) noexcept
{
    using namespace dehum_qo_detail;
    if(!p.exact_study_binding||!p.fixed_common_q_family||!p.full_origin||
       !p.norm_upper_justified||!p.factor_upper_justified||
       !std::isfinite(a)||!std::isfinite(b)||!std::isfinite(pivot)||
       a<5.||b>100.||a>b||pivot<5.||pivot>100.||
       !nonnegative(target_norm_upper)||!nonnegative(factor_sum_upper))return {};
    const auto left=endpoint_ratio(a,pivot),right=endpoint_ratio(b,pivot);
    if(!left||!right)return {};
    const auto scaled=product_upper(factor_sum_upper,std::max(*left,*right));
    if(!scaled)return {};
    return product_upper(target_norm_upper,*scaled);
}

// QO1 score lower bound using independently enclosed norms and epsilon.
// Positive terms use lower endpoints; the subtracted norm and epsilon
// use upper endpoints. R is the same scoring radius (or a justified
// lower bound thereof). No actual DSP or independent proof is issued.
struct DehumQOScorePremises final {
    bool exact_study_binding,fixed_scoring_domain,norm_bounds_justified,
        radius_lower_justified,epsilon_upper_justified;
};
[[nodiscard]] inline std::optional<double> dehum_qo_reference_score_lower(
    double shifted_norm_lower,double delta_norm_lower,double hum_norm_upper,
    double radius_lower,double epsilon_upper,const DehumQOScorePremises& p) noexcept
{
    using namespace dehum_qo_detail;
    if(!p.exact_study_binding||!p.fixed_scoring_domain||!p.norm_bounds_justified||
       !p.radius_lower_justified||!p.epsilon_upper_justified||
       !nonnegative(shifted_norm_lower)||!nonnegative(delta_norm_lower)||
       !nonnegative(hum_norm_upper)||!nonnegative(radius_lower)||
       !nonnegative(epsilon_upper))return {};
    const auto u=delta(epsilon_upper,std::max(epsilon_upper,shifted_norm_lower));
    const auto v=delta(epsilon_upper,std::max(epsilon_upper,delta_norm_lower));
    const auto hum=delta(0.,hum_norm_upper),r=delta(0.,radius_lower);
    Energy positive{},negative{};
    if(!u||!v||!hum||!r||!add_product(positive,*u,*u)||
       !add_product(positive,*r,*v)||!add_product(positive,*r,*v)||
       !add_product(negative,*hum,*hum))return {};
    const auto order=compare(positive,negative);
    if(order==0)return 0.;
    const auto& large=order>0?positive:negative;
    const auto& smaller_operand=order>0?negative:positive;
    Energy magnitude{};
    std::uint64_t borrow=0;
    for(std::size_t i=0;i<magnitude.size();++i){
        const auto sub=std::uint64_t(smaller_operand[i])+borrow;
        magnitude[i]=static_cast<std::uint32_t>(std::uint64_t(large[i])-sub);
        borrow=std::uint64_t(large[i])<sub?1U:0U;
    }
    if(borrow!=0)return {};
    if(order<0){
        const auto upper=upward([&](std::uint64_t bits)->std::optional<bool>{
            const auto q=mean_square_bound(std::bit_cast<double>(bits),1);
            if(!q)return {};
            return compare(*q,magnitude)>=0;
        });
        if(!upper)return {}; // No finite negative lower enclosure.
        return -*upper;
    }
    // Largest nonnegative finite binary64 no greater than the exact L.
    std::uint64_t lo=0,hi=max_finite_bits;
    while(lo<hi){
        const auto mid=lo+(hi-lo+1)/2;
        const auto q=mean_square_bound(std::bit_cast<double>(mid),1);
        if(!q)return {};
        if(compare(*q,magnitude)<=0)lo=mid;else hi=mid-1;
    }
    return std::bit_cast<double>(lo);
}
}
