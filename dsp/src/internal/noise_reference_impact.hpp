#pragma once
#include "noise_reference_selection.hpp"

namespace rgsml::dsp::internal {
// NR1 v0.39: private actual native edit impact. Explicit study limits,
// not perceptual thresholds, stereo-width metrics or production policy.
struct NoiseImpactScale final {
    std::size_t length,hop;
    double peak,mean_square,first_difference;
    std::optional<double> mid,side;
};
struct NoiseImpactChannel final {
    dehum_impact_exact_detail::Units peak{};
    NoiseScoreMagnitude square_sum{};
    std::optional<NoiseScoreMagnitude> difference_sum;
    bool peak_pass{},mean_pass{},difference_pass{};
};
struct NoiseImpactStereo final {
    // Numerators of squared M/S edit in units 2^-2148 / 4.
    NoiseScoreMagnitude mid_sum{},side_sum{};
    bool mid_pass{},side_pass{};
};
struct NoiseImpactWindow final {
    std::size_t scale,begin,end,difference_count;
    std::vector<NoiseImpactChannel> channels;
    std::optional<NoiseImpactStereo> stereo;
};
struct NoiseImpactResult final {
    dehum_impact_exact_detail::Units global_peak{};
    bool global_pass{},all_pass{};
    std::vector<NoiseImpactWindow> windows;
};
namespace noise_impact_detail {
namespace impact=dehum_impact_exact_detail;
using Signed=DeclipEvidenceUnits;
inline std::optional<Signed> edit(double x,double y)noexcept{
    return declip_evidence_detail::sum(y,-x);
}
inline std::optional<Signed> combine(const Signed& a,const Signed& b,bool subtract)noexcept{
    return declip_context_detail::add(a,subtract?declip_context_detail::negate(b):b);
}
inline bool square_add(impact::Energy& a,const Signed& d)noexcept{
    const auto u=noise_transfer_detail::split(d);
    return impact::add_product(a,u,u);
}
inline bool ms_pass(const impact::Energy& sum,double limit,std::size_t count,bool stereo=false)noexcept{
    const auto b=impact::mean_square_bound(limit,count);
    if(!b)return false;
    if(!stereo)return impact::compare(sum,*b)<=0;
    impact::Energy scaled{};
    return impact::add_product(scaled,*b,std::array<std::uint32_t,1>{4})&&impact::compare(sum,scaled)<=0;
}
}
[[nodiscard]] inline std::optional<NoiseImpactResult> noise_nr1_reference(
    std::span<const std::span<const double>> x,std::span<const std::span<const double>> y,
    std::span<const NoiseImpactScale> scales,double global_limit,std::size_t window_cap,
    const std::atomic<bool>* cancellation=nullptr){
    using namespace noise_impact_detail;
    using noise_bank_detail::stopped;
    using noise_transfer_detail::finite_nonnegative;
    if(stopped(cancellation)||(x.size()!=1&&x.size()!=2)||y.size()!=x.size()||
       x.front().empty()||scales.empty()||!window_cap||!finite_nonnegative(global_limit))return {};
    const auto n=x.front().size(),channels=x.size();
    for(std::size_t ch=0;ch<channels;++ch)
        if(x[ch].size()!=n||y[ch].size()!=n)return {};
    std::size_t count=0;
    for(std::size_t j=0;j<scales.size();++j){
        const auto& s=scales[j];
        if(stopped(cancellation)||!s.hop||s.hop>s.length||
           (j&&!(std::tie(scales[j-1].length,scales[j-1].hop)<std::tie(s.length,s.hop)))||
           !finite_nonnegative(s.peak)||!finite_nonnegative(s.mean_square)||
           !finite_nonnegative(s.first_difference)||
           (channels==2?(!s.mid||!s.side):bool(s.mid||s.side))||
           (s.mid&&!finite_nonnegative(*s.mid))||(s.side&&!finite_nonnegative(*s.side)))return {};
        const auto c=1+(n-1)/s.hop;
        if(c>window_cap-count)return {};
        count+=c;
    }
    const auto global=impact::delta(0.,global_limit);
    if(!global)return {};
    try{
        NoiseImpactResult out;
        out.windows.reserve(count);
        for(std::size_t ch=0;ch<channels;++ch)for(std::size_t i=0;i<n;++i){
            if(stopped(cancellation))return {};
            const auto d=edit(x[ch][i],y[ch][i]);
            if(!d)return {};
            const auto mag=noise_transfer_detail::split(*d);
            if(impact::compare(mag,out.global_peak)>0)out.global_peak=mag;
        }
        out.global_pass=impact::compare(out.global_peak,*global)<=0;
        out.all_pass=out.global_pass;
        for(std::size_t j=0;j<scales.size();++j){
            const auto& s=scales[j];
            const auto peak=impact::delta(0.,s.peak);
            if(!peak)return {};
            for(std::size_t begin=0;;){
                if(stopped(cancellation))return {};
                const auto end=begin+std::min(s.length,n-begin);
                const auto differences=end-std::max(begin,std::size_t{1});
                NoiseImpactWindow row{j,begin,end,differences,{},{}};
                row.channels.reserve(channels);
                for(std::size_t ch=0;ch<channels;++ch){
                    NoiseImpactChannel c;
                    if(differences)c.difference_sum.emplace();
                    for(std::size_t i=begin;i<end;++i){
                        if(stopped(cancellation))return {};
                        const auto d=edit(x[ch][i],y[ch][i]);
                        if(!d||!square_add(c.square_sum,*d))return {};
                        const auto mag=noise_transfer_detail::split(*d);
                        if(impact::compare(mag,c.peak)>0)c.peak=mag;
                        if(i){
                            const auto prev=edit(x[ch][i-1],y[ch][i-1]);
                            if(!prev)return {};
                            const auto diff=combine(*d,*prev,true);
                            if(!diff||!square_add(*c.difference_sum,*diff))return {};
                        }
                    }
                    c.peak_pass=impact::compare(c.peak,*peak)<=0;
                    c.mean_pass=ms_pass(c.square_sum,s.mean_square,end-begin);
                    c.difference_pass=!differences||ms_pass(*c.difference_sum,s.first_difference,differences);
                    out.all_pass=out.all_pass&&c.peak_pass&&c.mean_pass&&c.difference_pass;
                    row.channels.push_back(std::move(c));
                }
                if(channels==2){
                    NoiseImpactStereo st;
                    for(std::size_t i=begin;i<end;++i){
                        if(stopped(cancellation))return {};
                        const auto l=edit(x[0][i],y[0][i]),r=edit(x[1][i],y[1][i]);
                        if(!l||!r)return {};
                        const auto mid=combine(*l,*r,false),side=combine(*l,*r,true);
                        if(!mid||!side||!square_add(st.mid_sum,*mid)||!square_add(st.side_sum,*side))return {};
                    }
                    st.mid_pass=ms_pass(st.mid_sum,*s.mid,end-begin,true);
                    st.side_pass=ms_pass(st.side_sum,*s.side,end-begin,true);
                    out.all_pass=out.all_pass&&st.mid_pass&&st.side_pass;
                    row.stereo=std::move(st);
                }
                out.windows.push_back(std::move(row));
                if(s.hop>=n-begin)break;
                begin+=s.hop;
            }
        }
        if(stopped(cancellation)||out.windows.size()!=count)return {};
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
