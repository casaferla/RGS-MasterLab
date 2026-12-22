#pragma once
#include "dehum_reference_impact_geometry.hpp"
#include "dc_reference_exact_sum.hpp"
#include <algorithm>
#include <cstdint>

namespace rgsml::dsp::internal {
namespace dehum_impact_exact_detail {
// Reuse the already qualified binary64 integer-unit decomposition.
// No DC observation or correction semantics are imported.
using Units=std::array<std::uint32_t,68>;
using Energy=std::array<std::uint32_t,136>;
template<std::size_t N> inline int compare(const std::array<std::uint32_t,N>& a,
    const std::array<std::uint32_t,N>& b) noexcept {
    for(std::size_t i=N;i>0;--i)if(a[i-1]!=b[i-1])return a[i-1]<b[i-1]?-1:1;
    return 0;
}
inline std::optional<Units> delta(double x,double y) noexcept {
    DcReferenceExactSum sum;
    if(!sum.add(y,2)||!sum.add(-x,2))return {};
    const auto magnitude=sum.sum_units().magnitude;
    Units out{};
    for(std::size_t i=0;i<magnitude.size();++i){
        out[2*i]=static_cast<std::uint32_t>(magnitude[i]);
        out[2*i+1]=static_cast<std::uint32_t>(magnitude[i]>>32);
    }
    return out;
}
// Exact base-2^32 schoolbook product-add. Each intermediate is
// bounded by (2^32-1)^2+2*(2^32-1)=2^64-1.
template<std::size_t N,std::size_t A,std::size_t B> inline bool add_product(std::array<std::uint32_t,N>& out,
    const std::array<std::uint32_t,A>& a,const std::array<std::uint32_t,B>& b) noexcept {
    std::size_t an=A,bn=B;
    while(an&&a[an-1]==0)--an;
    while(bn&&b[bn-1]==0)--bn;
    if(an==0||bn==0)return true;
    if(an>out.size()||bn>out.size()-an)return false;
    for(std::size_t i=0;i<an;++i){
        if(!a[i])continue;
        std::uint64_t carry=0;
        for(std::size_t j=0;j<bn;++j){
            const auto v=std::uint64_t(a[i])*b[j]+out[i+j]+carry;
            out[i+j]=static_cast<std::uint32_t>(v);carry=v>>32;
        }
        auto k=i+bn;
        while(carry!=0){
            if(k>=out.size())return false;
            const auto v=std::uint64_t(out[k])+carry;
            out[k++]=static_cast<std::uint32_t>(v);carry=v>>32;
        }
    }
    return true;
}
inline std::optional<Energy> mean_square_bound(double limit,std::uint64_t length) noexcept {
    const auto u=delta(0.,limit);
    if(!u||limit<0.||length==0)return {};
    // Represented M * length in units of 2^-2148, not a rounded
    // floating multiplication. Shift by 1074 bits.
    std::array<std::uint32_t,102> shifted{};
    for(std::size_t i=0;i<u->size();++i){
        shifted[i+33]|=(*u)[i]<<18;
        shifted[i+34]|=(*u)[i]>>14;
    }
    const std::array<std::uint32_t,2> count{
        static_cast<std::uint32_t>(length),static_cast<std::uint32_t>(length>>32)};
    Energy out{};
    if(!add_product(out,shifted,count))return {};
    return out;
}
}
struct DehumReferenceImpactRow final {
    DehumReferenceImpactWindow window;
    std::size_t channel;
    dehum_impact_exact_detail::Units peak_units;
    dehum_impact_exact_detail::Energy square_sum_units;
    bool peak_pass,mean_square_pass;
};
struct DehumReferenceImpactResult final {
    dehum_impact_exact_detail::Units global_peak_units;
    bool global_peak_pass,all_pass;
    std::size_t sample_comparisons;
    std::vector<DehumReferenceImpactRow> rows;
};
// Private exact study result only, on represented binary64 full native
// pairs. Not a risk policy or authenticated candidate. Peak units 2^-1074;
// squared sum units 2^-2148. The window length is the MS denominator.
// Separate explicit engineering sample-work cap is not a host lease.
[[nodiscard]] inline std::optional<DehumReferenceImpactResult>
dehum_reference_impact(std::span<const std::span<const double>> x,
    std::span<const std::span<const double>> y,
    std::span<const DehumReferenceImpactScale> scales,double global_peak,
    std::size_t window_cap,std::size_t sample_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    using namespace dehum_impact_exact_detail;
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||(x.size()!=1&&x.size()!=2)||y.size()!=x.size()||
       x.front().empty()||sample_cap==0)return {};
    const auto n=x.front().size(),channels=x.size();
    if(n>sample_cap/channels)return {};
    for(std::size_t c=0;c<channels;++c)
        if(x[c].size()!=n||y[c].size()!=n)return {};
    const auto geometry=dehum_reference_impact_geometry(n,scales,global_peak,window_cap,cancellation);
    if(!geometry)return {};
    std::size_t work=n*channels;
    for(const auto& window:geometry->windows){
        if(stopped()||window.end-window.begin>(sample_cap-work)/channels)return {};
        work+=(window.end-window.begin)*channels;
    }
    if(geometry->windows.size()>(std::numeric_limits<std::size_t>::max)()/channels)return {};
    const auto gbound=delta(0.,global_peak);
    if(!gbound)return {};
    try{
        DehumReferenceImpactResult out{{},false,false,work,{}};
        out.rows.reserve(geometry->windows.size()*channels);
        // Check the entire pair, including samples outside any local focus.
        for(std::size_t c=0;c<channels;++c)
            for(std::size_t i=0;i<n;++i){
                if(stopped())return {};
                const auto v=delta(x[c][i],y[c][i]);
                if(!v)return {};
                if(compare(*v,out.global_peak_units)>0)out.global_peak_units=*v;
            }
        out.global_peak_pass=compare(out.global_peak_units,*gbound)<=0;
        out.all_pass=out.global_peak_pass;
        for(const auto& window:geometry->windows){
            if(stopped())return {};
            const auto& scale=scales[window.scale];
            const auto p=delta(0.,scale.peak_limit);
            const auto m=mean_square_bound(scale.mean_square_limit,window.end-window.begin);
            if(!p||!m)return {};
            for(std::size_t c=0;c<channels;++c){
                DehumReferenceImpactRow row{window,c,{},{},false,false};
                for(auto i=window.begin;i<window.end;++i){
                    if(stopped())return {};
                    const auto v=delta(x[c][i],y[c][i]);
                    if(!v||!add_product(row.square_sum_units,*v,*v))return {};
                    if(compare(*v,row.peak_units)>0)row.peak_units=*v;
                }
                row.peak_pass=compare(row.peak_units,*p)<=0;
                row.mean_square_pass=compare(row.square_sum_units,*m)<=0;
                out.all_pass=out.all_pass&&row.peak_pass&&row.mean_square_pass;
                out.rows.push_back(std::move(row));
            }
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}
}
