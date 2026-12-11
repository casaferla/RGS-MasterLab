#pragma once
#include <atomic>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp::internal {
// AP1 private native full-tap impact window geometry. Explicit study
// limits only, not production thresholds or a safety PASS. Windows are
// scale-major, native origin; channels are evaluated separately later.
struct DehumReferenceImpactScale final {
    std::size_t length,hop;
    double peak_limit,mean_square_limit;
};
struct DehumReferenceImpactWindow final {
    std::size_t scale,begin,end;
    bool operator==(const DehumReferenceImpactWindow&) const = default;
};
struct DehumReferenceImpactGeometry final {
    std::size_t frames;
    double global_peak_limit;
    std::vector<DehumReferenceImpactScale> scales;
    std::vector<DehumReferenceImpactWindow> windows;
};
[[nodiscard]] inline std::optional<DehumReferenceImpactGeometry>
dehum_reference_impact_geometry(std::size_t frames,
    std::span<const DehumReferenceImpactScale> scales,double global_peak_limit,
    std::size_t window_cap,const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||frames==0||scales.empty()||window_cap==0||
       !std::isfinite(global_peak_limit)||global_peak_limit<0.)return {};
    std::size_t total=0;
    for(const auto& scale:scales){
        if(stopped()||scale.hop==0||scale.hop>scale.length||
           !std::isfinite(scale.peak_limit)||scale.peak_limit<0.||
           !std::isfinite(scale.mean_square_limit)||scale.mean_square_limit<0.)return {};
        // ceil(N/H), checked without N+H-1 overflow.
        const auto count=1+(frames-1)/scale.hop;
        if(count>window_cap-total)return {};
        total+=count;
    }
    try{
        DehumReferenceImpactGeometry out{frames,global_peak_limit,
            std::vector<DehumReferenceImpactScale>(scales.begin(),scales.end()),{}};
        out.windows.reserve(total);
        for(std::size_t i=0;i<scales.size();++i){
            const auto& scale=scales[i];
            std::size_t start=0;
            while(true){
                if(stopped())return {};
                const auto remaining=frames-start;
                // Truncated native tail, not padded or omitted.
                const auto length=scale.length<remaining?scale.length:remaining;
                out.windows.push_back({i,start,start+length});
                if(scale.hop>=remaining)break;
                start+=scale.hop;
            }
        }
        if(stopped()||out.windows.size()!=total)return {};
        return out;
    }catch(...){return {};}
}
}
