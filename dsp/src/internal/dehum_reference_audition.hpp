#pragma once
#include "dehum_reference_impact.hpp"
#include <bit>

namespace rgsml::dsp::internal {
// AP2 private projection of an actual full-tap pair. Unscaled PCM
// crops are preserved bitwise, gain is explicit metadata. The exact
// gain*x overload comparison is performed before issuing the pair.
// No playback, consent, render, independent gain or owner authority.
namespace dehum_audition_detail {
// Private study projection: round the exact common-gain product once
// to binary64, independently of ambient FP rounding/FTZ. No transport.
[[nodiscard]] inline std::optional<double> project_sample(double sample,double gain) noexcept {
    using namespace dehum_impact_exact_detail;
    if(!std::isfinite(sample)||!std::isfinite(gain)||gain<=0.||gain>1.)return {};
    const auto a=delta(0.,sample),b=delta(0.,gain);
    Energy p{},unity{};
    unity[2148/32]=std::uint32_t{1}<<(2148%32);
    if(!a||!b||!add_product(p,*a,*b)||compare(p,unity)>0)return {};
    const auto sign=std::bit_cast<std::uint64_t>(sample)&(std::uint64_t{1}<<63);
    const auto bit=[&p](std::size_t i) noexcept {
        return ((p[i/32]>>(i%32))&std::uint32_t{1})!=0;
    };
    std::size_t high=2149;
    while(high!=0&&!bit(high-1))--high;
    if(high==0)return std::bit_cast<double>(sign);
    --high;
    const bool normal=high>=1126;
    const auto shift=normal?high-52:std::size_t{1074};
    std::uint64_t sig=0;
    if(high>=shift)
        for(std::size_t i=high+1;i>shift;--i)
            sig=(sig<<1)|static_cast<std::uint64_t>(bit(i-1));
    bool sticky=false;
    for(std::size_t i=0;i<shift-1&&!sticky;++i)sticky=bit(i);
    if(bit(shift-1)&&(sticky||(sig&1U)!=0))++sig;
    if(!normal)return std::bit_cast<double>(sign|sig);
    auto exponent=static_cast<std::uint64_t>(high-1125);
    if(sig==(std::uint64_t{1}<<53)){sig>>=1;++exponent;}
    const auto fraction=sig&((std::uint64_t{1}<<52)-1);
    return std::bit_cast<double>(sign|(exponent<<52)|fraction);
}
}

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

 // Monitoring-only PCM; never a candidate for materialization. Explicit
 // projection cap counts both arms and all channels, separate from the
 // full-tap validation cap. Neither cap represents a host memory lease.
struct DehumReferenceMonitoringPair final {
    std::size_t begin,end;
    std::uint64_t native_rate;
    double common_gain;
    std::vector<std::vector<double>> a,b;
};
[[nodiscard]] inline std::optional<DehumReferenceMonitoringPair>
dehum_reference_monitoring_pair(
    std::span<const std::span<const double>> x,
    std::span<const std::span<const double>> y,std::uint64_t fs,
    std::size_t scope_begin,std::size_t scope_end,
    std::size_t left_context,std::size_t right_context,
    double common_gain,bool private_review_authorized,
    std::size_t sample_cap,std::size_t projection_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||projection_cap==0||(x.size()!=1&&x.size()!=2)||
       x.front().empty()||scope_begin>=scope_end||scope_end>x.front().size())return {};
    const auto n=x.front().size();
    const auto begin=left_context>scope_begin?std::size_t{0}:scope_begin-left_context;
    const auto end=right_context>n-scope_end?n:scope_end+right_context;
    if(end-begin>projection_cap/(2*x.size()))return {};
    auto crop=dehum_reference_audition(x,y,fs,scope_begin,scope_end,left_context,
        right_context,common_gain,private_review_authorized,sample_cap,cancellation);
    if(!crop)return {};
    // The crop already owns a separate copy. Scale only that copy, not
    // either immutable input, and withhold the entire result on failure.
    for(auto* arm:{&crop->a,&crop->b})
        for(auto& channel:*arm)
            for(auto& sample:channel){
                if(stopped())return {};
                const auto projected=dehum_audition_detail::project_sample(sample,common_gain);
                if(!projected)return {};
                sample=*projected;
            }
    if(stopped())return {};
    return DehumReferenceMonitoringPair{crop->begin,crop->end,crop->native_rate,
        crop->common_gain,std::move(crop->a),std::move(crop->b)};
}
}
