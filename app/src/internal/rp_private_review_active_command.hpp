#pragma once
#include "rp_private_review_active_readback.hpp"

namespace rgsml::app::internal {
[[nodiscard]] inline bool rp_private_review_command_allowed(
    const platform::windows::InterventionTransportSnapshot& before,
    const platform::windows::InterventionTransportRequest& r,bool loopMode)noexcept
{
    using Action=platform::windows::InterventionTransportAction;
    using State=core::PlaybackState;
    const auto state=before.transport.state;
    const bool running=state==State::PLAYING||state==State::PAUSED;
    switch(r.action){
    case Action::PLAY:return state==State::STOPPED||state==State::PAUSED;
    case Action::PAUSE:return state==State::PLAYING;
    case Action::STOP:return running;
    case Action::SEEK:return loopMode&&before.transport.loop&&
        r.frame>=before.transport.loop->begin()&&r.frame<before.transport.loop->end()&&
        !before.policy_pending;
    case Action::SET_AUTOMATIC:return loopMode&&running&&before.consumed_arm&&
        !before.policy_pending&&r.automatic!=before.automatic;
    case Action::TOGGLE_ARM:
        if(!rp_private_review_valid_arm(r.arm))return false;
        if(loopMode)return running&&before.consumed_arm&&!before.policy_pending&&
            !before.automatic&&r.arm!=*before.consumed_arm;
        return state==State::STOPPED&&before.selected_finite_arm&&r.arm!=*before.selected_finite_arm;
    default:return false;
    }
}
}
