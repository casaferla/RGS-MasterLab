#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>

namespace rgsml::app::internal {
// Descriptive measurements, not inferred clipping or impulse events.
// Constant storage, native sample coordinates, first occurrence on ties.
struct RpRawShapeChannel final {
    std::size_t frames{},peak_frame{},peak_run_begin{},peak_run_length{};
    double peak_fs{};
    std::size_t zero_frames{},zero_run_begin{},zero_run_length{};
    std::optional<double> max_normalized_curvature{};
    std::size_t curvature_frame{};
};
[[nodiscard]] inline std::optional<RpRawShapeChannel> observe_raw_shape_channel(
    std::span<const double> pcm,const std::atomic<bool>* cancellation=nullptr) noexcept {
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(pcm.empty()||stopped())return {};
    RpRawShapeChannel out{};
    out.frames=pcm.size();
    std::size_t run_begin=0,run_length=0;
    double prior=0.;
    for(std::size_t i=0;i<pcm.size();++i){
        if((i%4096U)==0U&&stopped())return {};
        const auto v=pcm[i];
        if(!std::isfinite(v))return {};
        const auto magnitude=std::abs(v);
        if(i&&v==prior)++run_length;
        else{run_begin=i;run_length=1;}
        if(magnitude>out.peak_fs){
            out.peak_fs=magnitude;out.peak_frame=i;
            out.peak_run_begin=i;out.peak_run_length=1;
        }
        // Silence is not a rail. Exact equal, signed nonzero runs only.
        if(magnitude>0.&&magnitude==out.peak_fs&&run_length>out.peak_run_length){
            out.peak_run_begin=run_begin;out.peak_run_length=run_length;
        }
        if(v==0.){
            ++out.zero_frames;
            if(run_length>out.zero_run_length){
                out.zero_run_begin=run_begin;out.zero_run_length=run_length;
            }
        }
        prior=v;
    }
    // Normalize by the already validated channel peak before subtracting.
    // Avoid overflow at extreme finite FS values. No detector threshold.
    if(pcm.size()>=3U){
        out.max_normalized_curvature=0.;
        out.curvature_frame=1U;
        if(out.peak_fs>0.){
            for(std::size_t i=1;i<pcm.size()-1U;++i){
                if((i%4096U)==0U&&stopped())return {};
                const auto a=pcm[i-1U]/out.peak_fs;
                const auto b=pcm[i]/out.peak_fs;
                const auto c=pcm[i+1U]/out.peak_fs;
                const auto curvature=std::abs((b-a)-(c-b));
                if(curvature>*out.max_normalized_curvature){
                    out.max_normalized_curvature=curvature;out.curvature_frame=i;
                }
            }
        }
    }
    if(stopped())return {};
    return out;
}
}
