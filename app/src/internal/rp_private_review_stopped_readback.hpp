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
// Active readback is not a finite physical comparison receipt. Exact
// endpoint kind and immutable crop/duration are checked on every command.
[[nodiscard]] inline bool rp_private_review_active_readback(
    const RpPrivateReviewTransportInput::Binding& binding,std::uint64_t token,
    const platform::windows::InterventionTransportSnapshot& s,bool loopMode,
    bool qualificationOnly)noexcept
{
    const auto& g=binding.receipt.geometry;
    const auto length=g.local.end().value();
    const auto& d=loopMode?s.protected_loop_device:s.finite_device;
    using State=core::PlaybackState;
    using Arm=core::AlternatingLoopClock::Arm;
    const auto validArm=[](Arm a){return a==Arm::with_intervention||a==Arm::without_intervention;};
    return d&&d->well_formed()&&d->qualification_only==qualificationOnly&&d->installation==token&&
        d->device_rate_hz==g.format.sample_rate().value()&&
        d->channels==static_cast<int>(g.format.channel_count())&&d->common_gain==g.common_gain&&
        (s.transport.state==State::STOPPED||s.transport.state==State::PLAYING||s.transport.state==State::PAUSED)&&
        s.transport.duration&&s.transport.duration->value()==length&&
        s.transport.position.value()>=0&&s.transport.position.value()<=length&&
        s.transport.audibleRealization.phase==core::AudibleHandoffPhase::UNAVAILABLE&&
        !s.transport.audibleRealization.realizationId&&(!s.consumed_arm||validArm(*s.consumed_arm))&&
        (loopMode?(!s.finite_device&&!s.selected_finite_arm&&s.transport.loop&&*s.transport.loop==g.local):
            (!s.protected_loop_device&&!s.transport.loop&&!s.automatic&&
             s.selected_finite_arm&&validArm(*s.selected_finite_arm)));
}
// Preserve the laboratory-only contract for all existing callers.
[[nodiscard]] inline bool rp_private_review_active_qualification_readback(
    const RpPrivateReviewTransportInput::Binding& binding,std::uint64_t token,
    const platform::windows::InterventionTransportSnapshot& s,bool loopMode)noexcept
{
    return rp_private_review_active_readback(binding,token,s,loopMode,true);
}

}
