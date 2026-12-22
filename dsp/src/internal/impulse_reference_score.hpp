#pragma once
#include "impulse_reference_adapter.hpp"
#include <numeric>

namespace rgsml::dsp::internal {
// IS1 v0.34. One common independently justified outer box, not a
// provider, reconstruction, fit, actual clean proof or policy.
struct ImpulseCleanAnchor final {
    std::size_t channel,left,right;
    double curvature;
    bool endpoints_justified,curvature_justified;
};
struct ImpulseCleanCoordinate final {
    std::size_t channel,index;
    DeclipEvidenceUnits lower,upper; // units 2^-1074 / denominator
    std::uint64_t denominator;
};
struct ImpulseCleanBox final {
    std::size_t frames,channels;
    std::uint64_t denominator; // common exact score denominator
    std::vector<ImpulseCleanCoordinate> coordinates;
};
namespace impulse_score_detail {
using impulse_chord_detail::stopped;
namespace arithmetic=declip_context_detail;
namespace exact=dehum_impact_exact_detail;
using Signed=DeclipEvidenceUnits;
using Mag=exact::Energy;
inline bool common_denominator(std::uint64_t& d,std::uint64_t v)noexcept{
    if(!d||!v)return false;
    const auto a=d/std::gcd(d,v);
    if(a>(std::numeric_limits<std::uint64_t>::max)()/v)return false;
    d=a*v;return true;
}
inline bool valid_tap(std::span<const std::span<const double>> tap,std::size_t cap,
    const std::atomic<bool>* cancel)noexcept{
    if(stopped(cancel)||(tap.size()!=1&&tap.size()!=2)||tap.front().empty()||
       tap.front().size()>cap/tap.size())return false;
    for(const auto plane:tap){
        if(plane.size()!=tap.front().size())return false;
        for(auto v:plane)if(stopped(cancel)||!std::isfinite(v))return false;
    }
    return true;
}
}
[[nodiscard]] inline std::optional<ImpulseCleanBox> impulse_is1_box(
    std::span<const std::span<const double>> tap,
    std::span<const ImpulseCleanAnchor> anchors,bool common_binding_justified,
    std::size_t coordinate_cap,std::size_t sample_cap,const std::atomic<bool>* cancel=nullptr){
    using namespace impulse_score_detail;
    if(!common_binding_justified||!coordinate_cap||!valid_tap(tap,sample_cap,cancel))return {};
    const auto frames=tap.front().size();
    std::uint64_t denominator=1;
    std::size_t count=0;
    for(std::size_t j=0;j<anchors.size();++j){
        const auto& a=anchors[j];
        const auto k=declip_evidence_detail::sum(a.curvature);
        if(stopped(cancel)||a.channel>=tap.size()||a.left>=a.right||a.right>=frames||
           a.right-a.left<2||a.right-a.left>(std::size_t{1}<<20)||
           !k||k->negative||!a.endpoints_justified||!a.curvature_justified)return {};
        if(j){const auto& p=anchors[j-1];
            if(p.channel>a.channel||(p.channel==a.channel&&p.right>a.left+1))return {};
        }
        const auto n=a.right-a.left-1;
        if(n>coordinate_cap-count||!common_denominator(denominator,2*(static_cast<std::uint64_t>(n)+1)))return {};
        count+=n;
    }
    try{
        ImpulseCleanBox out{frames,tap.size(),denominator,{}};
        out.coordinates.reserve(count);
        for(const auto& a:anchors){
            if(stopped(cancel))return {};
            // Reuse only the exact rational endpoint arithmetic,
            // not Declip region/rail/eligibility semantics.
            const auto l=declip_evidence_detail::sum(tap[a.channel][a.left]);
            const auto r=declip_evidence_detail::sum(tap[a.channel][a.right]);
            const auto k=declip_evidence_detail::sum(a.curvature);
            if(!l||!r||!k)return {};
            const auto m=static_cast<std::uint64_t>(a.right-a.left);
            for(std::uint64_t i=1;i<m;++i){
                if(stopped(cancel))return {};
                const auto lo=arithmetic::endpoint(*l,*r,*k,m,i);
                const auto hi=arithmetic::endpoint(*l,*r,arithmetic::negate(*k),m,i);
                if(!lo||!hi||declip_evidence_detail::compare(*lo,*hi)>0)return {};
                out.coordinates.push_back({a.channel,a.left+static_cast<std::size_t>(i),*lo,*hi,2*m});
            }
        }
        if(stopped(cancel)||out.coordinates.size()!=count)return {};
        return out;
    }catch(...){return {};}
}
struct ImpulseScore final {
    bool negative{};
    impulse_score_detail::Mag magnitude{}; // units 2^-2148 / common denominator
};
struct ImpulseScoreInterval final {ImpulseScore lower,upper;std::uint64_t denominator;};
struct ImpulseTemporalScore final {
    std::optional<ImpulseScoreInterval> interval; // absent: changed-coordinate evidence unavailable
    bool no_op,bitwise_identity;
};
namespace impulse_score_detail {
inline bool zero(const Mag& x)noexcept{return exact::compare(x,Mag{})==0;}
inline int order(const ImpulseScore& a,const ImpulseScore& b)noexcept{
    if(a.negative!=b.negative)return a.negative?-1:1;
    const auto c=exact::compare(a.magnitude,b.magnitude);return a.negative?-c:c;
}
inline bool valid(const ImpulseScore& x)noexcept{return !x.negative||!zero(x.magnitude);}
inline bool valid(const ImpulseScoreInterval& x)noexcept{
    return x.denominator&&valid(x.lower)&&valid(x.upper)&&order(x.lower,x.upper)<=0;
}
inline ImpulseScore difference(const Mag& p,const Mag& n)noexcept{
    const bool neg=exact::compare(p,n)<0;
    const auto& big=neg?n:p;const auto& small_mag=neg?p:n;
    Mag out{};std::uint64_t borrow=0;
    for(std::size_t j=0;j<out.size();++j){
        const auto sub=std::uint64_t(small_mag[j])+borrow;
        out[j]=static_cast<std::uint32_t>(std::uint64_t(big[j])-sub);
        borrow=std::uint64_t(big[j])<sub?1U:0U;
    }
    return {neg,out};
}
inline bool add_term(Mag& p,Mag& n,const Signed& d,const Signed& sum_xy,
    const Signed& bound,std::uint64_t denominator,std::uint64_t factor)noexcept{
    const auto a=arithmetic::scale(sum_xy,denominator),b=arithmetic::scale(bound,2);
    if(!a||!b)return false;
    const auto diff=arithmetic::add(*a,arithmetic::negate(*b));
    if(!diff)return false;
    Mag term{};
    if(!exact::add_product(term,impulse_chord_detail::split(d),impulse_chord_detail::split(*diff)))return false;
    return exact::add_product(d.negative!=diff->negative?n:p,term,impulse_chord_detail::scalar(factor));
}
}
[[nodiscard]] inline std::optional<ImpulseTemporalScore> impulse_is1_reference(
    std::span<const std::span<const double>> x,std::span<const std::span<const double>> y,
    const ImpulseCleanBox& box,bool common_binding_justified,
    std::size_t coordinate_cap,std::size_t sample_cap,const std::atomic<bool>* cancel=nullptr){
    using namespace impulse_score_detail;
    if(!common_binding_justified||!coordinate_cap||!box.denominator||
       !valid_tap(x,sample_cap,cancel)||!valid_tap(y,sample_cap,cancel)||
       x.size()!=y.size()||x.size()!=box.channels||x.front().size()!=box.frames||
       y.front().size()!=box.frames||box.coordinates.size()>coordinate_cap)return {};
    std::uint64_t denominator=1;
    for(std::size_t j=0;j<box.coordinates.size();++j){
        const auto& c=box.coordinates[j];
        if(stopped(cancel)||c.channel>=box.channels||c.index>=box.frames||
           !c.denominator||!common_denominator(denominator,c.denominator)||
           declip_evidence_detail::compare(c.lower,c.upper)>0||
           (c.lower.negative&&arithmetic::zero(c.lower.magnitude))||
           (c.upper.negative&&arithmetic::zero(c.upper.magnitude)))return {};
        if(j){const auto& p=box.coordinates[j-1];
            if(p.channel>c.channel||(p.channel==c.channel&&p.index>=c.index))return {};
        }
    }
    if(denominator!=box.denominator)return {};
    Mag lp{},ln{},up{},un{};
    bool covered=true,no_op=true,identity=true;
    std::size_t pos=0;
    for(std::size_t ch=0;ch<x.size();++ch)for(std::size_t i=0;i<box.frames;++i){
        if(stopped(cancel))return {};
        const auto a=x[ch][i],b=y[ch][i];
        identity=identity&&std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);
        const bool present=pos<box.coordinates.size()&&box.coordinates[pos].channel==ch&&box.coordinates[pos].index==i;
        const auto* c=present?&box.coordinates[pos++]:nullptr;
        const auto d=declip_evidence_detail::sum(b,-a);
        if(!d)return {};
        if(arithmetic::zero(d->magnitude))continue;
        no_op=false;
        if(!c){covered=false;continue;}
        const auto xy=declip_evidence_detail::sum(a,b);
        if(!xy)return {};
        const auto factor=box.denominator/c->denominator;
        // d*(y+x-2s) decreases in s for d>0, increases for d<0.
        const auto& low=d->negative?c->lower:c->upper;
        const auto& high=d->negative?c->upper:c->lower;
        if(!add_term(lp,ln,*d,*xy,low,c->denominator,factor)||
           !add_term(up,un,*d,*xy,high,c->denominator,factor))return {};
    }
    if(stopped(cancel)||pos!=box.coordinates.size())return {};
    if(!covered)return ImpulseTemporalScore{{},no_op,identity};
    const ImpulseScoreInterval interval{difference(lp,ln),difference(up,un),box.denominator};
    if(!valid(interval))return {};
    return ImpulseTemporalScore{interval,no_op,identity};
}
} // namespace rgsml::dsp::internal
