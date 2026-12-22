#pragma once
#include "rp_private_review_active_command.hpp"

namespace rgsml::app::internal {
[[nodiscard]] inline bool rp_private_review_command_postcondition(
    const platform::windows::InterventionTransportSnapshot& before,
    const platform::windows::InterventionTransportSnapshot& after,
    const platform::windows::InterventionTransportRequest& r,bool loopMode)noexcept
{
    using Action=platform::windows::InterventionTransportAction;
    using State=core::PlaybackState;
    if(before.transport.loop!=after.transport.loop||before.transport.duration!=after.transport.duration||
       before.finite_device!=after.finite_device||before.protected_loop_device!=after.protected_loop_device)return false;
    if(r.action!=Action::SET_AUTOMATIC&&before.automatic!=after.automatic)return false;
    if(r.action!=Action::TOGGLE_ARM&&before.selected_finite_arm!=after.selected_finite_arm)return false;
    switch(r.action){
    case Action::PLAY:return after.transport.state==State::PLAYING;
    case Action::PAUSE:return after.transport.state==State::PAUSED;
    case Action::STOP:return after.transport.state==State::STOPPED&&after.transport.position.value()==0;
    case Action::SEEK:return after.transport.state==before.transport.state&&after.transport.position==r.frame;
    case Action::SET_AUTOMATIC:return after.transport.state==before.transport.state&&after.automatic==r.automatic;
    case Action::TOGGLE_ARM:return after.transport.state==before.transport.state&&
        (loopMode?after.policy_pending:after.selected_finite_arm==r.arm);
    default:return false;
    }
}
}
