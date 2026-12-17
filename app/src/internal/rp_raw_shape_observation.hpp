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
    if(stopped())return {};
    return out;
}
}
