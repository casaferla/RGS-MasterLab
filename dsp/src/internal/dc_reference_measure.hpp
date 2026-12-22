#pragma once
#include "dc_reference_exact_sum.hpp"
#include <atomic>
#include <cmath>
#include <span>
#include <tuple>
#include <vector>

namespace rgsml::dsp::internal {
// DM1 private descriptive measurement, not an O1 replacement or a
// provider of correction parameters. Supports are explicit, canonical
// lexicographic (channel,begin,end), distinct, half-open; overlap allowed.
struct DcReferenceSupport final {
    std::size_t channel,begin,end;
    bool operator==(const DcReferenceSupport&) const = default;
};
struct DcReferenceMeasurement final {
    DcReferenceSupport support;
    DcReferenceExactSum sum;
    double rounded_mean;
};
struct DcReferenceMeasureResult final {
    std::uint64_t contributions;
    std::vector<DcReferenceMeasurement> observations;
};
[[nodiscard]] inline std::optional<DcReferenceMeasureResult>
dc_reference_measure(std::span<const std::span<const double>> source,
    std::uint64_t fs,std::span<const DcReferenceSupport> supports,
    std::size_t support_cap,std::uint64_t contribution_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    switch(fs){case 44100:case 48000:case 88200:case 96000:case 176400:case 192000:break;
        default:return {};}
    if(stopped()||(source.size()!=1&&source.size()!=2)||source.front().empty()||
       support_cap==0||contribution_cap==0||supports.size()>support_cap)return {};
    const auto frames=source.front().size();
    for(const auto ch:source)if(ch.size()!=frames)return {};
    std::uint64_t total=0;
    for(std::size_t i=0;i<supports.size();++i){
        if(stopped())return {};
        const auto& s=supports[i];
        if(s.channel>=source.size()||s.begin>=s.end||s.end>frames)return {};
        if(i!=0){
            const auto& p=supports[i-1];
            if(!(std::tie(p.channel,p.begin,p.end)<std::tie(s.channel,s.begin,s.end)))return {};
        }
        const auto n=s.end-s.begin;
        if(n>contribution_cap-total)return {};
        total+=static_cast<std::uint64_t>(n);
    }
    // Even an empty observation set requires a finite complete native tap.
    for(const auto ch:source)
        for(const auto x:ch)if(stopped()||!std::isfinite(x))return {};
    try{
        DcReferenceMeasureResult out{total,{}};
        out.observations.reserve(supports.size());
        for(const auto& support:supports){
            DcReferenceExactSum sum;
            const auto ch=source[support.channel];
            const auto n=static_cast<std::uint64_t>(support.end-support.begin);
            for(auto i=support.begin;i<support.end;++i)
                if(stopped()||!sum.add(ch[i],n))return {};
            const auto mean=sum.mean_binary64();
            if(!mean||sum.count()!=n)return {};
            out.observations.push_back({support,sum,*mean});
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}
}
