#pragma once
#include "rp_private_review_stopped_readback.hpp"

namespace rgsml::app::internal {
// Software observations only; never proof of a physical consumed output.
[[nodiscard]] inline bool rp_private_review_valid_arm(core::AlternatingLoopClock::Arm arm)noexcept{
    using Arm=core::AlternatingLoopClock::Arm;
    return arm==Arm::with_intervention||arm==Arm::without_intervention;
}
[[nodiscard]] inline bool rp_private_review_active_readback(
    const RpPrivateReviewTransportInput::Binding& binding,std::uint64_t token,
    const platform::windows::InterventionTransportSnapshot& s,bool loopMode)noexcept
{
    const auto& g=binding.receipt.geometry;
    const auto& d=loopMode?s.protected_loop_device:s.finite_device;
    using State=core::PlaybackState;
    const auto state=s.transport.state;
    const auto position=s.transport.position.value();
    const auto length=g.local.end().value();
    if(!d||!d->well_formed()||d->installation!=token||
       d->device_rate_hz!=g.format.sample_rate().value()||
       d->channels!=static_cast<int>(g.format.channel_count())||d->common_gain!=g.common_gain||
       (state!=State::STOPPED&&state!=State::PLAYING&&state!=State::PAUSED)||
       position<0||position>length||!s.transport.duration||s.transport.duration->value()!=length||
       s.transport.audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
       s.transport.audibleRealization.realizationId||
       (s.consumed_arm&&!rp_private_review_valid_arm(*s.consumed_arm)))return false;
    if(loopMode)return !s.finite_device&&!s.selected_finite_arm&&s.transport.loop&&
        *s.transport.loop==g.local&&!s.with_consumed&&!s.without_consumed;
    return !s.protected_loop_device&&!s.transport.loop&&!s.automatic&&!s.policy_pending&&
        s.selected_finite_arm&&rp_private_review_valid_arm(*s.selected_finite_arm);
}
}
