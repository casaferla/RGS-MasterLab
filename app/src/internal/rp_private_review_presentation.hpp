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
    return RpPrivateReviewPresentation{binding.family,binding.ordinal,g.source,g.crop,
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
}
