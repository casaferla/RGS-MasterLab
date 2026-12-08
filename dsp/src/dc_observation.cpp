#include <rgsml/dsp/dc_observation.hpp>
#include <rgsml/core/error.hpp>

#include <algorithm>
#include <cmath>

namespace rgsml::dsp {

core::Result<DcMeanObservation> observe_dc_mean(
    audio::AudioBufferView source, core::FrameRange expected,
    core::FrameRange support) {
    using Result=core::Result<DcMeanObservation>;
    const auto fail=[](core::ErrorCode code,const char* message){
        return Result::failure(core::Error{code,message});
    };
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
        for(const auto v:samples){
            const auto normalized=v/scale[c];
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
    return Result::success(result);
}

} // namespace rgsml::dsp
