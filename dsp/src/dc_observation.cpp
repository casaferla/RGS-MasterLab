#include <rgsml/dsp/dc_observation.hpp>
#include <rgsml/core/error.hpp>

#include <algorithm>
#include <cmath>

namespace rgsml::dsp {

core::Result<DcMeanObservation> observe_dc_mean(
    audio::AudioBufferView source, core::FrameRange expected,
    core::FrameRange support) {
    return observe_dc_mean_cancellable(source,expected,support,nullptr);
}
core::Result<DcMeanObservation> observe_dc_mean_cancellable(
    audio::AudioBufferView source,core::FrameRange expected,core::FrameRange support,
    const std::atomic<bool>* cancellation) {
    using Result=core::Result<DcMeanObservation>;
    const auto fail=[](core::ErrorCode code,const char* message){
        return Result::failure(core::Error{code,message});
    };
    const auto cancelled=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto cancel=[&]{return fail(core::ErrorCode::InvalidState,"DC_OBSERVATION_CANCELLED");};
    if(cancelled())return cancel();
    if(source.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       expected.begin().value()!=0||source.absolute_range()!=expected||
       support.begin()<expected.begin()||support.end()>expected.end()||
       support.end()<=support.begin())
        return fail(core::ErrorCode::InvalidArgument,"DC observation requires a complete native source and nonempty contained support");
    const auto length=support.length();
    if(!length)return Result::failure(*length.error());
    const auto count=static_cast<std::size_t>(length.value()->value());
    const auto offset=static_cast<std::size_t>(support.begin().value());
    const auto channels=source.format().channel_count();
    std::array<double,2> scale{};
    // Full-source validation precedes any observation. Collect only support
    // magnitudes, keeping out-of-support values out of the measured mean.
    for(std::size_t c=0;c<channels;++c){
        const auto plane=source.channel(c);
        if(!plane)return Result::failure(*plane.error());
        for(std::size_t i=0;i<plane.value()->size();++i){
            if((i%4096U)==0U&&cancelled())return cancel();
            const auto v=(*plane.value())[i];
            if(!std::isfinite(v))
                return fail(core::ErrorCode::InvalidAudioSample,"Nonfinite PCM anywhere in source");
            if(i>=offset&&i-offset<count)scale[c]=std::max(scale[c],std::abs(v));
        }
    }
    DcMeanObservation result{source.format(),expected,support,*length.value(),{}};
    for(std::size_t c=0;c<channels;++c){
        if(scale[c]==0.0){result.means_fs[c]=0.0;continue;}
        const auto samples=source.channel(c).value()->subspan(offset,count);
        // Scaled Neumaier summation. |normalized sample| <= 1, so even
        // extreme finite PCM does not overflow a naive unscaled sum.
        double sum=0.0, compensation=0.0;
        for(std::size_t i=0;i<samples.size();++i){
            if((i%4096U)==0U&&cancelled())return cancel();
            const auto normalized=samples[i]/scale[c];
            const auto next=sum+normalized;
            compensation+=std::abs(sum)>=std::abs(normalized)?
                (sum-next)+normalized:(normalized-next)+sum;
            sum=next;
        }
        // Mathematical normalized mean lies in [-1,1]. Bound rounding
        // overshoot before rescaling, not the reported physical FS value.
        const auto ratio=std::clamp((sum+compensation)/static_cast<double>(count),-1.0,1.0);
        const auto mean=ratio*scale[c];
        if(!std::isfinite(mean))
            return fail(core::ErrorCode::InvalidAudioSample,"Nonfinite derived DC observation");
        result.means_fs[c]=mean==0.0?0.0:mean;
    }
    if(cancelled())return cancel();
    return Result::success(result);
}

namespace {
bool valid_raw_request(const RawDcObservationRequest& r) noexcept {
    if(!r.resource.permissions().can_read()||r.owner_epoch==0||
       r.source_generation==0||r.request_revision==0||
       r.source_range.begin().value()!=0||
       r.analysis_range.begin()<r.source_range.begin()||
       r.analysis_range.end()>r.source_range.end()||
       r.analysis_range.end()<=r.analysis_range.begin())
        return false;
    switch(r.scope_origin){
    case DcAnalysisScopeOrigin::full_source:
        return r.analysis_range==r.source_range;
    case DcAnalysisScopeOrigin::explicit_selection:
        return true;
    }
    return false;
}
}

bool RawDcObservation::matches_current_request(
    const RawDcObservationRequest& current) const noexcept {
    return valid_raw_request(current)&&
        request_.resource.same_resource_identity(current.resource)&&
        request_.owner_epoch==current.owner_epoch&&
        request_.source_generation==current.source_generation&&
        request_.request_revision==current.request_revision&&
        request_.native_format==current.native_format&&
        request_.source_range==current.source_range&&
        request_.analysis_range==current.analysis_range&&
        request_.scope_origin==current.scope_origin;
}

core::Result<RawDcObservation> observe_raw_dc_mean(
    audio::AudioBufferView complete_raw,const RawDcObservationRequest& request) {
    return observe_raw_dc_mean_cancellable(complete_raw,request,nullptr);
}
core::Result<RawDcObservation> observe_raw_dc_mean_cancellable(
    audio::AudioBufferView complete_raw,const RawDcObservationRequest& request,
    const std::atomic<bool>* cancellation) {
    using R=core::Result<RawDcObservation>;
    if(!valid_raw_request(request)||complete_raw.format()!=request.native_format)
        return R::failure(core::Error{core::ErrorCode::InvalidArgument,
            "RAW DC observation provenance or format mismatch"});
    auto measured=observe_dc_mean_cancellable(complete_raw,request.source_range,request.analysis_range,cancellation);
    if(!measured)return R::failure(*measured.error());
    return R::success(RawDcObservation{request,std::move(*measured.value())});
}

} // namespace rgsml::dsp
