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
    [[nodiscard]] static std::unique_ptr<WindowsAudioPlaybackService> make(
        std::shared_ptr<StoppedPairQualification> state){
        if(!state)return {};
        return std::unique_ptr<WindowsAudioPlaybackService>(
            new WindowsAudioPlaybackService(std::move(state)));
    }
};
}
