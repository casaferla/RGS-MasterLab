#pragma once
#include "rp_private_review_transport_input.hpp"
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>

namespace rgsml::app::internal {
// Stopped software readback only: no consumed evidence or physical
// protection claim. Exact native device rate; no implicit SRC.
[[nodiscard]] inline bool rp_private_review_stopped_readback(
    const RpPrivateReviewTransportInput::Binding& binding,std::uint64_t token,
    const platform::windows::InterventionTransportSnapshot& s,
    bool loopMode)noexcept
{
    const auto& g=binding.receipt.geometry;
    const auto length=g.local.end().value();
    const auto& device=loopMode?s.protected_loop_device:s.finite_device;
    using Arm=core::AlternatingLoopClock::Arm;
    return device&&device->well_formed()&&device->installation==token&&
        device->device_rate_hz==g.format.sample_rate().value()&&
        device->channels==static_cast<int>(g.format.channel_count())&&
        device->common_gain==g.common_gain&&
        s.transport.state==core::PlaybackState::STOPPED&&
        s.transport.position.value()==0&&s.transport.duration&&
        s.transport.duration->value()==length&&
        s.transport.audibleRealization.phase==core::AudibleHandoffPhase::UNAVAILABLE&&
        !s.transport.audibleRealization.realizationId&&!s.consumed_arm&&
        !s.with_consumed&&!s.without_consumed&&!s.policy_pending&&
        s.automatic==loopMode&&
        (loopMode?(!s.finite_device&&!s.selected_finite_arm&&s.transport.loop&&
            *s.transport.loop==g.local):
            (!s.protected_loop_device&&!s.transport.loop&&
             s.selected_finite_arm==Arm::without_intervention));
}
}
