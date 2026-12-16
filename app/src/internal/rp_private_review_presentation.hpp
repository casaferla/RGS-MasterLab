#pragma once
#include "rp_private_review_stopped_readback.hpp"

namespace rgsml::app::internal {
// Private, non-issuing view of one authenticated intervention comparison.
// A is the actual module input; B is its candidate, not PREPARED.
// A projected position is a software cursor, not a physical DAC clock.
struct RpPrivateReviewPresentation final {
    using Family=RpPrivateReviewPin::Family;
    using Arm=core::AlternatingLoopClock::Arm;
    Family family;
    std::size_t ordinal;
    std::int64_t sample_rate_hz;
    core::FrameRange source,crop;
    core::FrameIndex source_position;
    core::PlaybackState state;
    bool protected_loop,automatic,policy_pending;
    std::optional<Arm> selected_finite_arm,consumed_arm;
    bool with_consumed,without_consumed;
    bool qualification_only;
    // A weak epoch is only an identity check. It cannot grant commands.
    std::weak_ptr<const void> epoch;
};
[[nodiscard]] inline std::optional<RpPrivateReviewPresentation> rp_private_review_presentation(
    const RpPrivateReviewTransportInput::Binding& binding,std::uint64_t token,
    const platform::windows::InterventionTransportSnapshot& snapshot,bool loopMode,
    bool qualificationOnly,const std::weak_ptr<const void>& epoch)noexcept
{
    const auto& g=binding.receipt.geometry;
    if(epoch.expired()||!rp_private_review_active_readback(binding,token,snapshot,loopMode,qualificationOnly)||
       g.source.begin().value()!=0||g.crop.begin()<g.source.begin()||g.crop.end()>g.source.end()||
       g.local.begin().value()!=0||g.crop.end().value()-g.crop.begin().value()!=g.local.end().value())return {};
    const auto position=snapshot.transport.position.value();
    // EOF may be exactly crop.end; it is a cursor, never a seek target.
    if(position<0||position>g.crop.end().value()-g.crop.begin().value())return {};
    return RpPrivateReviewPresentation{binding.family,binding.ordinal,g.format.sample_rate().value(),g.source,g.crop,
        core::FrameIndex{g.crop.begin().value()+position},snapshot.transport.state,
        loopMode,snapshot.automatic,snapshot.policy_pending,snapshot.selected_finite_arm,
        snapshot.consumed_arm,snapshot.with_consumed,snapshot.without_consumed,qualificationOnly,epoch};
}
// Separate user-facing intent: no raw worker token, local-frame seek,
// SET_POLICY, crop edit, retirement or repair decision.
struct RpPrivateReviewPresentationCommand final {
    enum class Action {play,pause,stop,seek_source,set_automatic,select_a,select_b};
    Action action;
    core::FrameIndex source_frame{0};
    bool automatic{false};
};
[[nodiscard]] inline bool rp_private_review_same_epoch(const std::weak_ptr<const void>& a,
    const std::weak_ptr<const void>& b)noexcept{
    return !a.expired()&&!b.expired()&&!a.owner_before(b)&&!b.owner_before(a);
}
// Cursor progress is deliberately ignored. A state or arm change must
// be observed anew before issuing a dependent intent.
[[nodiscard]] inline bool rp_private_review_presentation_current(
    const RpPrivateReviewPresentation& shown,const RpPrivateReviewPresentation& now)noexcept{
    return rp_private_review_same_epoch(shown.epoch,now.epoch)&&
        shown.family==now.family&&shown.ordinal==now.ordinal&&
        shown.sample_rate_hz==now.sample_rate_hz&&shown.source==now.source&&
        shown.crop==now.crop&&shown.state==now.state&&shown.protected_loop==now.protected_loop&&
        shown.automatic==now.automatic&&shown.policy_pending==now.policy_pending&&
        shown.selected_finite_arm==now.selected_finite_arm&&shown.consumed_arm==now.consumed_arm&&
        shown.with_consumed==now.with_consumed&&shown.without_consumed==now.without_consumed&&
        shown.qualification_only==now.qualification_only;
}
[[nodiscard]] inline std::optional<platform::windows::InterventionTransportRequest>
rp_private_review_presentation_request(const RpPrivateReviewPresentation& now,
    const RpPrivateReviewPresentationCommand& intent)noexcept{
    using Intent=RpPrivateReviewPresentationCommand::Action;
    using Action=platform::windows::InterventionTransportAction;
    using Arm=RpPrivateReviewPresentation::Arm;
    using State=core::PlaybackState;
    platform::windows::InterventionTransportRequest r;
    const bool running=now.state==State::PLAYING||now.state==State::PAUSED;
    switch(intent.action){
    case Intent::play:
        if(now.state!=State::STOPPED&&now.state!=State::PAUSED)return {};
        r.action=Action::PLAY;break;
    case Intent::pause:
        if(now.state!=State::PLAYING)return {};
        r.action=Action::PAUSE;break;
    case Intent::stop:r.action=Action::STOP;break;
    case Intent::seek_source:
        if(!now.protected_loop||now.policy_pending||intent.source_frame<now.crop.begin()||
           intent.source_frame>=now.crop.end())return {};
        r.action=Action::SEEK;
        r.frame=core::FrameIndex{intent.source_frame.value()-now.crop.begin().value()};break;
    case Intent::set_automatic:
        if(!now.protected_loop||!running||!now.consumed_arm||now.policy_pending||
           intent.automatic==now.automatic)return {};
        r.action=Action::SET_AUTOMATIC;r.automatic=intent.automatic;break;
    case Intent::select_a:case Intent::select_b:
        r.action=Action::TOGGLE_ARM;
        r.arm=intent.action==Intent::select_a?Arm::without_intervention:Arm::with_intervention;
        if(now.protected_loop){
            if(!running||now.automatic||now.policy_pending||!now.consumed_arm||
               r.arm==*now.consumed_arm)return {};
        }else if(now.state!=State::STOPPED||!now.selected_finite_arm||
                 r.arm==*now.selected_finite_arm)return {};
        break;
    default:return {};
    }
    return r;
}
}
