#pragma once
#include <rgsml/audio/monitoring_rate_memory_advisor.hpp>
#include <limits>

namespace rgsml::app::internal {

// Known PCM lower bound for native-rate RP (binary64 planar storage).
// Windows observations already reflect resident allocations. The same
// PCM bytes must not be subtracted twice. Other live DSP/Qt/IO scratch
// must be reserved by the caller; this is not a reservation or permission.
enum class RpPcmPhase {
    before_source_decode,
    decoded_raw_resident,
    before_prepared_replacement,
    before_raw_decode_only // independent RAW owner reservation, not the full operation quote
};

struct RpPcmMemoryProjection final {
    core::FrameCount source_frames;
    audio::ChannelLayout layout;
    RpPcmPhase phase;
    std::uint64_t one_native_pcm_bytes;
    std::uint64_t resident_native_pcm_bytes;
    std::uint64_t new_native_pcm_bytes;
    std::uint64_t known_peak_native_pcm_bytes;
    audio::MonitoringMemoryObservation observation;
    audio::MonitoringMemoryAdviceKind kind;
    std::uint64_t safe_budget_before_new_pcm_bytes;
};

[[nodiscard]] inline core::Result<RpPcmMemoryProjection>
project_rp_pcm_memory(core::FrameCount frames, audio::ChannelLayout layout,
    RpPcmPhase phase, audio::MonitoringMemoryObservation observed)
{
    using R=core::Result<RpPcmMemoryProjection>;
    const auto fail=[](core::ErrorCode code,const char* message){
        return R::failure(core::Error{code,message});
    };
    if(frames.value()<=0||
        (layout!=audio::ChannelLayout::MONO_C&&layout!=audio::ChannelLayout::STEREO_LR))
        return fail(core::ErrorCode::InvalidArgument,"RP_PCM_GEOMETRY_INVALID");
    const auto bpf=std::uint64_t{sizeof(double)}*
        (layout==audio::ChannelLayout::MONO_C?1U:2U);
    const auto n=static_cast<std::uint64_t>(frames.value());
    // Each AudioBuffer allocation has a signed-int64 byte ceiling.
    if(n>static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())/bpf)
        return fail(core::ErrorCode::IntegerOverflow,"RP_PCM_BYTES_OVERFLOW");
    const auto bytes=n*bpf;
    std::uint64_t residentCount=0,newCount=0;
    switch(phase){
    case RpPcmPhase::before_source_decode: newCount=2;break;
    case RpPcmPhase::before_raw_decode_only: newCount=1;break;
    case RpPcmPhase::decoded_raw_resident: residentCount=1;newCount=1;break;
    case RpPcmPhase::before_prepared_replacement: residentCount=2;newCount=1;break;
    default:return fail(core::ErrorCode::InvalidArgument,"RP_PCM_PHASE_INVALID");
    }
    const auto total=residentCount+newCount;
    if(bytes>std::numeric_limits<std::uint64_t>::max()/total)
        return fail(core::ErrorCode::IntegerOverflow,"RP_PCM_PEAK_BYTES_OVERFLOW");
    std::uint64_t budget=0;
    const auto kind=audio::classify_monitoring_memory(bytes*newCount,observed,&budget);
    return R::success({frames,layout,phase,bytes,bytes*residentCount,
        bytes*newCount,bytes*total,observed,kind,budget});
}

} // namespace rgsml::app::internal
