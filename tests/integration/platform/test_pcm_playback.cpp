#include "playback_support.hpp"
#include "stopped_pair_qualification.hpp"
#include "stopped_pair_endpoint.hpp"
#include "../../unit/audio/wav_test_support.hpp"

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>

#include <QTest>
#include <QElapsedTimer>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::tests {
namespace {

using platform::windows::internal::DeviceSampleFormat;
using platform::windows::internal::IPlaybackOutput;
using platform::windows::internal::OutputState;
using platform::windows::internal::PlaybackEngine;

class RecordingOutput final : public IPlaybackOutput {
public:
    [[nodiscard]] std::size_t writable_bytes() const noexcept override
    {
        return 4096U - queue_.size();
    }
    [[nodiscard]] std::size_t queued_bytes() const noexcept override
    {
        return queue_.size();
    }
    [[nodiscard]] core::Result<std::size_t> enqueue(
        std::span<const std::byte> bytes) override
    {
        queue_.insert(queue_.end(), bytes.begin(), bytes.end());
        history_.insert(history_.end(), bytes.begin(), bytes.end());
        return core::Result<std::size_t>::success(bytes.size());
    }
    void clear_queue() noexcept override { queue_.clear(); }
    [[nodiscard]] core::Status start() override
    {
        state_ = OutputState::ACTIVE;
        return core::Status::success();
    }
    [[nodiscard]] core::Status suspend() override
    {
        state_ = OutputState::SUSPENDED;
        return core::Status::success();
    }
    [[nodiscard]] core::Status resume() override
    {
        state_ = OutputState::ACTIVE;
        return core::Status::success();
    }
    [[nodiscard]] core::Status stop() override
    {
        state_ = OutputState::STOPPED;
        queue_.clear();
        return core::Status::success();
    }
    [[nodiscard]] std::int64_t processed_frames() const noexcept override
    {
        return processed_;
    }
    [[nodiscard]] OutputState state() const noexcept override { return state_; }
    [[nodiscard]] std::optional<core::Error> error() const override
    {
        return std::nullopt;
    }

    const std::vector<std::byte>& history() const noexcept { return history_; }
    void drain() noexcept
    {
        processed_ += static_cast<std::int64_t>(queue_.size() / 8U);
        queue_.clear();
        state_ = OutputState::IDLE;
    }
    std::int64_t processed_{0};

private:
    OutputState state_{OutputState::STOPPED};
    std::vector<std::byte> queue_;
    std::vector<std::byte> history_;
};

[[nodiscard]] audio::AudioBuffer partial_buffer()
{
    auto rate = core::SampleRate::create(48'000);
    auto format = audio::AudioFormat::create(
        *rate.value(), audio::ChannelLayout::MONO_C);
    auto count = core::FrameCount::create(8);
    auto buffer = audio::AudioBuffer::create(
        *format.value(), audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{100}, *count.value());
    auto channel = buffer.value()->mutable_view().channel(0);
    for (std::size_t index = 0; index < channel.value()->size(); ++index) {
        (*channel.value())[index] = static_cast<double>(index + 1U) / 16.0;
    }
    return std::move(*buffer.value());
}

[[nodiscard]] std::shared_ptr<audio::AudioBuffer> stopped_native_buffer(
    int rate,audio::ChannelLayout layout)
{
    auto format=audio::AudioFormat::create(*core::SampleRate::create(rate).value(),layout);
    auto buffer=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*core::FrameCount::create(32).value());
    return std::make_shared<audio::AudioBuffer>(std::move(*buffer.value()));
}

[[nodiscard]] float first_float(const std::vector<std::byte>& bytes)
{
    const auto bits = static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[0]))
        | (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[1])) << 8U)
        | (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[2])) << 16U)
        | (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[3])) << 24U);
    return std::bit_cast<float>(bits);
}

}  // namespace

class PcmPlaybackTest final : public QObject {
    Q_OBJECT

private slots:
    void borrowedPartialTimelineAndLoopUseTheExistingEngine();
    void interventionStoppedOnlyPositive();
    void interventionStoppedOnlyRetirementRecovery();
    void interventionStoppedEndpointPlanIdentity();
    void interventionActualStoppedEndpointObservation();
    void interventionNativeLifetimePrerequisites();
    void interventionNativeLifetimeExternalIdentity();
    void interventionActiveQualificationCapability();
    void interventionActiveQualificationMatrix();
    void interventionActiveQualificationRevocation();
    void interventionActiveQualificationPolicyBoundary();
    void interventionWorkerRejectsUnownedCommandsWithoutDevice();
    void clearBeforeOwnerDestructionLeavesNoBorrowedInput();
    void repeatedWavAndPcmReplacementUsesOneEngine();
    void wavAndPcmBackingsShareExactAndPairedRatePaths();
    void tenSecondSourceMaintainsOutputRateDuration_data();
    void tenSecondSourceMaintainsOutputRateDuration();
    void realDeviceTenSecondRateProbe_data();
    void realDeviceTenSecondRateProbe();
};

void PcmPlaybackTest::interventionNativeLifetimePrerequisites()
{
    using P=platform::windows::internal::NativePairPrerequisites;
    using L=platform::windows::internal::NativePairLifetime;
    const auto protection=std::make_shared<const int>(101);
    const auto audition=std::make_shared<const int>(102);
    for(std::size_t missing=0;missing<static_cast<std::size_t>(P::count);++missing){
        std::array<std::shared_ptr<const void>,P::count> owners{};
        P p;
        for(std::size_t i=0;i<owners.size();++i){
            owners[i]=std::make_shared<const int>(static_cast<int>(i));
            p.leases[i]=owners[i];
        }
        QVERIFY(p.live());
        QVERIFY(!p.independent_external(owners[missing]));
        L live(protection,audition,p);
        QVERIFY(live.live());
        QVERIFY(live.matches_external(protection,audition));
        L aliased(owners[missing],audition,p);
        QVERIFY(!aliased.live());
        owners[missing].reset();
        QVERIFY(!p.live());
        QVERIFY(!live.live());
        owners[missing]=std::make_shared<const int>(static_cast<int>(missing));
        QVERIFY(!live.live()); // replacement is not the expired authority
        qInfo("AH_NATIVE_LIFETIME_PREREQUISITE_PASS index=%d",static_cast<int>(missing));
    }
}

void PcmPlaybackTest::interventionNativeLifetimeExternalIdentity()
{
    using P=platform::windows::internal::NativePairPrerequisites;
    using L=platform::windows::internal::NativePairLifetime;
    std::array<std::shared_ptr<const void>,P::count> owners{};
    P p;
    for(std::size_t i=0;i<owners.size();++i){
        owners[i]=std::make_shared<const int>(static_cast<int>(i));
        p.leases[i]=owners[i];
    }
    auto protection=std::make_shared<const int>(1);
    auto audition=std::make_shared<const int>(2);
    const auto replacement=std::make_shared<const int>(2);
    std::shared_ptr<const void> alias(protection,nullptr);
    L live(protection,audition,p);
    QVERIFY(live.live());
    QVERIFY(live.matches_external(alias,audition)); // same control block
    QVERIFY(!live.matches_external(protection,replacement));
    QVERIFY(!live.matches_external(audition,protection));
    L duplicate(protection,alias,p);
    QVERIFY(!duplicate.live());
    L missing({},audition,p);
    QVERIFY(!missing.live());
    L revoked(protection,audition,p);
    revoked.revoke();
    QVERIFY(!revoked.live());
    QVERIFY(!revoked.matches_external(protection,audition));
    audition.reset();
    QVERIFY(!live.live());
    audition=std::make_shared<const int>(2);
    QVERIFY(!live.live());
    L protectionLoss(protection,audition,p);
    QVERIFY(protectionLoss.live());
    protection.reset();
    // Alias still owns the original protection control block.
    QVERIFY(protectionLoss.live());
    alias.reset();
    QVERIFY(!protectionLoss.live());
    protection=std::make_shared<const int>(1);
    QVERIFY(!protectionLoss.live());
    L second(audition,replacement,p);
    QVERIFY(second.live());
    second.revoke();
    QVERIFY(!second.live());
    qInfo("AH_NATIVE_LIFETIME_EXTERNAL_PASS exact=1 alias=1 expiry=1 sticky=1");
}

void PcmPlaybackTest::interventionStoppedOnlyPositive()
{
    using namespace platform::windows;
    using Arm=core::AlternatingLoopClock::Arm;
    const auto crop=*core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{32}).value();
    for(const int rate:{44100,48000,88200,96000,176400,192000}){
        for(const auto layout:{audio::ChannelLayout::MONO_C,audio::ChannelLayout::STEREO_LR}){
            for(const auto encoding:{InterventionDeviceEncoding::pcm_s16,InterventionDeviceEncoding::ieee_f32}){
                const auto state=std::make_shared<internal::StoppedPairQualification>(encoding);
                auto service=internal::StoppedPairQualificationAccess::make(state);
                QVERIFY(service);
                std::uint64_t last=0;
                for(const bool loopMode:{false,true}){
                    auto a=stopped_native_buffer(rate,layout),b=stopped_native_buffer(rate,layout);
                    const std::weak_ptr<const void> wa=a,wb=b;
                    const auto loop=loopMode?std::optional<core::FrameRange>{crop}:std::nullopt;
                    const auto before=service->preflight_intervention_pair(a->view(),b->view(),a,b,
                        loop,Arm::without_intervention,loopMode,.5,loopMode);
                    QVERIFY(before);
                    QCOMPARE(before.value()->last_installation,last);
                    QVERIFY(!service->prepare_intervention_pair(a->view(),b->view(),a,b,
                        loop,Arm::without_intervention,loopMode,.5,loopMode));
                    const auto installed=service->prepare_intervention_pair(a->view(),b->view(),a,b,
                        loop,Arm::without_intervention,loopMode,.5,loopMode,*before.value());
                    QVERIFY(installed);
                    const auto token=*installed.value();
                    QCOMPARE(token,last+1U);
                    QVERIFY(service->verify_stopped_intervention_owner(token));
                    QVERIFY(!service->verify_stopped_intervention_owner(0));
                    QVERIFY(!service->verify_stopped_intervention_owner(token+1U));
                    QVERIFY(!service->snapshot());
                    const auto snap=service->intervention_snapshot_if_owned(token);
                    QVERIFY(snap);
                    const auto& d=loopMode?snap.value()->protected_loop_device:snap.value()->finite_device;
                    QVERIFY(d&&d->well_formed()&&d->qualification_only&&d->installation==token);
                    QCOMPARE(d->device_rate_hz,rate);
                    QCOMPARE(d->preferred_rate_hz,rate);
                    QCOMPARE(d->channels,static_cast<int>(a->view().format().channel_count()));
                    QVERIFY(d->encoding==encoding&&d->common_gain==.5);
                    QVERIFY(snap.value()->transport.state==core::PlaybackState::STOPPED&&
                        snap.value()->transport.loop==loop&&snap.value()->transport.position.value()==0&&
                        snap.value()->transport.duration&&snap.value()->transport.duration->value()==32&&
                        !snap.value()->transport.audibleRealization.realizationId&&
                        !snap.value()->consumed_arm&&!snap.value()->with_consumed&&!snap.value()->without_consumed&&
                        !snap.value()->policy_pending&&snap.value()->automatic==loopMode);
                    QVERIFY(loopMode?!snap.value()->selected_finite_arm:
                        snap.value()->selected_finite_arm==Arm::without_intervention);
                    QVERIFY(!service->prepare_pcm(a->view(),a));
                    QVERIFY(!service->clear()&&!service->play()&&!service->pause()&&!service->stop());
                    for(const auto action:{InterventionTransportAction::PLAY,InterventionTransportAction::PAUSE,
                        InterventionTransportAction::STOP,InterventionTransportAction::SEEK,
                        InterventionTransportAction::SET_LOOP,InterventionTransportAction::SET_POLICY,
                        InterventionTransportAction::SET_AUTOMATIC,InterventionTransportAction::TOGGLE_ARM}){
                        InterventionTransportRequest req;req.action=action;
                        QVERIFY(!service->control_intervention_if_owned(token,req));
                    }
                    a.reset();b.reset();
                    QVERIFY(!wa.expired()&&!wb.expired());
                    InterventionTransportRequest retire;retire.action=InterventionTransportAction::RETIRE;
                    QVERIFY(!service->control_intervention_if_owned(token+1U,retire));
                    QVERIFY(service->control_intervention_if_owned(token,retire));
                    QVERIFY(wa.expired()&&wb.expired());
                    QVERIFY(!service->verify_stopped_intervention_owner(token));
                    QVERIFY(!service->intervention_snapshot_if_owned(token));
                    QVERIFY(!service->revalidate_retired_intervention_device(*d));
                    const auto after=service->snapshot();
                    QVERIFY(after&&after.value()->state==core::PlaybackState::NO_SOURCE);
                    QCOMPARE(state->starts.load(),0U);
                    QCOMPARE(state->enqueues.load(),0U);
                    last=token;
                }
                QCOMPARE(state->candidates.load(),2U);
            }
        }
    }
}

void PcmPlaybackTest::interventionStoppedOnlyRetirementRecovery()
{
    using namespace platform::windows;
    using Arm=core::AlternatingLoopClock::Arm;
    const auto state=std::make_shared<internal::StoppedPairQualification>(InterventionDeviceEncoding::ieee_f32);
    auto service=internal::StoppedPairQualificationAccess::make(state);
    QVERIFY(service);
    auto a=stopped_native_buffer(48000,audio::ChannelLayout::STEREO_LR);
    auto b=stopped_native_buffer(48000,audio::ChannelLayout::STEREO_LR);
    const auto before=service->preflight_intervention_pair(a->view(),b->view(),a,b,
        {},Arm::without_intervention,false,.5,false);
    QVERIFY(before);
    state->endpoint_current=false;
    QVERIFY(!service->prepare_intervention_pair(a->view(),b->view(),a,b,
        {},Arm::without_intervention,false,.5,false,*before.value()));
    QCOMPARE(state->candidates.load(),0U);
    state->endpoint_current=true;
    const auto install=service->prepare_intervention_pair(a->view(),b->view(),a,b,
        {},Arm::without_intervention,false,.5,false,*before.value());
    QVERIFY(install);
    const auto token=*install.value();
    QVERIFY(service->intervention_snapshot_if_owned(token));
    const std::weak_ptr<const void> wa=a,wb=b;
    a.reset();b.reset();
    state->endpoint_current=false;
    QVERIFY(!service->intervention_snapshot_if_owned(token));
    QVERIFY(service->verify_stopped_intervention_owner(token));
    state->endpoint_current=true;
    QVERIFY(!service->intervention_snapshot_if_owned(token));
    QVERIFY(service->verify_stopped_intervention_owner(token));
    state->refuse_stop=true;
    InterventionTransportRequest retire;retire.action=InterventionTransportAction::RETIRE;
    QVERIFY(!service->control_intervention_if_owned(token,retire));
    QVERIFY(service->verify_stopped_intervention_owner(token));
    QVERIFY(!wa.expired()&&!wb.expired()&&!service->snapshot()&&!service->clear());
    state->refuse_stop=false;
    QVERIFY(service->control_intervention_if_owned(token,retire));
    QVERIFY(wa.expired()&&wb.expired());
    auto next=stopped_native_buffer(48000,audio::ChannelLayout::STEREO_LR);
    const auto current=service->preflight_intervention_pair(next->view(),next->view(),next,next,
        {},Arm::without_intervention,false,.5,false);
    QVERIFY(current&&current.value()->last_installation==token);
    QVERIFY(!service->prepare_intervention_pair(next->view(),next->view(),next,next,
        {},Arm::without_intervention,false,.5,false,*before.value()));
    const auto fresh=service->prepare_intervention_pair(next->view(),next->view(),next,next,
        {},Arm::without_intervention,false,.5,false,*current.value());
    QVERIFY(fresh&&*fresh.value()==token+1U);
    QVERIFY(!service->control_intervention_if_owned(token,retire));
    QVERIFY(!service->verify_stopped_intervention_owner(token));
    QVERIFY(service->verify_stopped_intervention_owner(*fresh.value()));
    QVERIFY(service->control_intervention_if_owned(*fresh.value(),retire));
    QVERIFY(!service->verify_stopped_intervention_owner(*fresh.value()));
    QCOMPARE(state->candidates.load(),2U);
    QCOMPARE(state->starts.load(),0U);
    QCOMPARE(state->enqueues.load(),0U);
}

void PcmPlaybackTest::interventionStoppedEndpointPlanIdentity()
{
    using namespace platform::windows;
    using Arm=core::AlternatingLoopClock::Arm;
    const auto state=std::make_shared<internal::StoppedPairQualification>(InterventionDeviceEncoding::ieee_f32);
    auto service=internal::StoppedPairQualificationAccess::make(state);
    QVERIFY(service);
    auto a=stopped_native_buffer(48000,audio::ChannelLayout::STEREO_LR);
    const auto before=service->preflight_intervention_pair(a->view(),a->view(),a,a,
        {},Arm::without_intervention,false,.5,false);
    QVERIFY(before);
    const auto plan=service->probe_stopped_intervention_endpoint(*before.value(),a->view().format(),.5);
    QVERIFY(plan&&plan.value()->well_formed()&&plan.value()->qualification_only);
    using Plan=InterventionStoppedEndpointPlan;
    const auto p=*plan.value();
    QVERIFY(p.parked==*before.value()&&p.native_rate_hz==48000&&p.channels==2);
    const auto select=[&](bool f,bool pcm){
        return internal::stopped_endpoint_plan(*before.value(),"test-native",44100,48000,2,f,pcm,.5);
    };
    const auto both=select(true,true),pcm=select(false,true);
    QVERIFY(both&&both.value()->encoding==InterventionDeviceEncoding::ieee_f32);
    QVERIFY(pcm&&pcm.value()->encoding==InterventionDeviceEncoding::pcm_s16);
    QVERIFY(!select(false,false));
    QVERIFY(!internal::stopped_endpoint_plan(*before.value(),"",44100,48000,2,true,true,.5));
    QVERIFY(!internal::stopped_endpoint_plan(*before.value(),"x",0,48000,2,true,true,.5));
    QVERIFY(!internal::stopped_endpoint_plan(*before.value(),"x",44100,48000,3,true,true,.5));
    QVERIFY(!internal::stopped_endpoint_plan(*before.value(),"x",44100,48000,2,true,true,0.));
    const auto install=[&](const Plan& expected){
        return service->prepare_intervention_pair(a->view(),a->view(),a,a,
            {},Arm::without_intervention,false,.5,false,*before.value(),expected);
    };
    auto changed=p;changed.opaque_endpoint_id="different";QVERIFY(!install(changed));
    changed=p;changed.preferred_rate_hz=44100;QVERIFY(!install(changed));
    changed=p;changed.native_rate_hz=44100;QVERIFY(!install(changed));
    changed=p;changed.channels=1;QVERIFY(!install(changed));
    changed=p;changed.encoding=InterventionDeviceEncoding::pcm_s16;QVERIFY(!install(changed));
    changed=p;changed.common_gain=.25;QVERIFY(!install(changed));
    changed=p;changed.qualification_only=false;QVERIFY(!install(changed));
    changed=p;++changed.parked.last_installation;QVERIFY(!install(changed));
    QVERIFY(!service->prepare_intervention_pair(a->view(),a->view(),a,a,
        {},Arm::without_intervention,false,.5,false,std::nullopt,p));
    QCOMPARE(state->candidates.load(),0U);
    state->endpoint_current=false;
    QVERIFY(!service->probe_stopped_intervention_endpoint(*before.value(),a->view().format(),.5));
    QVERIFY(!install(p));
    state->endpoint_current=true;
    const auto installed=install(p);
    QVERIFY(installed);
    const auto token=*installed.value();
    const auto snap=service->intervention_snapshot_if_owned(token);
    QVERIFY(snap&&snap.value()->finite_device&&p.matches(*snap.value()->finite_device));
    QVERIFY(!service->probe_stopped_intervention_endpoint(*before.value(),a->view().format(),.5));
    InterventionTransportRequest retire;retire.action=InterventionTransportAction::RETIRE;
    QVERIFY(service->control_intervention_if_owned(token,retire));
    QVERIFY(!install(p));
    QVERIFY(!service->probe_stopped_intervention_endpoint(*before.value(),a->view().format(),.5));
    QCOMPARE(state->candidates.load(),1U);
    QCOMPARE(state->starts.load(),0U);
    QCOMPARE(state->enqueues.load(),0U);
}

void PcmPlaybackTest::interventionActualStoppedEndpointObservation()
{
    using namespace platform::windows;
    using Arm=core::AlternatingLoopClock::Arm;
    WindowsAudioPlaybackService service;
    unsigned available=0,unavailable=0;
    for(const int rate:{44100,48000,88200,96000,176400,192000}){
        for(const auto layout:{audio::ChannelLayout::MONO_C,audio::ChannelLayout::STEREO_LR}){
            const auto a=stopped_native_buffer(rate,layout);
            const auto before=service.preflight_intervention_pair(a->view(),a->view(),a,a,
                {},Arm::without_intervention,false,.5,false);
            QVERIFY(before);
            const auto plan=service.probe_stopped_intervention_endpoint(*before.value(),a->view().format(),.5);
            if(plan){
                ++available;
                QVERIFY(plan.value()->well_formed()&&!plan.value()->qualification_only&&
                    plan.value()->parked==*before.value()&&plan.value()->native_rate_hz==rate&&
                    plan.value()->channels==static_cast<int>(a->view().format().channel_count())&&
                    plan.value()->common_gain==.5);
                qInfo("AH_ACTUAL_NATIVE_ENDPOINT_OBSERVED rate=%d channels=%d",rate,plan.value()->channels);
            }else{
                ++unavailable;
                QVERIFY(plan.error()->message()=="AH_STOPPED_NATIVE_ENDPOINT_UNAVAILABLE"||
                    plan.error()->message()=="AH_STOPPED_ENDPOINT_CHANGED_DURING_OBSERVATION");
                qInfo("AH_ACTUAL_NATIVE_ENDPOINT_UNAVAILABLE rate=%d channels=%d",rate,
                    static_cast<int>(a->view().format().channel_count()));
            }
            const auto after=service.preflight_intervention_pair(a->view(),a->view(),a,a,
                {},Arm::without_intervention,false,.5,false);
            QVERIFY(after&&*after.value()==*before.value()&&after.value()->last_installation==0U);
            auto stale=*before.value();++stale.last_installation;
            QVERIFY(!service.probe_stopped_intervention_endpoint(stale,a->view().format(),.5));
        }
    }
    QCOMPARE(available+unavailable,12U);
    qInfo("AH_ACTUAL_NATIVE_ENDPOINT_OBSERVATION_COUNTS available=%u unavailable=%u",available,unavailable);
}

void PcmPlaybackTest::interventionActiveQualificationCapability()
{
    using namespace platform::windows;
    using Access=internal::StoppedPairQualificationAccess;
    using Arm=core::AlternatingLoopClock::Arm;
    using Action=InterventionTransportAction;
    auto state=std::make_shared<internal::StoppedPairQualification>(InterventionDeviceEncoding::ieee_f32,true);
    auto foreign=std::make_shared<internal::StoppedPairQualification>(InterventionDeviceEncoding::ieee_f32,true);
    auto passive=std::make_shared<internal::StoppedPairQualification>(InterventionDeviceEncoding::ieee_f32);
    auto service=Access::make(state),other=Access::make(foreign),stopped=Access::make(passive);
    auto a=stopped_native_buffer(48000,audio::ChannelLayout::STEREO_LR);
    QVERIFY(service&&other&&stopped);
    const auto planFor=[&](WindowsAudioPlaybackService& target){
        const auto dry=target.preflight_intervention_pair(a->view(),a->view(),a,a,
            {},Arm::without_intervention,false,.5,false);
        return target.probe_stopped_intervention_endpoint(*dry.value(),a->view().format(),.5);
    };
    const auto plan=planFor(*service),passivePlan=planFor(*stopped);
    QVERIFY(plan&&passivePlan);
    const auto install=[&](WindowsAudioPlaybackService& target,const auto& permit,const auto& p){
        return Access::install_active(target,permit,a->view(),a->view(),a,a,
            {},Arm::without_intervention,false,.5,p);
    };
    QVERIFY(!install(*service,foreign,*plan.value()));
    QVERIFY(!install(*other,state,*plan.value()));
    QVERIFY(!install(*stopped,passive,*passivePlan.value()));
    auto fake=*plan.value();fake.qualification_only=false;
    QVERIFY(!install(*service,state,fake));
    state->command_authority=false;
    QVERIFY(!install(*service,state,*plan.value()));
    state->command_authority=true;
    QCOMPARE(state->candidates.load(),0U);
    const auto raw=service->prepare_intervention_pair(a->view(),a->view(),a,a,
        {},Arm::without_intervention,false,.5,false,plan.value()->parked,*plan.value());
    QVERIFY(raw);
    InterventionTransportRequest play;play.action=Action::PLAY;
    InterventionTransportRequest retire;retire.action=Action::RETIRE;
    QVERIFY(!Access::command(*service,state,*raw.value(),play));
    QVERIFY(!Access::advance(*service,state,*raw.value(),1U));
    QVERIFY(!install(*service,state,*plan.value()));
    QVERIFY(service->control_intervention_if_owned(*raw.value(),retire));
    const auto fresh=planFor(*service);
    QVERIFY(fresh);
    const auto active=install(*service,state,*fresh.value());
    QVERIFY(active&&*active.value()==*raw.value()+1U);
    const auto token=*active.value();
    QVERIFY(!service->verify_stopped_intervention_owner(token));
    QVERIFY(!service->control_intervention_if_owned(token,play));
    QVERIFY(!service->play()&&!service->snapshot()&&!service->clear());
    QVERIFY(!Access::command(*service,foreign,token,play));
    QVERIFY(!Access::command(*service,state,*raw.value(),play));
    QVERIFY(!Access::command(*service,state,token,retire));
    QVERIFY(!Access::advance(*service,state,token,1U));
    QVERIFY(Access::command(*service,state,token,play));
    QCOMPARE(state->starts.load(),1U);
    QVERIFY(service->control_intervention_if_owned(token,retire));
    QVERIFY(!Access::command(*service,state,token,play));
    QCOMPARE(state->queued_frames.load(),0U);
    QVERIFY(service->snapshot()&&service->snapshot().value()->state==core::PlaybackState::NO_SOURCE);
}

void PcmPlaybackTest::interventionActiveQualificationMatrix()
{
    using namespace platform::windows;
    using Access=internal::StoppedPairQualificationAccess;
    using Arm=core::AlternatingLoopClock::Arm;
    using Action=InterventionTransportAction;
    const auto crop=*core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{32}).value();
    for(const int rate:{44100,48000,88200,96000,176400,192000}){
        for(const auto layout:{audio::ChannelLayout::MONO_C,audio::ChannelLayout::STEREO_LR}){
            for(const auto encoding:{InterventionDeviceEncoding::pcm_s16,InterventionDeviceEncoding::ieee_f32}){
                const auto state=std::make_shared<internal::StoppedPairQualification>(encoding,true);
                auto service=Access::make(state);
                QVERIFY(service);
                for(const bool loopMode:{false,true}){
                    auto a=stopped_native_buffer(rate,layout),b=stopped_native_buffer(rate,layout);
                    const std::weak_ptr<const void> wa=a,wb=b;
                    const auto loop=loopMode?std::optional<core::FrameRange>{crop}:std::nullopt;
                    const auto dry=service->preflight_intervention_pair(a->view(),b->view(),a,b,
                        loop,Arm::without_intervention,loopMode,.5,loopMode);
                    QVERIFY(dry);
                    const auto plan=service->probe_stopped_intervention_endpoint(*dry.value(),a->view().format(),.5);
                    QVERIFY(plan&&plan.value()->qualification_only);
                    const auto installed=Access::install_active(*service,state,a->view(),b->view(),a,b,
                        loop,Arm::without_intervention,loopMode,.5,*plan.value());
                    QVERIFY(installed);
                    const auto token=*installed.value();
                    const auto cmd=[&](Action action,Arm arm=Arm::without_intervention){
                        InterventionTransportRequest req;req.action=action;req.arm=arm;
                        return Access::command(*service,state,token,req);
                    };
                    const auto read=[&]{return service->intervention_snapshot_if_owned(token);};
                    QVERIFY(read()&&read().value()->transport.state==core::PlaybackState::STOPPED);
                    QVERIFY(!cmd(Action::SET_LOOP)&&!cmd(Action::PAUSE));
                    QVERIFY(cmd(Action::PLAY));
                    QVERIFY(read()&&read().value()->transport.state==core::PlaybackState::PLAYING&&
                        !read().value()->consumed_arm);
                    QVERIFY(!Access::advance(*service,state,token,0U));
                    QVERIFY(Access::advance(*service,state,token,1U));
                    QVERIFY(read()&&read().value()->consumed_arm==Arm::without_intervention);
                    QVERIFY(cmd(Action::PAUSE));
                    const auto clock=state->consumed_frames.load();
                    QVERIFY(!Access::advance(*service,state,token,1U));
                    QCOMPARE(state->consumed_frames.load(),clock);
                    QVERIFY(read()&&read().value()->transport.state==core::PlaybackState::PAUSED);
                    QVERIFY(cmd(Action::PLAY));
                    if(loopMode){
                        QVERIFY(Access::advance(*service,state,token,32U));
                        QVERIFY(read()&&read().value()->consumed_arm==Arm::with_intervention);
                        QVERIFY(Access::advance(*service,state,token,32U));
                        QVERIFY(read()&&read().value()->consumed_arm==Arm::without_intervention);
                    }else{
                        QVERIFY(Access::advance(*service,state,token,31U));
                        QVERIFY(read()&&read().value()->transport.state==core::PlaybackState::STOPPED&&
                            read().value()->without_consumed);
                        QVERIFY(cmd(Action::TOGGLE_ARM,Arm::with_intervention));
                        QVERIFY(cmd(Action::PLAY));
                        QVERIFY(Access::advance(*service,state,token,32U));
                        QVERIFY(read()&&read().value()->with_consumed&&read().value()->without_consumed);
                    }
                    QVERIFY(cmd(Action::STOP));
                    a.reset();b.reset();
                    QVERIFY(!wa.expired()&&!wb.expired());
                    InterventionTransportRequest retire;retire.action=Action::RETIRE;
                    QVERIFY(service->control_intervention_if_owned(token,retire));
                    QVERIFY(wa.expired()&&wb.expired());
                    QVERIFY(!cmd(Action::PLAY));
                    QVERIFY(!Access::advance(*service,state,token,1U));
                    QVERIFY(service->snapshot()&&service->snapshot().value()->state==core::PlaybackState::NO_SOURCE);
                    qInfo("AH_ACTIVE_QUALIFICATION_PASS rate=%d channels=%d encoding=%d loop=%d",
                        rate,layout==audio::ChannelLayout::MONO_C?1:2,static_cast<int>(encoding),loopMode?1:0);
                }
                QCOMPARE(state->candidates.load(),2U);
                QCOMPARE(state->pauses.load(),2U);
                QCOMPARE(state->resumes.load(),2U);
            }
        }
    }
}

void PcmPlaybackTest::interventionActiveQualificationRevocation()
{
    using namespace platform::windows;
    using Access=internal::StoppedPairQualificationAccess;
    using Arm=core::AlternatingLoopClock::Arm;
    using Action=InterventionTransportAction;
    const auto state=std::make_shared<internal::StoppedPairQualification>(InterventionDeviceEncoding::ieee_f32,true);
    auto service=Access::make(state);
    QVERIFY(service);
    const auto crop=*core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{32}).value();
    for(const bool endpointLoss:{false,true}){
        auto a=stopped_native_buffer(48000,audio::ChannelLayout::STEREO_LR);
        auto b=stopped_native_buffer(48000,audio::ChannelLayout::STEREO_LR);
        const std::weak_ptr<const void> wa=a,wb=b;
        const auto dry=service->preflight_intervention_pair(a->view(),b->view(),a,b,
            crop,Arm::without_intervention,true,.5,true);
        QVERIFY(dry);
        const auto p=service->probe_stopped_intervention_endpoint(*dry.value(),a->view().format(),.5);
        QVERIFY(p);
        const auto installed=Access::install_active(*service,state,a->view(),b->view(),a,b,
            crop,Arm::without_intervention,true,.5,*p.value());
        QVERIFY(installed);
        const auto token=*installed.value();
        InterventionTransportRequest play;play.action=Action::PLAY;
        InterventionTransportRequest retire;retire.action=Action::RETIRE;
        QVERIFY(Access::command(*service,state,token,play));
        QVERIFY(Access::advance(*service,state,token,2U));
        a.reset();b.reset();
        state->refuse_stop=true;
        if(endpointLoss)state->endpoint_current=false;
        else state->command_authority=false;
        QVERIFY(!Access::advance(*service,state,token,1U));
        QVERIFY(!service->intervention_snapshot_if_owned(token));
        state->endpoint_current=true;state->command_authority=true;
        QVERIFY(!Access::command(*service,state,token,play));
        QVERIFY(!Access::advance(*service,state,token,1U));
        QVERIFY(!service->control_intervention_if_owned(token,retire));
        QVERIFY(!wa.expired()&&!wb.expired());
        state->refuse_stop=false;
        QVERIFY(service->control_intervention_if_owned(token,retire));
        QVERIFY(wa.expired()&&wb.expired());
        QVERIFY(!Access::command(*service,state,token,play));
        QCOMPARE(state->queued_frames.load(),0U);
    }
    QCOMPARE(state->candidates.load(),2U);
}

void PcmPlaybackTest::interventionActiveQualificationPolicyBoundary()
{
    using namespace platform::windows;
    using Access=internal::StoppedPairQualificationAccess;
    using Arm=core::AlternatingLoopClock::Arm;
    using Action=InterventionTransportAction;
    auto state=std::make_shared<internal::StoppedPairQualification>(InterventionDeviceEncoding::ieee_f32,true);
    auto service=Access::make(state);
    auto a=stopped_native_buffer(48000,audio::ChannelLayout::STEREO_LR);
    QVERIFY(service);
    const auto crop=*core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{32}).value();
    const auto dry=service->preflight_intervention_pair(a->view(),a->view(),a,a,
        crop,Arm::without_intervention,false,.5,true);
    QVERIFY(dry);
    const auto plan=service->probe_stopped_intervention_endpoint(*dry.value(),a->view().format(),.5);
    QVERIFY(plan);
    const auto installed=Access::install_active(*service,state,a->view(),a->view(),a,a,
        crop,Arm::without_intervention,false,.5,*plan.value());
    QVERIFY(installed);
    const auto token=*installed.value();
    const auto command=[&](Action action,Arm arm=Arm::without_intervention,bool automatic=false){
        InterventionTransportRequest req;req.action=action;req.arm=arm;req.automatic=automatic;
        return Access::command(*service,state,token,req);
    };
    const auto read=[&]{return service->intervention_snapshot_if_owned(token);};
    QVERIFY(command(Action::PLAY));
    QVERIFY(!command(Action::TOGGLE_ARM,Arm::with_intervention));
    QVERIFY(Access::advance(*service,state,token,1U));
    QVERIFY(read()&&read().value()->consumed_arm==Arm::without_intervention);
    const auto queued=state->queued_frames.load(),consumed=state->consumed_frames.load();
    QVERIFY(queued>0U);
    QVERIFY(command(Action::TOGGLE_ARM,Arm::with_intervention));
    QCOMPARE(state->queued_frames.load(),queued);
    QCOMPARE(state->consumed_frames.load(),consumed);
    QVERIFY(read()&&read().value()->consumed_arm==Arm::without_intervention&&read().value()->policy_pending);
    QVERIFY(!command(Action::TOGGLE_ARM,Arm::with_intervention));
    QVERIFY(Access::advance(*service,state,token,queued));
    QVERIFY(read()&&read().value()->consumed_arm==Arm::without_intervention);
    QVERIFY(Access::advance(*service,state,token,1U));
    QVERIFY(read()&&read().value()->consumed_arm==Arm::with_intervention&&!read().value()->policy_pending);
    QVERIFY(command(Action::SET_AUTOMATIC,Arm::with_intervention,true));
    QVERIFY(command(Action::STOP));
    InterventionTransportRequest retire;retire.action=Action::RETIRE;
    QVERIFY(service->control_intervention_if_owned(token,retire));
}

void PcmPlaybackTest::interventionWorkerRejectsUnownedCommandsWithoutDevice()
{
    using namespace platform::windows;
    WindowsAudioPlaybackService service;
    const auto before=service.snapshot();
    QVERIFY(before);
    QVERIFY(before.value()->state==core::PlaybackState::NO_SOURCE);
    for(const auto action:{InterventionTransportAction::PLAY,InterventionTransportAction::PAUSE,
        InterventionTransportAction::STOP,InterventionTransportAction::SEEK,
        InterventionTransportAction::SET_LOOP,InterventionTransportAction::SET_POLICY,
        InterventionTransportAction::SET_AUTOMATIC,InterventionTransportAction::TOGGLE_ARM,
        InterventionTransportAction::RETIRE}){
        QVERIFY(internal::intervention_installation_command_allowed(false,action));
        QCOMPARE(internal::intervention_installation_command_allowed(true,action),
            action==InterventionTransportAction::RETIRE);
        InterventionTransportRequest request;
        request.action=action;
        QVERIFY(!service.control_intervention_if_owned(0,request));
        QVERIFY(!service.control_intervention_if_owned(1,request));
    }
    QVERIFY(!internal::intervention_installation_command_allowed(true,
        static_cast<InterventionTransportAction>(255)));
    QVERIFY(!service.intervention_snapshot_if_owned(0));
    QVERIFY(!service.intervention_snapshot_if_owned(1));
    // Identity equality is exact for every independently protected field.
    // These synthetic descriptors never install or authorize a device.
    const InterventionDeviceBinding binding{42,"endpoint-a",48000,44100,1,
        InterventionDeviceEncoding::ieee_f32,0.5};
    QVERIFY(binding.well_formed());
    QVERIFY(binding==binding);
    // A plausible descriptor, or a stale/empty token, cannot manufacture
    // a retired witness on the actual serialized service.
    QVERIFY(!service.revalidate_retired_intervention_device(binding));
    QVERIFY(!service.revalidate_retired_intervention_device(InterventionDeviceBinding{}));
    InterventionTransportRequest retire;
    retire.action=InterventionTransportAction::RETIRE;
    QVERIFY(!service.control_intervention_if_owned(binding.installation,retire));
    QVERIFY(!service.revalidate_retired_intervention_device(binding));
    auto changed=binding;changed.installation=43;QVERIFY(changed!=binding);
    changed=binding;changed.opaque_endpoint_id="endpoint-b";QVERIFY(changed!=binding);
    changed=binding;changed.preferred_rate_hz=96000;QVERIFY(changed!=binding);
    changed=binding;changed.device_rate_hz=48000;QVERIFY(changed!=binding);
    changed=binding;changed.channels=2;QVERIFY(changed!=binding);
    changed=binding;changed.encoding=InterventionDeviceEncoding::pcm_s16;QVERIFY(changed!=binding);
    changed=binding;changed.common_gain=0.25;QVERIFY(changed!=binding);
    changed=binding;changed.installation=0;QVERIFY(!changed.well_formed());
    changed=binding;changed.opaque_endpoint_id.clear();QVERIFY(!changed.well_formed());
    changed=binding;changed.preferred_rate_hz=0;QVERIFY(!changed.well_formed());
    changed=binding;changed.device_rate_hz=0;QVERIFY(!changed.well_formed());
    changed=binding;changed.channels=3;QVERIFY(!changed.well_formed());
    changed=binding;changed.encoding=static_cast<InterventionDeviceEncoding>(255);QVERIFY(!changed.well_formed());
    changed=binding;changed.common_gain=0.0;QVERIFY(!changed.well_formed());
    changed=binding;changed.common_gain=1.5;QVERIFY(!changed.well_formed());
    const auto owner=std::make_shared<audio::AudioBuffer>(partial_buffer());
    const auto loop=*core::FrameRange::create(core::FrameIndex{100},core::FrameIndex{108}).value();
    QVERIFY(!service.prepare_intervention_pair(owner->view(),owner->view(),owner,owner,
        loop,core::AlternatingLoopClock::Arm::with_intervention));
    const auto after=service.snapshot();
    QVERIFY(after);
    QVERIFY(*before.value()==*after.value());
    QVERIFY(service.clear());
    QVERIFY(!service.revalidate_retired_intervention_device(binding));
}

void PcmPlaybackTest::borrowedPartialTimelineAndLoopUseTheExistingEngine()
{
    auto buffer = partial_buffer();
    PlaybackEngine engine;
    auto output = std::make_unique<RecordingOutput>();
    auto* observed = output.get();
    QVERIFY(engine.install_pcm_candidate(
        buffer.view(), std::move(output), DeviceSampleFormat::IEEE_F32));
    auto initial = engine.snapshot();
    QVERIFY(initial);
    QCOMPARE(initial.value()->position.value(), std::int64_t{100});
    QCOMPARE(initial.value()->duration->value(), std::int64_t{108});
    QVERIFY(!engine.seek(core::FrameIndex{99}));
    QVERIFY(engine.seek(core::FrameIndex{102}));
    const auto loop = *core::FrameRange::create(
        core::FrameIndex{102}, core::FrameIndex{106}).value();
    QVERIFY(engine.set_loop(loop));
    QVERIFY(engine.play());
    QVERIFY(observed->history().size() >= sizeof(float));
    QCOMPARE(first_float(observed->history()), 3.0F / 16.0F);
    observed->processed_ = 2;
    engine.tick();
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{104});
    QVERIFY(engine.pause());
    QVERIFY(engine.play());
    QVERIFY(engine.stop());
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{100});
}

void PcmPlaybackTest::clearBeforeOwnerDestructionLeavesNoBorrowedInput()
{
    PlaybackEngine engine;
    {
        auto buffer = partial_buffer();
        QVERIFY(engine.install_pcm_candidate(
            buffer.view(), std::make_unique<RecordingOutput>(),
            DeviceSampleFormat::IEEE_F32));
        QVERIFY(engine.clear());
    }
    auto snapshot = engine.snapshot();
    QVERIFY(snapshot);
    QCOMPARE(snapshot.value()->state, core::PlaybackState::NO_SOURCE);
    QVERIFY(!engine.play());
}

void PcmPlaybackTest::repeatedWavAndPcmReplacementUsesOneEngine()
{
    using namespace wav_support;
    const auto wav = make_wav(
        1U, 16U, 1U, 48'000U,
        pcm_payload(std::vector<std::int64_t>{0, 1024, -1024, 2048}, 16U));
    auto first = audio::WavReader::open(
        memory_reader(wav, std::make_shared<ReaderControl>()));
    QVERIFY(first);
    PlaybackEngine engine;
    QVERIFY(engine.install_candidate(
        std::move(*first.value()), std::make_unique<RecordingOutput>(),
        DeviceSampleFormat::IEEE_F32, std::nullopt));
    QCOMPARE(engine.snapshot().value()->duration->value(), std::int64_t{4});

    auto pcm = partial_buffer();
    QVERIFY(engine.install_pcm_candidate(
        pcm.view(), std::make_unique<RecordingOutput>(),
        DeviceSampleFormat::IEEE_F32));
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{100});
    QCOMPARE(engine.snapshot().value()->duration->value(), std::int64_t{108});

    auto second = audio::WavReader::open(
        memory_reader(wav, std::make_shared<ReaderControl>()));
    QVERIFY(second);
    QVERIFY(engine.install_candidate(
        std::move(*second.value()), std::make_unique<RecordingOutput>(),
        DeviceSampleFormat::IEEE_F32, std::nullopt));
    QCOMPARE(engine.snapshot().value()->position.value(), std::int64_t{0});
    QCOMPARE(engine.snapshot().value()->duration->value(), std::int64_t{4});
}

void PcmPlaybackTest::wavAndPcmBackingsShareExactAndPairedRatePaths()
{
    using namespace wav_support;
    constexpr std::int64_t kFrames = 257;
    std::vector<std::int64_t> sampleCodes;
    sampleCodes.reserve(static_cast<std::size_t>(kFrames * 2));
    for (std::int64_t frame = 0; frame < kFrames; ++frame) {
        sampleCodes.push_back(((frame * 257) % 30'000) - 15'000);
        sampleCodes.push_back(15'000 - ((frame * 193) % 30'000));
    }

    for (const auto inputRate : {44'100, 48'000}) {
        const auto pairedRate = inputRate == 44'100 ? 48'000 : 44'100;
        const auto wav = make_wav(
            1U, 16U, 2U, static_cast<std::uint32_t>(inputRate),
            pcm_payload(sampleCodes, 16U));

        auto canonicalReader = audio::WavReader::open(
            memory_reader(wav, std::make_shared<ReaderControl>()));
        QVERIFY(canonicalReader);
        auto source = audio::AudioBuffer::create(
            (*canonicalReader.value())->info().audio_format(),
            audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},
            (*canonicalReader.value())->info().frame_count());
        QVERIFY(source);
        auto decoded = (*canonicalReader.value())->read_frames(
            core::FrameIndex{0}, source.value()->mutable_view());
        QVERIFY(decoded);
        QCOMPARE(decoded.value()->value(), kFrames);

        for (const auto outputRate : {inputRate, pairedRate}) {
            const bool paired = outputRate != inputRate;
            auto selected = platform::windows::internal::select_device_format(
                source.value()->view().format(),
                !paired,
                false,
                paired,
                false);
            QVERIFY(selected);
            QCOMPARE(selected.value()->sampleRateHz, outputRate);
            QCOMPARE(selected.value()->srcApplied, paired);

            auto makeAdapter = [&]()
                -> core::Result<audio::PlaybackSampleRateAdapter> {
                auto rate = core::SampleRate::create(outputRate);
                if (!rate) {
                    return core::Result<audio::PlaybackSampleRateAdapter>::failure(
                        *rate.error());
                }
                return audio::PlaybackSampleRateAdapter::create(
                    audio::PlaybackRateSpec{
                        source.value()->view().format().sample_rate(),
                        *rate.value(),
                        source.value()->view().format().channel_layout(),
                        source.value()->view().frame_count(),
                    });
            };

            std::optional<audio::PlaybackSampleRateAdapter> wavAdapter;
            std::int64_t expectedFrames = kFrames;
            if (paired) {
                auto adapter = makeAdapter();
                QVERIFY(adapter);
                expectedFrames = adapter.value()->output_frame_count().value();
                wavAdapter.emplace(std::move(*adapter.value()));
            }
            auto wavReader = audio::WavReader::open(
                memory_reader(wav, std::make_shared<ReaderControl>()));
            QVERIFY(wavReader);
            PlaybackEngine wavEngine;
            auto wavOutput = std::make_unique<RecordingOutput>();
            auto* wavObserved = wavOutput.get();
            QVERIFY(wavEngine.install_candidate(
                std::move(*wavReader.value()),
                std::move(wavOutput),
                selected.value()->sampleFormat,
                std::move(wavAdapter)));
            QVERIFY(wavEngine.play());
            const auto wavHistory = wavObserved->history();

            std::optional<audio::PlaybackSampleRateAdapter> pcmAdapter;
            if (paired) {
                auto adapter = makeAdapter();
                QVERIFY(adapter);
                pcmAdapter.emplace(std::move(*adapter.value()));
            }
            PlaybackEngine pcmEngine;
            auto pcmOutput = std::make_unique<RecordingOutput>();
            auto* pcmObserved = pcmOutput.get();
            QVERIFY(pcmEngine.install_pcm_candidate(
                source.value()->view(),
                std::move(pcmOutput),
                selected.value()->sampleFormat,
                std::move(pcmAdapter)));
            QVERIFY(pcmEngine.play());
            const auto pcmHistory = pcmObserved->history();

            const auto expectedBytes = static_cast<std::size_t>(
                expectedFrames * 2 * static_cast<std::int64_t>(sizeof(float)));
            QCOMPARE(wavHistory.size(), expectedBytes);
            QCOMPARE(pcmHistory.size(), expectedBytes);
            QVERIFY(wavHistory == pcmHistory);
        }
    }
}

void PcmPlaybackTest::tenSecondSourceMaintainsOutputRateDuration_data()
{
    QTest::addColumn<int>("inputRate");
    QTest::addColumn<int>("outputRate");
    QTest::newRow("44100-to-48000") << 44'100 << 48'000;
    QTest::newRow("48000-exact") << 48'000 << 48'000;
}

void PcmPlaybackTest::tenSecondSourceMaintainsOutputRateDuration()
{
    QFETCH(int, inputRate);
    QFETCH(int, outputRate);
    auto rate = core::SampleRate::create(inputRate);
    QVERIFY(rate);
    auto format = audio::AudioFormat::create(
        *rate.value(), audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);
    auto count = core::FrameCount::create(10LL * inputRate);
    QVERIFY(count);
    auto source = audio::AudioBuffer::create(
        *format.value(), audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0}, *count.value());
    QVERIFY(source);
    std::optional<audio::PlaybackSampleRateAdapter> adapter;
    if (inputRate != outputRate) {
        auto pairedRate = core::SampleRate::create(outputRate);
        QVERIFY(pairedRate);
        auto created = audio::PlaybackSampleRateAdapter::create(
            audio::PlaybackRateSpec{
                *rate.value(), *pairedRate.value(),
                audio::ChannelLayout::STEREO_LR, *count.value()});
        QVERIFY(created);
        adapter.emplace(std::move(*created.value()));
    }
    PlaybackEngine engine;
    auto output = std::make_unique<RecordingOutput>();
    auto* observed = output.get();
    QVERIFY(engine.install_pcm_candidate(
        source.value()->view(), std::move(output),
        DeviceSampleFormat::IEEE_F32, std::move(adapter)));
    QElapsedTimer elapsed;
    elapsed.start();
    QVERIFY(engine.play());
    constexpr std::int64_t kExpectedOutputFrames = 480'000;
    for (int tick = 0; tick < 2'000; ++tick) {
        observed->drain();
        engine.tick();
        if (engine.snapshot().value()->state == core::PlaybackState::STOPPED) {
            break;
        }
    }
    qInfo("PLAYBACK_TIMING input=%d output=%d generated_frames=%lld elapsed_ms=%lld",
          inputRate, outputRate,
          static_cast<long long>(observed->processed_),
          static_cast<long long>(elapsed.elapsed()));
    QCOMPARE(observed->processed_, kExpectedOutputFrames);
    QCOMPARE(engine.snapshot().value()->position.value(),
             std::int64_t{10LL * inputRate});
    // Allow bounded host scheduling overhead in the offline throughput check;
    // the opt-in device probe separately checks eight-second wall-clock progress.
    QVERIFY2(elapsed.elapsed() < 12'000,
             "Playback preparation must stay near real-time for ten seconds of output.");
}

void PcmPlaybackTest::realDeviceTenSecondRateProbe_data()
{
    QTest::addColumn<int>("inputRate");
    QTest::newRow("44100") << 44'100;
    QTest::newRow("48000") << 48'000;
}

void PcmPlaybackTest::realDeviceTenSecondRateProbe()
{
    if (qEnvironmentVariableIsEmpty("RGSML_REAL_DEVICE_TIMING")) {
        QSKIP("Opt-in real-device timing probe; set RGSML_REAL_DEVICE_TIMING=1.");
    }
    QFETCH(int, inputRate);
    auto rate = core::SampleRate::create(inputRate);
    QVERIFY(rate);
    auto format = audio::AudioFormat::create(
        *rate.value(), audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);
    auto count = core::FrameCount::create(10LL * inputRate);
    QVERIFY(count);
    auto source = audio::AudioBuffer::create(
        *format.value(), audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0}, *count.value());
    QVERIFY(source);
    platform::windows::WindowsAudioPlaybackService service;
    QVERIFY(service.prepare_pcm(source.value()->view()));
    QVERIFY(service.play());
    QTest::qWait(8'000);
    auto snapshot = service.snapshot();
    QVERIFY(snapshot);
    qInfo("REAL_DEVICE_TIMING input=%d source_frame=%lld after_ms=8000",
          inputRate,
          static_cast<long long>(snapshot.value()->position.value()));
    QCOMPARE(snapshot.value()->state, core::PlaybackState::PLAYING);
    QVERIFY(snapshot.value()->position.value() >= 7LL * inputRate);
    QVERIFY(snapshot.value()->position.value() <= 9LL * inputRate);
    QVERIFY(service.stop());
    QVERIFY(service.clear());
}

}  // namespace rgsml::tests

QTEST_GUILESS_MAIN(rgsml::tests::PcmPlaybackTest)

#include "test_pcm_playback.moc"
