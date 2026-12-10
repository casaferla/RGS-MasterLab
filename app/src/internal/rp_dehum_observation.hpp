#pragma once
#include <rgsml/audio/audio_buffer_view.hpp>
#include <rgsml/core/error.hpp>
#include "offline_batch_executor.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numbers>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::app::internal {
// H1 nonpublishing measurement primitive, not a calibrated detector.
// Exact caller-specified frequencies; periodic Hann projection as in
// the spectral observation family of L4-B, without peak interpolation,
// comb, floor, persistence, threshold, causal inference or filter choice.
// No default frequency list or minimum duration. 1/T is reported;
// it is not a detection confidence or an operational support rule.
struct RpDehumLineObservation final {
    double frequency_hz;
    double hann_projection_fs;
    bool operator==(const RpDehumLineObservation&)const=default;
};
struct RpDehumChannelObservation final {
    std::vector<RpDehumLineObservation> lines;
    bool operator==(const RpDehumChannelObservation&)const=default;
};
struct RpDehumObservation final {
    audio::AudioFormat format;
    core::FrameRange source_range,support;
    double inverse_support_seconds_hz;
    std::array<std::optional<RpDehumChannelObservation>,2> channels;
};
[[nodiscard]] inline core::Result<RpDehumObservation> observe_dehum_lines(
    audio::AudioBufferView input,core::FrameRange extent,core::FrameRange support,
    std::span<const double> frequencies,offline::OfflineBatchExecutor* executor=nullptr,
    const offline::BatchControls& controls={},offline::BatchReceipt* receipt=nullptr)
{
    using R=core::Result<RpDehumObservation>;
    const auto fail=[](const char* reason){return R::failure(core::Error{
        core::ErrorCode::InvalidArgument,reason});};
    if(receipt)*receipt={};
    const auto fs=static_cast<double>(input.format().sample_rate().value());
    const auto channels=input.format().channel_count();
    if(input.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       extent.begin().value()!=0||extent!=input.absolute_range()||
       support.begin()<extent.begin()||support.end()>extent.end()||
       support.end().value()-support.begin().value()<2||
       (channels!=1&&channels!=2)||frequencies.empty()||controls.cancelled())
        return fail("RP_DEHUM_OBSERVATION_GEOMETRY_OR_CANCELLED");
    for(double f:frequencies)
        if(!std::isfinite(f)||f<=0.0||f>=fs/2.0)
            return fail("RP_DEHUM_OBSERVATION_INVALID_PROBE");
    const auto offset=static_cast<std::size_t>(support.begin().value());
    const auto n=static_cast<std::size_t>(support.end().value()-support.begin().value());
    std::array<double,2> scale{};
    // Full native input finite preflight, including other channel and
    // out-of-support samples, before any spectral result is returned.
    for(std::size_t c=0;c<channels;++c){
        const auto plane=input.channel(c);
        if(!plane)return R::failure(*plane.error());
        for(std::size_t i=0;i<plane.value()->size();++i){
            if(i%4096U==0U&&controls.cancelled())return fail("RP_DEHUM_OBSERVATION_CANCELLED");
            const auto v=(*plane.value())[i];
            if(!std::isfinite(v))return fail("RP_DEHUM_OBSERVATION_NONFINITE_PCM");
            if(i>=offset&&i-offset<n)scale[c]=std::max(scale[c],std::abs(v));
        }
    }
    const auto measure=[&](std::size_t c)->RpDehumChannelObservation{
        const auto x=input.channel(c).value()->subspan(offset,n);
        RpDehumChannelObservation result;
        result.lines.reserve(frequencies.size());
        for(double f:frequencies){
            controls.require_not_cancelled();
            double re=0.0,im=0.0,wSum=0.0;
            const double step=2.0*std::numbers::pi*f/fs;
            for(std::size_t i=0;i<n;++i){
                if(i%4096U==0U)controls.require_not_cancelled();
                const auto t=static_cast<double>(i);
                const double w=0.5-0.5*std::cos(2.0*std::numbers::pi*t/static_cast<double>(n));
                const double weighted=scale[c]>0.0?w*(x[i]/scale[c]):0.0;
                re+=weighted*std::cos(step*t);
                im+=weighted*std::sin(step*t);
                wSum+=w;
            }
            const double amplitude=(2.0*std::hypot(re,im)/wSum)*scale[c];
            if(!std::isfinite(amplitude))throw std::runtime_error("RP_DEHUM_OBSERVATION_NONFINITE_RESULT");
            result.lines.push_back({f,amplitude});
        }
        controls.require_not_cancelled();
        return result;
    };
    try{
        RpDehumObservation result{input.format(),extent,support,fs/static_cast<double>(n),{}};
        if(executor){
            // Canonical channel order, no repartition or reassociation of
            // any individual reduction. Caller admits scratch and lanes.
            std::vector<std::function<RpDehumChannelObservation()>> jobs;
            for(std::size_t c=0;c<channels;++c)jobs.emplace_back([&,c]{return measure(c);});
            auto values=executor->execute_with_controls(jobs,controls,receipt);
            for(std::size_t c=0;c<channels;++c)result.channels[c]=std::move(values[c]);
        }else for(std::size_t c=0;c<channels;++c)result.channels[c]=measure(c);
        if(controls.cancelled())return fail("RP_DEHUM_OBSERVATION_CANCELLED");
        return R::success(std::move(result));
    }catch(...){return fail("RP_DEHUM_OBSERVATION_FAILED_OR_CANCELLED");}
}
} // namespace rgsml::app::internal
