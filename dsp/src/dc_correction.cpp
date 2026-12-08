#include <rgsml/dsp/dc_correction.hpp>
#include <rgsml/core/error.hpp>

#include <cmath>
#include <cstdint>

namespace rgsml::dsp {
namespace {
template<class A, class B>
bool overlaps(A a,B b) noexcept {
    if(a.empty()||b.empty())return false;
    const auto x=reinterpret_cast<std::uintptr_t>(a.data());
    const auto y=reinterpret_cast<std::uintptr_t>(b.data());
    return x<=y ? y-x<a.size_bytes() : x-y<b.size_bytes();
}
core::Status invalid(const char* message) {
    return core::Status::failure(core::Error{core::ErrorCode::InvalidArgument,message});
}
}

core::Result<DcCorrectionParameters> DcCorrectionParameters::create(
    audio::ChannelLayout layout,std::span<const double> stored_offsets) {
    using Result=core::Result<DcCorrectionParameters>;
    const std::size_t channels=layout==audio::ChannelLayout::MONO_C?1U:
        layout==audio::ChannelLayout::STEREO_LR?2U:0U;
    if(!channels||stored_offsets.size()!=channels)
        return Result::failure(core::Error{core::ErrorCode::InvalidArgument,"DC correction channel mismatch"});
    std::array<double,2> offsets{};
    for(std::size_t c=0;c<channels;++c){
        const auto d=stored_offsets[c];
        if(!std::isfinite(d))
            return Result::failure(core::Error{core::ErrorCode::InvalidArgument,"Nonfinite stored DC offset"});
        if(d< -0.25||d>0.25)
            return Result::failure(core::Error{core::ErrorCode::OutOfRange,"Stored DC offset outside inclusive range"});
        offsets[c]=d==0.0?0.0:d;
    }
    return Result::success(DcCorrectionParameters{layout,offsets});
}

core::Status preflight_stored_dc(const DcCorrectionParameters& parameters,
    core::FrameRange processing_scope,audio::AudioBufferView source,
    core::FrameRange expected) {
    if(source.format().channel_layout()!=parameters.layout()||
       source.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       expected.begin().value()!=0||source.absolute_range()!=expected||
       processing_scope.begin()<expected.begin()||
       processing_scope.end()>expected.end()||
       processing_scope.end()<processing_scope.begin())
        return invalid("DC correction preflight requires complete native source and contained scope");
    for(std::size_t c=0;c<source.format().channel_count();++c){
        const auto channel=source.channel(c);
        if(!channel)return invalid("DC correction preflight missing source channel");
        for(const auto sample:*channel.value())
            if(!std::isfinite(sample))
                return core::Status::failure(core::Error{core::ErrorCode::InvalidAudioSample,"Nonfinite PCM anywhere in DC source"});
    }
    return core::Status::success();
}

core::Status subtract_stored_dc(const DcCorrectionParameters& parameters,
    core::FrameRange processing_scope,audio::AudioBufferView input,
    audio::MutableAudioBufferView output) {
    if(input.format()!=output.format()||
       input.format().channel_layout()!=parameters.layout()||
       input.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       output.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       input.absolute_range()!=output.absolute_range()||
       input.frame_count()!=output.frame_count()||
       processing_scope.begin().value()<0||
       processing_scope.end()<processing_scope.begin())
        return invalid("DC correction block or scope mismatch");
    const auto channels=input.format().channel_count();
    for(std::size_t c=0;c<channels;++c){
        const auto x=input.channel(c);
        if(!x)return invalid("DC correction missing input channel");
        for(std::size_t j=0;j<channels;++j){
            const auto y=output.channel(j);
            if(!y||overlaps(*x.value(),*y.value()))
                return invalid("DC correction requires disjoint audio views");
        }
        for(const auto sample:*x.value())
            if(!std::isfinite(sample))
                return core::Status::failure(core::Error{core::ErrorCode::InvalidAudioSample,"Nonfinite DC input"});
    }
    for(std::size_t c=0;c<channels;++c){
        const auto x=*input.channel(c).value();
        auto y=*output.channel(c).value();
        const auto d=parameters.stored_offset(c);
        auto n=input.absolute_start_frame().value();
        for(std::size_t i=0;i<x.size();++i,++n){
            y[i]=(d!=0.0&&n>=processing_scope.begin().value()&&n<processing_scope.end().value())
                ? x[i]-d : x[i];
        }
    }
    return core::Status::success();
}

} // namespace rgsml::dsp
