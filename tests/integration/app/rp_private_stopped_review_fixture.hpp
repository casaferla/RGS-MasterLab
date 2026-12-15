#pragma once
#include "internal/rp_private_stopped_review_transport.hpp"
#include "../../unit/platform/fake_playback_service.hpp"

namespace rgsml::tests {
// Isolated simulated service. No OS endpoint or PCM conversion.
class RpPrivateStoppedReviewFixture final {
public:
    using Request=platform::windows::InterventionTransportRequest;
    using Action=platform::windows::InterventionTransportAction;
    using Arm=core::AlternatingLoopClock::Arm;
    using Snapshot=platform::windows::InterventionTransportSnapshot;
    using Device=platform::windows::InterventionDeviceBinding;
    FakePlaybackService ordinary;
    std::uint64_t token{},serial{};
    int installs{},retires{},otherCommands{};
    bool refuseInstall{},refuseRetire{},wrongRate{},wrongGain{},deviceLost{},injectConsumed{};
    bool automaticMode{},pendingMode{},wrongPostcondition{},refuseCommand{};
    Arm selected{Arm::without_intervention};
    std::optional<Arm> consumed;
    double gain{};
    int rate{},channels{};
    std::optional<app::internal::RpNativePcmDigest> a_native,b_native;
    std::shared_ptr<const void> first,second;
    [[nodiscard]] core::Result<core::PlaybackSnapshot> snapshot()const{return ordinary.snapshot();}
    [[nodiscard]] core::Result<std::uint64_t> prepare_intervention_pair(
        audio::AudioBufferView with,audio::AudioBufferView without,
        std::shared_ptr<const void> a,std::shared_ptr<const void> b,
        std::optional<core::FrameRange> loop,Arm arm,bool automatic,double commonGain,bool protectLoop){
        using R=core::Result<std::uint64_t>;
        if(refuseInstall||token||ordinary.state!=core::PlaybackState::NO_SOURCE||
           !a||!b||a!=b||arm!=Arm::without_intervention||loop.has_value()!=protectLoop||
           automatic!=protectLoop||with.format()!=without.format()||
           with.timebase()!=without.timebase()||with.absolute_range()!=without.absolute_range()||
           (loop&&*loop!=with.absolute_range())||commonGain<=0.||commonGain>1.)
            return R::failure(core::Error{core::ErrorCode::InvalidState,"fixture install"});
        a_native=app::internal::rp_native_view_digest(without);
        b_native=app::internal::rp_native_view_digest(with);
        if(!a_native||!b_native)return R::failure(core::Error{core::ErrorCode::InvalidState,"fixture digest"});
        token=++serial;++installs;first=std::move(a);second=std::move(b);
        automaticMode=automatic;pendingMode=false;selected=arm;consumed.reset();
        gain=commonGain;rate=static_cast<int>(with.format().sample_rate().value());
        channels=static_cast<int>(with.format().channel_count());
        ordinary.state=core::PlaybackState::STOPPED;ordinary.position=core::FrameIndex{0};
        ordinary.duration=with.frame_count();ordinary.loop=loop;
        return R::success(token);
    }
    [[nodiscard]] core::Result<Snapshot> intervention_snapshot_if_owned(std::uint64_t expected)const{
        using R=core::Result<Snapshot>;
        if(deviceLost||!token||token!=expected)return R::failure(core::Error{core::ErrorCode::InvalidState,"fixture snapshot"});
        const Device device{token,"isolated-fixture",rate,wrongRate?rate+1:rate,channels,
            platform::windows::InterventionDeviceEncoding::ieee_f32,wrongGain?1.:gain};
        const bool loop=ordinary.loop.has_value();
        return R::success(Snapshot{*ordinary.snapshot().value(),
            injectConsumed?std::optional<Arm>{Arm::without_intervention}:consumed,automaticMode,pendingMode,
            false,false,loop?std::nullopt:std::optional<Arm>{selected},
            loop?std::nullopt:std::optional<Device>{device},
            loop?std::optional<Device>{device}:std::nullopt});
    }
    [[nodiscard]] core::Status control_intervention_if_owned(std::uint64_t expected,Request request){
        if(request.action!=Action::RETIRE)++otherCommands;
        if(token&&token==expected&&request.action==Action::RETIRE){
            ++retires;
            if(!refuseRetire){
                (void)ordinary.clear();token=0;first.reset();second.reset();return core::Status::success();
            }
        }
        if(token&&token==expected&&request.action!=Action::RETIRE&&!refuseCommand){
            if(wrongPostcondition)return core::Status::success();
            switch(request.action){
            case Action::PLAY:return ordinary.play();
            case Action::PAUSE:return ordinary.pause();
            case Action::STOP:consumed.reset();pendingMode=false;return ordinary.stop();
            case Action::SEEK:consumed.reset();return ordinary.seek(request.frame);
            case Action::SET_AUTOMATIC:automaticMode=request.automatic;pendingMode=true;return core::Status::success();
            case Action::TOGGLE_ARM:selected=request.arm;if(ordinary.loop)pendingMode=true;return core::Status::success();
            default:break;
            }
        }
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"fixture command or retire"});
    }
};
}
