#pragma once
#include "rp_raw_shape_hypotheses.hpp"
#include <algorithm>
#include <array>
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
    RpEqualRunShortlist equal_runs{};
    RpCurvatureShortlist curvature_peaks{};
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
        else{
            if(i)observe_equal_run(out.equal_runs,run_begin,run_length,prior);
            run_begin=i;run_length=1;
        }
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
    observe_equal_run(out.equal_runs,run_begin,run_length,prior);
    // Normalize by the already validated channel peak before subtracting.
    // Avoid overflow at extreme finite FS values. No detector threshold.
    if(pcm.size()>=3U){
        out.max_normalized_curvature=0.;
        out.curvature_frame=1U;
        if(out.peak_fs>0.){
            RpCurvaturePeaks peaks;
            for(std::size_t i=1;i<pcm.size()-1U;++i){
                if((i%4096U)==0U&&stopped())return {};
                const auto a=pcm[i-1U]/out.peak_fs;
                const auto b=pcm[i]/out.peak_fs;
                const auto c=pcm[i+1U]/out.peak_fs;
                const auto curvature=std::abs((b-a)-(c-b));
                peaks.push(i,curvature);
                if(curvature>*out.max_normalized_curvature){
                    out.max_normalized_curvature=curvature;out.curvature_frame=i;
                }
            }
            out.curvature_peaks=peaks.finish();
        }
    }
    if(stopped())return {};
    return out;
}
struct RpRawShapeObservation final {
    std::size_t channels{},frames{};
    std::array<RpRawShapeChannel,2> channel{};
};
template<class View>
[[nodiscard]] inline std::optional<RpRawShapeObservation> observe_raw_shape(
    const View& view,const std::atomic<bool>* cancellation=nullptr) noexcept {
    const auto n=view.frame_count().value();
    const auto channels=view.format().channel_count();
    if(n<=0||channels<1||channels>2||view.absolute_range().begin().value()!=0)return {};
    RpRawShapeObservation out{};
    out.channels=channels;out.frames=static_cast<std::size_t>(n);
    for(std::size_t ch=0;ch<channels;++ch){
        const auto plane=view.channel(ch);
        if(!plane||plane.value()->size()!=out.frames)return {};
        const auto measured=observe_raw_shape_channel(*plane.value(),cancellation);
        if(!measured)return {};
        out.channel[ch]=*measured;
    }
    if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
    return out;
}
}
