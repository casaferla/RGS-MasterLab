#pragma once
#include "dc_reference_bias_interval.hpp"
#include "dehum_reference_impact.hpp"
#include <numeric>

namespace rgsml::dsp::internal {
// DS1/DS2 v0.44 private mathematics only. No O1 trigger, O2-P1,
// actual render, default, provider, or regional write authorization.
struct DcStudyScope final {std::size_t begin,end;};
struct DcStudyGrid final {
    std::size_t frames,channels,scope_samples;
    std::vector<std::array<double,2>> offsets;
};
namespace dc_study_detail {
namespace exact=dehum_impact_exact_detail;
using Mag=exact::Energy;
using Signed=DcReferenceExactSum::SignedUnits;
inline bool stopped(const std::atomic<bool>* c)noexcept{return c&&c->load(std::memory_order_acquire);}
inline bool geometry(std::span<const std::span<const double>> x,std::uint64_t fs,
    std::span<const DcStudyScope> scopes,std::size_t cap,const std::atomic<bool>* c)noexcept{
    if(stopped(c)||(x.size()!=1&&x.size()!=2)||x.size()!=scopes.size()||
       x.front().empty()||x.front().size()>cap/x.size()||
       (fs!=44100&&fs!=48000&&fs!=88200&&fs!=96000&&fs!=176400&&fs!=192000))return false;
    for(std::size_t ch=0;ch<x.size();++ch){
        if(x[ch].size()!=x.front().size()||scopes[ch].begin>scopes[ch].end||
           scopes[ch].end>x[ch].size())return false;
        for(auto v:x[ch])if(stopped(c)||!std::isfinite(v))return false;
    }
    return true;
}
inline exact::Units split(const Signed& a)noexcept{
    exact::Units out{};
    for(std::size_t i=0;i<a.magnitude.size();++i){
        out[2*i]=static_cast<std::uint32_t>(a.magnitude[i]);
        out[2*i+1]=static_cast<std::uint32_t>(a.magnitude[i]>>32);
    }
    return out;
}
inline std::array<std::uint32_t,2> scalar(std::uint64_t x)noexcept{
    return {static_cast<std::uint32_t>(x),static_cast<std::uint32_t>(x>>32)};
}
inline bool zero(const Signed& s)noexcept{return dc_bias_detail::compare(s.magnitude,DcReferenceExactSum::Magnitude{})==0;}
inline bool lcm(std::uint64_t& d,std::uint64_t v)noexcept{
    if(!d||!v)return false;
    const auto a=d/std::gcd(d,v);
    if(a>(std::numeric_limits<std::uint64_t>::max)()/v)return false;
    d=a*v;return true;
}
}
[[nodiscard]] inline std::optional<DcStudyGrid> dc_ds1_grid(
    std::span<const std::span<const double>> source,std::uint64_t fs,
    std::span<const DcStudyScope> scopes,std::span<const std::span<const double>> offsets,
    std::size_t plan_cap,std::size_t scoped_work_cap,std::size_t tap_cap,
    const std::atomic<bool>* cancel=nullptr){
    using namespace dc_study_detail;
    if(!plan_cap||!scoped_work_cap||offsets.size()!=source.size()||
       !geometry(source,fs,scopes,tap_cap,cancel))return {};
    std::size_t plans=1,work=0;
    for(std::size_t ch=0;ch<source.size();++ch){
        const auto g=offsets[ch];
        if(g.empty()||g.size()>plan_cap/plans)return {};
        plans*=g.size();work+=scopes[ch].end-scopes[ch].begin;
        for(std::size_t i=0;i<g.size();++i)
            if(stopped(cancel)||!std::isfinite(g[i])||g[i]<-.25||g[i]>.25||
               (i&&!(g[i-1]<g[i])))return {};
    }
    if(work&&plans>scoped_work_cap/work)return {};
    try{
        DcStudyGrid out{source.front().size(),source.size(),work,{}};
        out.offsets.reserve(plans);
        for(double a:offsets[0]){
            if(source.size()==1){if(stopped(cancel))return {};out.offsets.push_back({a,0.});}
            else for(double b:offsets[1]){
                if(stopped(cancel))return {};
                out.offsets.push_back({a,b});
            }
        }
        if(stopped(cancel)||out.offsets.size()!=plans)return {};
        return out;
    }catch(...){return {};}
}
struct DcStudyBias final {DcReferenceBiasEndpoint lower,upper;};
struct DcStudyScore final {bool negative{};dc_study_detail::Mag magnitude{};};
struct DcStudyInterval final {DcStudyScore lower,upper;std::uint64_t denominator;};
struct DcStudyImpactLimits final {double peak,mean_square,boundary;};
struct DcStudyImpactRow final {
    std::size_t count;
    dc_study_detail::exact::Units peak;
    dc_study_detail::Mag square_sum; // MS denominator count; empty undefined
    std::optional<dc_study_detail::Signed> entry_jump,exit_jump;
    bool pass;
};
struct DcStudyComparison final {
    bool no_op,bitwise_identity,impact_pass;
    std::optional<DcStudyInterval> interval;
    std::vector<DcStudyImpactRow> channels;
};
namespace dc_study_detail {
inline bool mag_zero(const Mag& x)noexcept{return exact::compare(x,Mag{})==0;}
inline int order(const DcStudyScore& a,const DcStudyScore& b)noexcept{
    if(a.negative!=b.negative)return a.negative?-1:1;
    const auto c=exact::compare(a.magnitude,b.magnitude);return a.negative?-c:c;
}
inline bool valid(const DcStudyInterval& i)noexcept{
    return i.denominator&&(!i.lower.negative||!mag_zero(i.lower.magnitude))&&
        (!i.upper.negative||!mag_zero(i.upper.magnitude))&&order(i.lower,i.upper)<=0;
}
inline DcStudyScore difference(const Mag& p,const Mag& n)noexcept{
    const bool neg=exact::compare(p,n)<0;
    const auto& a=neg?n:p;const auto& b=neg?p:n;
    Mag out{};std::uint64_t borrow=0;
    for(std::size_t j=0;j<out.size();++j){
        const auto sub=std::uint64_t(b[j])+borrow;
        out[j]=static_cast<std::uint32_t>(std::uint64_t(a[j])-sub);
        borrow=std::uint64_t(a[j])<sub?1U:0U;
    }
    return {neg,out};
}
inline bool add_bias(Mag& p,Mag& n,const Signed& d,const DcReferenceBiasEndpoint& b,
    std::uint64_t denominator)noexcept{
    Mag term{};
    if(!exact::add_product(term,split(d),split(b.numerator)))return false;
    auto& out=d.negative!=b.numerator.negative?n:p;
    // 2*b*sum(d), no rounded intermediate or doubled uint64.
    const auto scale=scalar(denominator/b.count);
    return exact::add_product(out,term,scale)&&exact::add_product(out,term,scale);
}
}
[[nodiscard]] inline std::optional<DcStudyComparison> dc_ds_reference(
    std::span<const std::span<const double>> x,std::span<const std::span<const double>> y,
    std::uint64_t fs,std::span<const DcStudyScope> scopes,
    std::span<const std::optional<DcStudyBias>> bias,
    std::span<const DcStudyImpactLimits> limits,bool common_binding,
    std::size_t tap_cap,const std::atomic<bool>* cancel=nullptr){
    using namespace dc_study_detail;
    if(!common_binding||x.size()!=y.size()||x.size()!=bias.size()||x.size()!=limits.size()||
       !geometry(x,fs,scopes,tap_cap,cancel)||!geometry(y,fs,scopes,tap_cap,cancel)||
       x.front().size()!=y.front().size())return {};
    std::uint64_t den=1;
    for(std::size_t ch=0;ch<x.size();++ch){
        const auto& l=limits[ch];
        for(double v:{l.peak,l.mean_square,l.boundary})if(!std::isfinite(v)||v<0.)return {};
        if(bias[ch]){
            const auto& b=*bias[ch];
            const auto cmp=dc_reference_compare_bias(b.lower,b.upper);
            if(!cmp||*cmp>0||!lcm(den,b.lower.count)||!lcm(den,b.upper.count))return {};
        }
    }
    try{
        DcStudyComparison out{true,true,true,{},{}};
        Mag lp{},ln{},up{},un{};
        bool covered=true;
        for(std::size_t ch=0;ch<x.size();++ch){
            const auto s=scopes[ch];const auto count=s.end-s.begin;
            if(count>(std::numeric_limits<std::uint64_t>::max)()/2)return {};
            DcStudyImpactRow row{count,{},{},{},{},true};
            DcReferenceExactSum sum;
            for(std::size_t i=0;i<x[ch].size();++i){
                if(stopped(cancel))return {};
                const auto a=x[ch][i],b=y[ch][i];
                const bool identical=std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);
                out.bitwise_identity=out.bitwise_identity&&identical;
                if(i<s.begin||i>=s.end){if(!identical)return {};continue;}
                DcReferenceExactSum d;
                if(!d.add(b,2)||!d.add(-a,2)||!sum.add(b,2*count)||!sum.add(-a,2*count))return {};
                const auto signed_d=d.sum_units();const auto magnitude=split(signed_d);
                out.no_op=out.no_op&&zero(signed_d);
                if(exact::compare(magnitude,row.peak)>0)row.peak=magnitude;
                if(!exact::add_product(row.square_sum,magnitude,magnitude))return {};
                if(i==s.begin&&s.begin>0)row.entry_jump=signed_d;
                if(i+1==s.end&&s.end<x[ch].size()){
                    auto exit=signed_d;if(!zero(exit))exit.negative=!exit.negative;
                    row.exit_jump=exit;
                }
            }
            const auto p=exact::delta(0.,limits[ch].peak),j=exact::delta(0.,limits[ch].boundary);
            if(!p||!j)return {};
            row.pass=exact::compare(row.peak,*p)<=0;
            if(count){
                const auto m=exact::mean_square_bound(limits[ch].mean_square,count);
                if(!m)return {};
                row.pass=row.pass&&exact::compare(row.square_sum,*m)<=0;
            }
            for(const auto* edge:{&row.entry_jump,&row.exit_jump})
                if(*edge)row.pass=row.pass&&exact::compare(split(**edge),*j)<=0;
            out.impact_pass=out.impact_pass&&row.pass;
            if(!exact::add_product(lp,row.square_sum,scalar(den))||
               !exact::add_product(up,row.square_sum,scalar(den)))return {};
            const auto d=sum.sum_units();
            if(!zero(d)){
                if(!bias[ch])covered=false;
                else{
                    const auto& b=*bias[ch];
                    if(!add_bias(lp,ln,d,d.negative?b.upper:b.lower,den)||
                       !add_bias(up,un,d,d.negative?b.lower:b.upper,den))return {};
                }
            }
            out.channels.push_back(std::move(row));
        }
        if(stopped(cancel))return {};
        if(covered){
            DcStudyInterval i{difference(lp,ln),difference(up,un),den};
            if(!valid(i))return {};
            out.interval=i;
        }
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
