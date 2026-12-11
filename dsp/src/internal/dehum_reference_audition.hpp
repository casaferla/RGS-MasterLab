#pragma once
#include "dehum_reference_impact.hpp"

namespace rgsml::dsp::internal {
// AP2 private projection of an actual full-tap pair. Unscaled PCM
// crops are preserved bitwise, gain is explicit metadata. The exact
// gain*x overload comparison is performed before issuing the pair.
// No playback, consent, render, independent gain or owner authority.
struct DehumReferenceAudition final {
    std::size_t begin,end;
    std::uint64_t native_rate;
    double common_gain;
    std::vector<std::vector<double>> a,b;
};
[[nodiscard]] inline std::optional<DehumReferenceAudition>
dehum_reference_audition(
    std::span<const std::span<const double>> x,
    std::span<const std::span<const double>> y,std::uint64_t fs,
    std::size_t scope_begin,std::size_t scope_end,
    std::size_t left_context,std::size_t right_context,
    double common_gain,bool private_review_authorized,
    std::size_t sample_cap,const std::atomic<bool>* cancellation=nullptr)
{
    using namespace dehum_impact_exact_detail;
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    switch(fs){case 44100:case 48000:case 88200:case 96000:case 176400:case 192000:break;
        default:return {};}
    if(stopped()||!private_review_authorized||(x.size()!=1&&x.size()!=2)||
       y.size()!=x.size()||x.front().empty()||scope_begin>=scope_end||
       scope_end>x.front().size()||!std::isfinite(common_gain)||
       common_gain<=0.||common_gain>1.||sample_cap==0)return {};
    const auto n=x.front().size(),channels=x.size();
    // Bound the complete pair validation, not just the visible context.
    if(n>sample_cap/(2*channels))return {};
    for(std::size_t c=0;c<channels;++c)
        if(x[c].size()!=n||y[c].size()!=n)return {};
    const auto begin=left_context>scope_begin?std::size_t{0}:scope_begin-left_context;
    const auto end=right_context>n-scope_end?n:scope_end+right_context;
    const auto gain=delta(0.,common_gain);
    if(!gain)return {};
    Energy unity{};
    // 1.0 expressed in product units of 2^-2148.
    unity[2148/32]=std::uint32_t{1}<<(2148%32);
    for(std::size_t c=0;c<channels;++c)
        for(std::size_t i=0;i<n;++i){
            if(stopped()||!std::isfinite(x[c][i])||!std::isfinite(y[c][i]))return {};
            if(i<begin||i>=end)continue;
            for(double sample:{x[c][i],y[c][i]}){
                const auto u=delta(0.,sample);
                Energy product{};
                if(!u||!add_product(product,*u,*gain)||compare(product,unity)>0)return {};
            }
        }
    try{
        DehumReferenceAudition out{begin,end,fs,common_gain,{},{}};
        out.a.reserve(channels);out.b.reserve(channels);
        for(std::size_t c=0;c<channels;++c){
            if(stopped())return {};
            const auto aa=x[c].subspan(begin,end-begin),bb=y[c].subspan(begin,end-begin);
            out.a.emplace_back(aa.begin(),aa.end());
            out.b.emplace_back(bb.begin(),bb.end());
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}
}
