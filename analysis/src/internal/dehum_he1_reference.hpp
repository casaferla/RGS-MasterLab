#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <vector>
#include <utility>

namespace rgsml::analysis::internal {
// HE1 private exact-requested-frequency Hann projection. Mathematical
// loop recovered from historic blob 54ddfdcb95b03dcc34487d989069e873f4d95a43,
// not the H1 FFT-bin PSD observation. No public activation or new executor.
// Scalar nominal binary64 reference, not a certified numerical enclosure.
[[nodiscard]] inline std::optional<std::vector<double>> dehum_he1_projection(
    std::span<const double> source,std::size_t begin,std::size_t end,
    std::uint64_t fs,std::span<const double> frequencies,std::size_t term_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    switch(fs){
        case 44100:case 48000:case 88200:case 96000:case 176400:case 192000:break;
        default:return {};
    }
    if(stopped()||begin>=end||end>source.size()||end-begin<2||frequencies.size()<3||
       term_cap==0||frequencies.size()>term_cap/(end-begin))return {};
    const auto rate=static_cast<double>(fs);
    for(std::size_t i=0;i<frequencies.size();++i)
        if(stopped()||!std::isfinite(frequencies[i])||frequencies[i]<=0.||
           frequencies[i]>=rate/2.||(i!=0&&frequencies[i]<=frequencies[i-1]))return {};
    double scale=0.;
    for(std::size_t i=0;i<source.size();++i){
        if(stopped()||!std::isfinite(source[i]))return {};
        if(i>=begin&&i<end)scale=std::max(scale,std::abs(source[i]));
    }
    try{
        std::vector<double> out;out.reserve(frequencies.size());
        const auto n=end-begin;
        const double length=static_cast<double>(n);
        for(double f:frequencies){
            if(stopped())return {};
            if(scale==0.){out.push_back(0.);continue;}
            double re=0.,im=0.,wsum=0.;
            const double step=2.*std::numbers::pi*f/rate;
            for(std::size_t i=0;i<n;++i){
                if(stopped())return {};
                const auto j=static_cast<double>(i);
                const double w=.5-.5*std::cos(2.*std::numbers::pi*j/length);
                const double weighted=w*(source[begin+i]/scale);
                re+=weighted*std::cos(step*j);
                im+=weighted*std::sin(step*j);
                wsum+=w;
            }
            if(!std::isfinite(re)||!std::isfinite(im)||!std::isfinite(wsum)||wsum<=0.)return {};
            const double amplitude=(2.*std::hypot(re,im)/wsum)*scale;
            if(!std::isfinite(amplitude))return {};
            out.push_back(amplitude);
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}

// HE1 explicit ordered supports, no pooling or automatic selection.
// A single aggregate term budget covers every support/channel/probe.
// Geometry/finite preflight covers the entire supplied native tap.
// Serial private reference; host leases and actual worker dispatch external.
struct DehumHE1Support final {
    std::size_t begin,end;
};
struct DehumHE1Series final {
    std::size_t support_ordinal,channel;
    std::vector<double> amplitudes;
};
struct DehumHE1Scan final {
    std::size_t terms;
    std::vector<DehumHE1Series> series;
};
[[nodiscard]] inline std::optional<DehumHE1Scan> dehum_he1_scan(
    std::span<const std::span<const double>> input,std::span<const DehumHE1Support> supports,
    std::uint64_t fs,std::span<const double> frequencies,std::size_t term_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    switch(fs){
        case 44100:case 48000:case 88200:case 96000:case 176400:case 192000:break;
        default:return {};
    }
    if(stopped()||(input.size()!=1&&input.size()!=2)||supports.empty()||
       frequencies.size()<3||term_cap==0||input.front().size()<2)return {};
    const auto rate=static_cast<double>(fs);
    for(std::size_t i=0;i<frequencies.size();++i)
        if(stopped()||!std::isfinite(frequencies[i])||frequencies[i]<=0.||
           frequencies[i]>=rate/2.||(i!=0&&frequencies[i]<=frequencies[i-1]))return {};
    const auto frames=input.front().size();
    for(const auto channel:input)if(channel.size()!=frames)return {};
    if(frequencies.size()>term_cap/input.size())return {};
    const auto per_frame=input.size()*frequencies.size();
    std::size_t terms=0;
    for(std::size_t i=0;i<supports.size();++i){
        if(stopped())return {};
        const auto support=supports[i];
        if(support.begin>=support.end||support.end>frames||support.end-support.begin<2)return {};
        for(std::size_t j=0;j<i;++j){
            if(stopped())return {};
            if(support.begin==supports[j].begin&&support.end==supports[j].end)return {};
        }
        const auto length=support.end-support.begin;
        if(length>(term_cap-terms)/per_frame)return {};
        terms+=length*per_frame;
    }
    for(const auto channel:input)
        for(const auto sample:channel)if(stopped()||!std::isfinite(sample))return {};
    try{
        DehumHE1Scan out{terms,{}};
        // At least two terms per probe/channel/support were charged above.
        out.series.reserve(supports.size()*input.size());
        for(std::size_t s=0;s<supports.size();++s)
            for(std::size_t c=0;c<input.size();++c){
                if(stopped())return {};
                const auto support=supports[s];
                auto projected=dehum_he1_projection(input[c],support.begin,support.end,
                    fs,frequencies,(support.end-support.begin)*frequencies.size(),cancellation);
                if(!projected)return {};
                out.series.push_back({s,c,std::move(*projected)});
            }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}
}
