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
    std::optional<double> finite_upper{};
};
[[nodiscard]] inline std::optional<DehumReferenceStrictBenefit>
dehum_reference_strict_benefit_planar(std::span<const std::span<const double>> x,
    std::span<const std::span<const double>> y,
    std::span<const std::span<const double>> estimated_hum,double radius,std::size_t sample_cap,
    bool independent_bound_premises,
    const std::atomic<bool>* cancellation=nullptr,
    bool project_upper=false) noexcept
{
    using namespace dehum_impact_exact_detail;
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!independent_bound_premises||(x.size()!=1&&x.size()!=2)||
       x.size()!=y.size()||x.size()!=estimated_hum.size()||x.front().empty()||
       x.front().size()>sample_cap/x.size()||!std::isfinite(radius)||radius<0.)return {};
    const auto frames=x.front().size();
    for(std::size_t ch=0;ch<x.size();++ch)
        if(x[ch].size()!=frames||y[ch].size()!=frames||estimated_hum[ch].size()!=frames)return {};
    Energy norm{},positive{},negative{};
    const std::array<std::uint32_t,1> two{2};
    for(std::size_t ch=0;ch<x.size();++ch)
    for(std::size_t i=0;i<frames;++i){
        if(stopped())return {};
        DcReferenceExactSum sum;
        if(!sum.add(y[ch][i],2)||!sum.add(-x[ch][i],2))return {};
        const auto sign=sum.sum_units().negative;
        const auto v=delta(x[ch][i],y[ch][i]),hum=delta(0.,estimated_hum[ch][i]);
        if(!v||!hum)return {};
        if(!add_product(norm,*v,*v))return {};
        Energy term{};
        if(!add_product(term,*v,*hum))return {};
        const bool opposite=sign!=((std::bit_cast<std::uint64_t>(estimated_hum[ch][i])>>63)!=0);
        auto& dst=opposite?negative:positive;
        if(!add_product(dst,term,two))return {};
    }
    if(stopped())return {};
    const Energy zero{};
    if(compare(norm,zero)==0)return DehumReferenceStrictBenefit{
        false,false,{},project_upper?std::optional<double>{0.}:std::nullopt};
    // C = norm + 2<h,d>, in exact squared sample units.
    const std::array<std::uint32_t,1> one{1};
    if(!add_product(positive,norm,one))return {};
    const bool center_negative=compare(negative,positive)>0;
    const auto subtract=[](const Energy& large,const Energy& smaller_operand)->std::optional<Energy>{
        Energy difference{};
        std::uint64_t borrow=0;
        for(std::size_t i=0;i<difference.size();++i){
            const auto sub=std::uint64_t(smaller_operand[i])+borrow;
            difference[i]=static_cast<std::uint32_t>(std::uint64_t(large[i])-sub);
            borrow=std::uint64_t(large[i])<sub?1U:0U;
        }
        if(borrow!=0)return {};
        return difference;
    };
    const auto center=subtract(center_negative?negative:positive,
        center_negative?positive:negative);
    if(!center)return {};
    const auto& magnitude=*center;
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
    const bool strict=center_negative&&compare(lhs,rhs)>0;
    DehumReferenceStrictBenefit out{true,strict,{},{}};
    if(!project_upper)return out;
    // Evaluate U<=q without any floating sqrt or arithmetic:
    // q-C must be nonnegative and (q-C)^2 >= 4R²D.
    constexpr std::uint64_t max_finite=0x7fefffffffffffffULL;
    const auto encloses=[&](std::uint64_t bits,bool q_negative)->std::optional<bool>{
        const auto q=mean_square_bound(std::bit_cast<double>(bits),1);
        if(!q)return {};
        Energy gap{};
        if(q_negative){
            if(!center_negative||compare(magnitude,*q)<0)return false;
            const auto diff=subtract(magnitude,*q);
            if(!diff)return {};
            gap=*diff;
        }else if(center_negative){
            gap=magnitude;
            if(!add_product(gap,*q,one))return {};
        }else{
            if(compare(*q,magnitude)<0)return false;
            const auto diff=subtract(*q,magnitude);
            if(!diff)return {};
            gap=*diff;
        }
        Wide square{};
        if(!add_product(square,gap,gap))return {};
        return compare(square,rhs)>=0;
    };
    std::uint64_t lo=0,hi=max_finite;
    if(strict){
        // Largest representable negative magnitude with U<=-Q.
        while(lo<hi){
            if(stopped())return {};
            const auto mid=lo+(hi-lo+1)/2;
            const auto admissible=encloses(mid,true);
            if(!admissible)return {};
            if(*admissible)lo=mid;else hi=mid-1;
        }
        if(lo!=0){
            out.finite_negative_upper=std::bit_cast<double>(lo|(std::uint64_t{1}<<63));
            out.finite_upper=out.finite_negative_upper;
        }else out.finite_upper=0.; // negative but no negative binary64 upper
    }else{
        const auto maximum=encloses(max_finite,false);
        if(!maximum)return {};
        if(!*maximum){if(stopped())return {};return out;}
        // Least nonnegative finite upper, including exact equality at 0.
        while(lo<hi){
            if(stopped())return {};
            const auto mid=lo+(hi-lo)/2;
            const auto admissible=encloses(mid,false);
            if(!admissible)return {};
            if(*admissible)hi=mid;else lo=mid+1;
        }
        out.finite_upper=std::bit_cast<double>(lo);
    }
    if(stopped())return {};
    return out;
}

// Existing scalar API delegates to the same exact reducer. Planar
// callers do not allocate or concatenate sample buffers.
[[nodiscard]] inline std::optional<DehumReferenceStrictBenefit>
dehum_reference_strict_benefit(std::span<const double> x,std::span<const double> y,
    std::span<const double> estimated_hum,double radius,std::size_t sample_cap,
    bool independent_bound_premises,const std::atomic<bool>* cancellation=nullptr,
    bool project_upper=false) noexcept
{
    const std::array<std::span<const double>,1> xx{x},yy{y},hh{estimated_hum};
    return dehum_reference_strict_benefit_planar(xx,yy,hh,radius,sample_cap,
        independent_bound_premises,cancellation,project_upper);
}
}
