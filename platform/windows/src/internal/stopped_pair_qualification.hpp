#pragma once
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>
#include <atomic>

namespace rgsml::platform::windows::internal {
// Isolated STOPPED qualification only. No QAudioDevice, QAudioSink,
// production registration, audible command, or physical endpoint receipt.
struct StoppedPairQualification final {
    explicit StoppedPairQualification(InterventionDeviceEncoding e,bool active=false):encoding(e),active_capable(active){}
    const InterventionDeviceEncoding encoding;
    const bool active_capable; // immutable at construction; never physical audio
    std::atomic<bool> command_authority{true};
    std::atomic<std::uint64_t> queued_frames{0},consumed_frames{0};
    std::atomic<unsigned> pauses{0},resumes{0};
    std::atomic<bool> endpoint_current{true};
    std::atomic<bool> refuse_stop{false};
    std::atomic<unsigned> candidates{0},starts{0},enqueues{0},stops{0};
};
class StoppedPairQualificationAccess final {
public:
    [[nodiscard]] static core::Result<std::uint64_t> install_active(
        WindowsAudioPlaybackService& service,const std::shared_ptr<StoppedPairQualification>& permit,
        audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
        std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,const InterventionStoppedEndpointPlan& expected){
        return service.prepare_active_qualification(permit,withIntervention,withoutIntervention,
            std::move(withLifetime),std::move(withoutLifetime),loop,initial,automatic,commonGain,expected);
    }
    [[nodiscard]] static core::Status command(WindowsAudioPlaybackService& service,
        const std::shared_ptr<StoppedPairQualification>& permit,std::uint64_t token,
        InterventionTransportRequest request){
        return service.control_active_qualification(permit,token,request);
    }
    [[nodiscard]] static core::Status advance(WindowsAudioPlaybackService& service,
        const std::shared_ptr<StoppedPairQualification>& permit,std::uint64_t token,std::uint64_t frames){
        return service.advance_active_qualification(permit,token,frames);
    }
    [[nodiscard]] static std::unique_ptr<WindowsAudioPlaybackService> make(
        std::shared_ptr<StoppedPairQualification> state){
        if(!state)return {};
        return std::unique_ptr<WindowsAudioPlaybackService>(
            new WindowsAudioPlaybackService(std::move(state)));
    }
};
}
