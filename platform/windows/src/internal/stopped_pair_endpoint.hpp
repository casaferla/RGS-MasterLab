#pragma once
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>

namespace rgsml::platform::windows::internal {
// Same deterministic native-only policy for real Qt observations and
// controlled endpoint descriptors. No fallback to a preferred SRC rate.
[[nodiscard]] inline core::Result<InterventionStoppedEndpointPlan> stopped_endpoint_plan(
    const InterventionParkedReadback& parked,std::string id,int preferred,
    int rate,int channels,bool floatSupported,bool pcmSupported,double gain,
    bool qualificationOnly=false)
{
    using R=core::Result<InterventionStoppedEndpointPlan>;
    const auto fail=[] {return R::failure(core::Error{core::ErrorCode::UnsupportedOperation,
        "AH_STOPPED_NATIVE_ENDPOINT_UNAVAILABLE"});};
    if(!floatSupported&&!pcmSupported)return fail();
    InterventionStoppedEndpointPlan p{parked,std::move(id),preferred,rate,channels,
        floatSupported?InterventionDeviceEncoding::ieee_f32:InterventionDeviceEncoding::pcm_s16,
        gain,qualificationOnly};
    if(!p.well_formed()||parked.transport.state!=core::PlaybackState::NO_SOURCE||
       parked.transport.position.value()!=0||parked.transport.duration||parked.transport.loop||
       parked.transport.audibleRealization.realizationId||
       parked.transport.audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
       parked.last_installation==(std::numeric_limits<std::uint64_t>::max)())return fail();
    return R::success(std::move(p));
}
}
