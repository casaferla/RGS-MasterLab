#pragma once
#include "noise_reference_transfer.hpp"

namespace rgsml::dsp::internal {
// NS1 v0.38, private conditional temporal reference. No spectral-to-phase
// inference, provider, perceptual risk certificate or execution authority.
using NoiseScoreMagnitude=dehum_impact_exact_detail::Energy;
struct NoiseScore final {
    bool negative{};
    NoiseScoreMagnitude magnitude{}; // exact units 2^-2148
};
struct NoiseScoreInterval final {NoiseScore lower,upper;};
struct NoiseTemporalBlock final {
    std::size_t channel,begin,end;
    std::span<const double> center;
    double radius;
    bool independently_justified;
};
struct NoiseTemporalScore final {
    NoiseScoreInterval global{};
    std::vector<NoiseScoreInterval> local;
    bool no_op{true},bitwise_identity{true};
};
namespace noise_selection_detail {
namespace impact=dehum_impact_exact_detail;
using Mag=NoiseScoreMagnitude;
inline bool zero(const Mag& x)noexcept{return impact::compare(x,Mag{})==0;}
inline int order(const NoiseScore& a,const NoiseScore& b)noexcept{
    if(a.negative!=b.negative)return a.negative?-1:1;
    const auto c=impact::compare(a.magnitude,b.magnitude);
    return a.negative?-c:c;
}
inline bool valid(const NoiseScore& x)noexcept{return !x.negative||!zero(x.magnitude);}
inline bool valid(const NoiseScoreInterval& x)noexcept{
    return valid(x.lower)&&valid(x.upper)&&order(x.lower,x.upper)<=0;
}
inline NoiseScore signed_difference(const Mag& p,const Mag& n)noexcept{
    if(impact::compare(p,n)>=0)return {false,noise_transfer_detail::subtract(p,n)};
    return {true,noise_transfer_detail::subtract(n,p)};
}
inline std::optional<NoiseScore> add(NoiseScore a,const NoiseScore& b)noexcept{
    if(a.negative!=b.negative)return a.negative?
        signed_difference(b.magnitude,a.magnitude):signed_difference(a.magnitude,b.magnitude);
    std::uint64_t carry=0;
    for(std::size_t j=0;j<a.magnitude.size();++j){
        const auto v=std::uint64_t(a.magnitude[j])+b.magnitude[j]+carry;
        a.magnitude[j]=static_cast<std::uint32_t>(v);carry=v>>32;
    }
    if(carry)return {};
    return a;
}
inline bool shift(Mag& a,unsigned n)noexcept{
    std::uint32_t carry=0;
    for(auto& limb:a){
        const auto next=limb>>(32-n);
        limb=(limb<<n)|carry;carry=next;
    }
    return carry==0;
}
inline bool increment(Mag& a)noexcept{
    for(auto& limb:a)if(++limb!=0)return true;
    return false;
}
inline unsigned bit(const Mag& a,std::size_t j)noexcept{
    return (a[j/32]>>(j%32))&1U;
}
// q = ceil(2^k sqrt(ss))/2^k. ss is represented in 2^-2148
// units. Restore the integer square root of ss >> 2*(1074-k),
// retaining discarded-bit information for the exact upward ceiling.
// Return q in units 2^-1074 (not a binary64 projection).
inline std::optional<Mag> sqrt_upper(const Mag& ss,unsigned k,
    const std::atomic<bool>* cancellation=nullptr)noexcept{
    if(k>256||noise_bank_detail::stopped(cancellation))return {};
    const auto drop=std::size_t{1074}-k;
    std::size_t top=ss.size()*32;
    while(top&&!bit(ss,top-1))--top;
    Mag root{},rem{};
    for(std::size_t pair=(top+1)/2;pair>drop;){
        --pair;
        if(noise_bank_detail::stopped(cancellation)||!shift(rem,2))return {};
        rem[0]|=bit(ss,2*pair)|(bit(ss,2*pair+1)<<1);
        auto trial=root;
        if(!shift(trial,2)||!shift(root,1))return {};
        trial[0]|=1;
        if(impact::compare(rem,trial)>=0){
            rem=noise_transfer_detail::subtract(rem,trial);
            root[0]|=1;
        }
    }
    bool discarded=false;
    for(std::size_t j=0;j<std::min(top,2*drop);++j)
        if(bit(ss,j)){discarded=true;break;}
    if((discarded||!zero(rem))&&!increment(root))return {};
    Mag out{};
    for(std::size_t j=0;j<root.size()*32;++j){
        if(!bit(root,j))continue;
        if(j+drop>=out.size()*32)return {};
        out[(j+drop)/32]|=std::uint32_t{1}<<((j+drop)%32);
    }
    if(noise_bank_detail::stopped(cancellation))return {};
    return out;
}
} // namespace noise_selection_detail

// Common canonical full-tap partition; every channel covered once.
// Centers/radii supplied independently of candidate score. Binding and
// coverage assertions are symbolic external premises, not authenticated.
[[nodiscard]] inline std::optional<NoiseTemporalScore> noise_ns1_reference(
    std::span<const std::span<const double>> x,
    std::span<const std::span<const double>> y,
    std::span<const NoiseTemporalBlock> blocks,unsigned k,
    bool common_binding_justified,std::size_t block_cap,std::size_t sample_cap,
    const std::atomic<bool>* cancellation=nullptr){
    using namespace noise_selection_detail;
    using noise_bank_detail::stopped;
    if(stopped(cancellation)||!common_binding_justified||k>256||
       (x.size()!=1&&x.size()!=2)||y.size()!=x.size()||x.front().empty()||
       x.front().size()>sample_cap/x.size()||blocks.empty()||blocks.size()>block_cap)return {};
    const auto frames=x.front().size();
    for(std::size_t ch=0;ch<x.size();++ch)
        if(x[ch].size()!=frames||y[ch].size()!=frames)return {};
    std::size_t ch=0,begin=0;
    for(const auto& b:blocks){
        if(stopped(cancellation)||ch>=x.size()||b.channel!=ch||b.begin!=begin||
           b.end<=b.begin||b.end>frames||b.center.size()!=b.end-b.begin||
           !b.independently_justified||!noise_transfer_detail::finite_nonnegative(b.radius))return {};
        begin=b.end;
        if(begin==frames){++ch;begin=0;}
    }
    if(ch!=x.size()||begin!=0)return {};
    try{
        NoiseTemporalScore out;
        out.local.reserve(blocks.size());
        const std::array<std::uint32_t,1> two{2},one{1};
        for(const auto& b:blocks){
            Mag norm{},p{},n{};
            for(std::size_t j=b.begin;j<b.end;++j){
                if(stopped(cancellation))return {};
                const auto a=x[b.channel][j],v=y[b.channel][j],h=b.center[j-b.begin];
                const auto d=declip_evidence_detail::sum(v,-a);
                const auto center=declip_evidence_detail::sum(h);
                if(!d||!center)return {};
                const auto du=noise_transfer_detail::split(*d);
                const auto hu=noise_transfer_detail::split(*center);
                Mag term{};
                if(!impact::add_product(norm,du,du)||!impact::add_product(term,du,hu)||
                   !impact::add_product(d->negative!=center->negative?n:p,term,two))return {};
                out.bitwise_identity=out.bitwise_identity&&
                    std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(v);
            }
            if(!impact::add_product(p,norm,one))return {};
            out.no_op=out.no_op&&zero(norm);
            const auto t=signed_difference(p,n);
            const auto r=impact::delta(0.,b.radius);
            const auto q=sqrt_upper(norm,k,cancellation);
            Mag rq{},width{};
            if(!r||!q||!impact::add_product(rq,*r,*q)||!impact::add_product(width,rq,two))return {};
            const auto lo=add(t,NoiseScore{!zero(width),width});
            const auto hi=add(t,NoiseScore{false,width});
            if(!lo||!hi)return {};
            const auto gl=add(out.global.lower,*lo),gu=add(out.global.upper,*hi);
            if(!gl||!gu)return {};
            out.global={*gl,*gu};out.local.push_back({*lo,*hi});
        }
        if(stopped(cancellation))return {};
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
