#pragma once
#include "dc_reference_measure.hpp"
#include <algorithm>

namespace rgsml::dsp::internal {
// Exact DM2 bound represented as signed numerator / (count*2^1074).
// |numerator| < 2*n*2^2098, hence 34 limbs suffice; cross products
// by another uint64 count fit in 35 limbs. No rounding of DM1 mean.
namespace dc_bias_detail {
template<std::size_t N> using Words=std::array<std::uint64_t,N>;
template<std::size_t N> inline int compare(const Words<N>& a,const Words<N>& b) noexcept {
    for(std::size_t i=N;i>0;--i)if(a[i-1]!=b[i-1])return a[i-1]<b[i-1]?-1:1;
    return 0;
}
template<std::size_t N> inline bool add(Words<N>& a,const Words<N>& b) noexcept {
    std::uint64_t carry=0;
    for(std::size_t i=0;i<N;++i){
        auto v=a[i]+b[i],next=v+carry;
        carry=(v<a[i]||next<v)?1U:0U;a[i]=next;
    }
    return carry==0;
}
template<std::size_t N> inline Words<N> subtract(const Words<N>& a,const Words<N>& b) noexcept {
    Words<N> out{};std::uint64_t borrow=0;
    for(std::size_t i=0;i<N;++i){
        const auto v=a[i]-b[i];out[i]=v-borrow;
        borrow=(a[i]<b[i]||v<borrow)?1U:0U;
    }
    return out;
}
template<std::size_t N,std::size_t M> inline std::optional<Words<M>>
multiply(const Words<N>& a,std::uint64_t n) noexcept {
    static_assert(M>=N);
    Words<M> x{},out{};
    std::copy(a.begin(),a.end(),x.begin());
    while(n!=0){
        if((n&1U)!=0&&!add(out,x))return {};
        n>>=1;
        if(n==0)break;
        std::uint64_t carry=0;
        for(auto& word:x){
            auto next=word>>63;word=(word<<1)|carry;carry=next;
        }
        if(carry!=0)return {};
    }
    return out;
}
}
struct DcReferenceBiasEndpoint final {
    DcReferenceExactSum::SignedUnits numerator;
    std::uint64_t count;
};
[[nodiscard]] inline std::optional<DcReferenceBiasEndpoint>
dc_reference_bias_endpoint(const DcReferenceExactSum& mean,double residual) noexcept {
    using namespace dc_bias_detail;
    DcReferenceExactSum single;
    if(mean.count()==0||!single.add(residual,1))return {};
    const auto a=mean.sum_units(),b=single.sum_units();
    const auto scaled=multiply<34,34>(b.magnitude,mean.count());
    if(!scaled)return {};
    auto result=a;
    if(a.negative!=b.negative){
        if(!add(result.magnitude,*scaled))return {};
    }else{
        const auto cmp=compare(a.magnitude,*scaled);
        if(cmp>=0)result.magnitude=subtract(a.magnitude,*scaled);
        else{result.magnitude=subtract(*scaled,a.magnitude);result.negative=!a.negative;}
    }
    if(compare(result.magnitude,Words<34>{})==0)result.negative=false;
    return DcReferenceBiasEndpoint{result,mean.count()};
}
[[nodiscard]] inline std::optional<int> dc_reference_compare_bias(
    const DcReferenceBiasEndpoint& a,const DcReferenceBiasEndpoint& b) noexcept {
    using namespace dc_bias_detail;
    if(a.count==0||b.count==0)return {};
    const auto x=multiply<34,35>(a.numerator.magnitude,b.count);
    const auto y=multiply<34,35>(b.numerator.magnitude,a.count);
    if(!x||!y)return {};
    const bool na=a.numerator.negative&&compare(*x,Words<35>{})!=0;
    const bool nb=b.numerator.negative&&compare(*y,Words<35>{})!=0;
    if(na!=nb)return na?-1:1;
    const auto cmp=compare(*x,*y);
    return na?-cmp:cmp;
}
struct DcReferenceResidualBounds final {
    DcReferenceSupport support;
    double lower,upper;
};
enum class DcReferenceBiasState { unavailable,inconsistent,zero_compatible,conditional_nonzero };
struct DcReferenceBiasResult final {
    DcReferenceBiasState state=DcReferenceBiasState::unavailable;
    std::optional<DcReferenceBiasEndpoint> lower,upper;
};
// All four externally assessed premises must be independently PASS.
// Trusted private study data only: this cannot authenticate currentness,
// clean residual bounds or support provenance. No action authorization.
[[nodiscard]] inline std::optional<DcReferenceBiasResult> dc_reference_bias_interval(
    std::span<const DcReferenceMeasurement> observations,
    std::span<const DcReferenceResidualBounds> residual,
    std::size_t channel,std::array<std::optional<bool>,4> premises,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||channel>1||observations.size()!=residual.size())return {};
    for(std::size_t i=0;i<observations.size();++i){
        if(stopped())return {};
        const auto& m=observations[i];const auto& r=residual[i];
        if(m.support!=r.support||m.support.channel!=channel||m.support.begin>=m.support.end||
           m.sum.count()!=m.support.end-m.support.begin||
           !std::isfinite(r.lower)||!std::isfinite(r.upper)||r.lower>r.upper)return {};
        if(i!=0){
            const auto& p=observations[i-1].support;
            if(!(std::tie(p.begin,p.end)<std::tie(m.support.begin,m.support.end)))return {};
        }
    }
    if(observations.empty()||std::any_of(premises.begin(),premises.end(),
        [](auto p){return !p.value_or(false);}))return DcReferenceBiasResult{};
    DcReferenceBiasResult out;
    for(std::size_t i=0;i<observations.size();++i){
        if(stopped())return {};
        const auto lo=dc_reference_bias_endpoint(observations[i].sum,residual[i].upper);
        const auto hi=dc_reference_bias_endpoint(observations[i].sum,residual[i].lower);
        if(!lo||!hi)return {};
        if(!out.lower){out.lower=lo;out.upper=hi;}
        else{
            const auto lc=dc_reference_compare_bias(*lo,*out.lower);
            const auto hc=dc_reference_compare_bias(*hi,*out.upper);
            if(!lc||!hc)return {};
            if(*lc>0)out.lower=lo;
            if(*hc<0)out.upper=hi;
        }
    }
    const DcReferenceBiasEndpoint zero{{false,{}},1};
    const auto order=dc_reference_compare_bias(*out.lower,*out.upper);
    const auto lower=dc_reference_compare_bias(*out.lower,zero);
    const auto upper=dc_reference_compare_bias(*out.upper,zero);
    if(stopped()||!order||!lower||!upper)return {};
    out.state=*order>0?DcReferenceBiasState::inconsistent:
        (*lower<=0&&*upper>=0?DcReferenceBiasState::zero_compatible:DcReferenceBiasState::conditional_nonzero);
    return out;
}
}
