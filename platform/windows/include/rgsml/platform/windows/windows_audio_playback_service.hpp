#pragma once

#include <rgsml/audio/audio_buffer_view.hpp>
#include <rgsml/audio/monitoring_frame_map.hpp>
#include <rgsml/audio/monitoring_rate_memory_advisor.hpp>
#include <rgsml/core/audio_playback_service.hpp>
#include <rgsml/core/alternating_loop_clock.hpp>
#include <rgsml/platform/windows/windows_consumed_output_prefix.hpp>

#include <array>
#include <atomic>
#include <memory>
#include <limits>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace rgsml::analysis {
class LiveSpectrumAnalyzer;
}
namespace rgsml::audio {
struct MonitoringPcmCandidate;
}

namespace rgsml::app::internal { class RpPrivateWindowsStoppedReview; }

namespace rgsml::platform::windows {
namespace internal { struct StoppedPairQualification; class StoppedPairQualificationAccess; }

// PRIVATE monitor commands use MASTER coordinates; one explicit operation
// includes owner checking on the Windows audio worker thread. These are not
// SOURCE commands and never grant M17 RealizationId/M16 LIVE authority.
enum class MonitoringTransportAction {
    PLAY,PAUSE,STOP,SEEK_MASTER,SET_MASTER_LOOP
};
struct MonitoringTransportRequest {
    MonitoringTransportAction action{MonitoringTransportAction::STOP};
    core::FrameIndex master_frame{0};
    std::optional<core::FrameRange> master_loop;
};

// Captured exclusively on the Qt/Windows owner thread. The background FIR
// converter may use these immutable scalar/byte fields but MUST NOT read
// QMediaDevices, device preferences, QObjects or OS memory from that thread.
struct MonitoringAsyncDevicePlan final {
    core::SampleRate device_rate;
    std::string opaque_endpoint_id;
};

// Private paired intervention route. Token is issued by the serialized
// service on each installation, not by QML; never a RealizationId.
enum class InterventionTransportAction {
    PLAY,PAUSE,STOP,SEEK,SET_LOOP,SET_POLICY,SET_AUTOMATIC,TOGGLE_ARM,RETIRE
};
struct InterventionTransportRequest final {
    InterventionTransportAction action{InterventionTransportAction::STOP};
    core::FrameIndex frame{0};
    std::optional<core::FrameRange> loop;
    bool automatic{true};
    core::AlternatingLoopClock::Arm arm{core::AlternatingLoopClock::Arm::with_intervention};
};
// Actual negotiated, private finite A/B route identity. This is a
// software endpoint/format observation, never physical DC protection.
enum class InterventionDeviceEncoding : std::uint8_t { pcm_s16, ieee_f32 };
struct InterventionDeviceBinding final {
    std::uint64_t installation{};
    std::string opaque_endpoint_id;
    int preferred_rate_hz{}, device_rate_hz{}, channels{};
    InterventionDeviceEncoding encoding{InterventionDeviceEncoding::pcm_s16};
    double common_gain{};
    bool qualification_only{false}; // never a physical endpoint observation
    bool operator==(const InterventionDeviceBinding&)const=default;
    [[nodiscard]] bool well_formed()const noexcept{
        return installation!=0&&!opaque_endpoint_id.empty()&&preferred_rate_hz>0&&device_rate_hz>0&&
            (channels==1||channels==2)&&common_gain>0.0&&common_gain<=1.0&&
            (encoding==InterventionDeviceEncoding::pcm_s16||encoding==InterventionDeviceEncoding::ieee_f32);
    }
};
struct InterventionTransportSnapshot final {
    core::PlaybackSnapshot transport;
    std::optional<core::AlternatingLoopClock::Arm> consumed_arm;
    bool automatic;
    bool policy_pending{false};
    bool with_consumed{false},without_consumed{false};
    std::optional<core::AlternatingLoopClock::Arm> selected_finite_arm;
    std::optional<InterventionDeviceBinding> finite_device{};
    // Opt-in protected loop observation; never a finite/consent receipt.
    std::optional<InterventionDeviceBinding> protected_loop_device{};
};

// Read-only software observation of the empty worker and its last issued
// pair serial. Not a device negotiation, install token or play permit.
struct InterventionParkedReadback final {
    core::PlaybackSnapshot transport;
    std::uint64_t last_installation{};
    bool operator==(const InterventionParkedReadback&)const=default;
};

// Read-only negotiated native endpoint before installation, stamped with
// the exact parked worker observation. No queue, token or PLAY authority.
struct InterventionStoppedEndpointPlan final {
    InterventionParkedReadback parked;
    std::string opaque_endpoint_id;
    int preferred_rate_hz{},native_rate_hz{},channels{};
    InterventionDeviceEncoding encoding{InterventionDeviceEncoding::pcm_s16};
    double common_gain{};
    bool qualification_only{false};
    bool operator==(const InterventionStoppedEndpointPlan&)const=default;
    [[nodiscard]] bool well_formed()const noexcept{
        return !opaque_endpoint_id.empty()&&preferred_rate_hz>0&&native_rate_hz>0&&
            (channels==1||channels==2)&&common_gain>0.0&&common_gain<=1.0&&
            (encoding==InterventionDeviceEncoding::pcm_s16||encoding==InterventionDeviceEncoding::ieee_f32);
    }
    [[nodiscard]] bool matches(const InterventionDeviceBinding& d)const noexcept{
        return well_formed()&&d.well_formed()&&
            parked.last_installation!=(std::numeric_limits<std::uint64_t>::max)()&&
            d.installation==parked.last_installation+1U&&d.opaque_endpoint_id==opaque_endpoint_id&&
            d.preferred_rate_hz==preferred_rate_hz&&d.device_rate_hz==native_rate_hz&&
            d.channels==channels&&d.encoding==encoding&&d.common_gain==common_gain&&
            d.qualification_only==qualification_only;
    }
};

namespace internal {
// The same non-audible lifetime predicate is used by the native worker
// and its deterministic tests. It cannot issue an installation permit.
struct NativePairPrerequisites final {
    enum Index : std::size_t {
        chain_owner, transport_generation, transport_grant, preflight_generation,
        pair_generation, prefix_generation, render_grant, review_grant, count
    };
    using Weak=std::weak_ptr<const void>;
    std::array<Weak,count> leases{};
    [[nodiscard]] static bool same_owner(const Weak& a,const Weak& b)noexcept{
        return !a.owner_before(b)&&!b.owner_before(a);
    }
    [[nodiscard]] bool live()const noexcept{
        for(const auto& lease:leases)if(lease.expired())return false;
        return true;
    }
    [[nodiscard]] bool independent_external(const Weak& external)const noexcept{
        if(external.expired())return false;
        for(const auto& lease:leases)if(same_owner(lease,external))return false;
        return true;
    }
};
// Monotonic software revocation. A retained strong identity cannot keep
// a revoked decision live. Consumers receive only a const latch.
class NativeRevocationLatch final {
public:
    [[nodiscard]] bool live()const noexcept{return !revoked_.load(std::memory_order_acquire);}
    void revoke()noexcept{revoked_.store(true,std::memory_order_release);}
private:
    std::atomic<bool> revoked_{false};
};
// Four independent weak identities: two external issuers and two
// per-observation grants. This is a predicate, never an authority issuer.
struct NativeExternalIdentities final {
    using Weak=NativePairPrerequisites::Weak;
    Weak protection, audition, protection_issuer, audition_issuer;
    using Latch=std::shared_ptr<const NativeRevocationLatch>;
    Latch protection_validity{},audition_validity{},composition_validity{};
    [[nodiscard]] bool decisions_live()const noexcept{
        return (!protection_validity||protection_validity->live())&&
            (!audition_validity||audition_validity->live())&&
            (!composition_validity||composition_validity->live());
    }
    // Raw envelopes remain useful for software diagnostics, but a native
    // installation requires all three independently revocable decisions.
    [[nodiscard]] bool complete_validity()const noexcept{
        return protection_validity&&audition_validity&&composition_validity&&decisions_live();
    }
    [[nodiscard]] std::array<Weak,4> leases()const noexcept{
        return {protection,audition,protection_issuer,audition_issuer};
    }
    [[nodiscard]] bool independent()const noexcept{
        if(!decisions_live())return false;
        const auto all=leases();
        for(std::size_t i=0;i<all.size();++i){
            if(all[i].expired())return false;
            for(std::size_t j=0;j<i;++j)
                if(NativePairPrerequisites::same_owner(all[i],all[j]))return false;
        }
        return decisions_live();
    }
    [[nodiscard]] bool native_eligible()const noexcept{
        if(!complete_validity()||!independent())return false;
        const std::array<Weak,3> validity{protection_validity,audition_validity,composition_validity};
        const auto all=leases();
        for(std::size_t i=0;i<validity.size();++i){
            for(const auto& lease:all)
                if(NativePairPrerequisites::same_owner(validity[i],lease))return false;
            for(std::size_t j=0;j<i;++j)
                if(NativePairPrerequisites::same_owner(validity[i],validity[j]))return false;
        }
        return decisions_live();
    }
    [[nodiscard]] bool matches(const NativeExternalIdentities& other)const noexcept{
        if(!independent()||!other.independent())return false;
        const auto same_latch=[](const Latch& a,const Latch& b){
            return a==b&&!a.owner_before(b)&&!b.owner_before(a);
        };
        if(!same_latch(protection_validity,other.protection_validity)||
           !same_latch(audition_validity,other.audition_validity)||
           !same_latch(composition_validity,other.composition_validity))return false;
        const auto a=leases(),b=other.leases();
        for(std::size_t i=0;i<a.size();++i)
            if(!NativePairPrerequisites::same_owner(a[i],b[i]))return false;
        return decisions_live()&&other.decisions_live();
    }
};
// Testable non-issuing lifetime state shared by the actual native
// permit. No endpoint, PCM, worker token, or play command is exposed.
class NativePairLifetime final {
public:
    using Weak=NativePairPrerequisites::Weak;
    NativePairLifetime(Weak protection,Weak audition,NativePairPrerequisites prerequisites)
        :protection_(std::move(protection)),audition_(std::move(audition)),
         prerequisites_(std::move(prerequisites)){}
    [[nodiscard]] static bool independent(const Weak& protection,const Weak& audition)noexcept{
        return !protection.expired()&&!audition.expired()&&
            !NativePairPrerequisites::same_owner(protection,audition);
    }
    [[nodiscard]] bool live()const noexcept{
        return !revoked_.load(std::memory_order_acquire)&&independent(protection_,audition_)&&
            prerequisites_.live()&&prerequisites_.independent_external(protection_)&&
            prerequisites_.independent_external(audition_);
    }
    [[nodiscard]] bool matches_external(const Weak& protection,const Weak& audition)const noexcept{
        return live()&&independent(protection,audition)&&
            NativePairPrerequisites::same_owner(protection_,protection)&&
            NativePairPrerequisites::same_owner(audition_,audition);
    }
    void revoke()noexcept{revoked_.store(true,std::memory_order_release);}
private:
    const Weak protection_,audition_;
    const NativePairPrerequisites prerequisites_;
    std::atomic<bool> revoked_{false};
};
// Private capability for a fresh native-endpoint review installation.
// The two grants must come from independent external authorities. No
// issuer is registered in Product and the permit never represents repair
// consent or proof of analog protection/acoustic playback.
class NativePairAuthority final {
public:
    NativePairAuthority(const NativePairAuthority&)=delete;
    NativePairAuthority& operator=(const NativePairAuthority&)=delete;
    [[nodiscard]] const InterventionStoppedEndpointPlan& plan()const noexcept{return plan_;}
    [[nodiscard]] bool geometry_matches(const std::optional<core::FrameRange>& loop,
        core::AlternatingLoopClock::Arm initial,bool automatic,bool protectedLoop)const noexcept{
        return loop==loop_&&protectedLoop==loop_.has_value()&&automatic==loop_.has_value()&&
            initial==core::AlternatingLoopClock::Arm::without_intervention;
    }
    [[nodiscard]] static bool independent(const std::weak_ptr<const void>& protection,
        const std::weak_ptr<const void>& audition)noexcept{
        return NativePairLifetime::independent(protection,audition);
    }
    [[nodiscard]] bool live()const noexcept{
        return plan_.well_formed()&&!plan_.qualification_only&&external_.native_eligible()&&
            lifetime_.live()&&issuerLifetime_.live();
    }
    [[nodiscard]] bool matches_external(const NativeExternalIdentities& external)const noexcept{
        return live()&&external.native_eligible()&&external_.matches(external);
    }
    void revoke()noexcept{lifetime_.revoke();}
private:
    friend class rgsml::app::internal::RpPrivateWindowsStoppedReview;
    NativePairAuthority(InterventionStoppedEndpointPlan plan,
        NativeExternalIdentities external,NativePairPrerequisites ownerPrerequisites,
        std::optional<core::FrameRange> loop)
        :plan_(std::move(plan)),loop_(std::move(loop)),external_(std::move(external)),
         lifetime_(external_.protection,external_.audition,ownerPrerequisites),
         issuerLifetime_(external_.protection_issuer,external_.audition_issuer,std::move(ownerPrerequisites)){}
    const InterventionStoppedEndpointPlan plan_;
    const std::optional<core::FrameRange> loop_;
    const NativeExternalIdentities external_;
    NativePairLifetime lifetime_,issuerLifetime_;
};
}

// Windows owner-thread adapter for the frozen playback control-plane port.
// Qt Multimedia and native device state are hidden in the implementation.
class WindowsAudioPlaybackService final : public core::IAudioPlaybackService {
public:
    WindowsAudioPlaybackService();
    ~WindowsAudioPlaybackService() noexcept override;

    WindowsAudioPlaybackService(const WindowsAudioPlaybackService&) = delete;
    WindowsAudioPlaybackService& operator=(const WindowsAudioPlaybackService&) = delete;
    WindowsAudioPlaybackService(WindowsAudioPlaybackService&&) = delete;
    WindowsAudioPlaybackService& operator=(WindowsAudioPlaybackService&&) = delete;

    [[nodiscard]] core::Status prepare(
        const core::ResourceReference& source) override;
    // Windows-specific borrowed canonical-PCM seam. The caller must keep the
    // backing AudioBuffer alive until clear() returns.
    [[nodiscard]] core::Status prepare_pcm(audio::AudioBufferView source);
    // Same worker-side software geometry/empty-owner checks as pair
    // installation. No endpoint query, queue, PCM copy or state mutation.
    [[nodiscard]] core::Result<InterventionParkedReadback> preflight_intervention_pair(
        audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
        std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,bool protectLoopDevice) const;
    // Read-only native endpoint negotiation, bound to the exact parked
    // worker. The isolated test backend returns a separately tagged plan.
    [[nodiscard]] core::Result<InterventionStoppedEndpointPlan> probe_stopped_intervention_endpoint(
        const InterventionParkedReadback& expected,const audio::AudioFormat& format,double gain) const;
    // Requires an already retired ordinary transport and two owned views.
    // Product owner must authenticate recipe and leases beforehand.
    // The optional parked readback selects a stricter, stopped-only route:
    // native-rate binding, no ordinary snapshot, and exact-owner RETIRE
    // only. It is not consent, PLAY authority or a reusable permit.
    [[nodiscard]] core::Result<std::uint64_t> prepare_intervention_pair(
        audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
        std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic=true,double commonGain=1.0,bool protectLoopDevice=false,
        std::optional<InterventionParkedReadback> expectedStoppedOnly=std::nullopt,
        std::optional<InterventionStoppedEndpointPlan> expectedEndpoint=std::nullopt);
    [[nodiscard]] core::Status control_intervention_if_owned(
        std::uint64_t expected,InterventionTransportRequest request);
    [[nodiscard]] core::Result<InterventionTransportSnapshot>
    intervention_snapshot_if_owned(std::uint64_t expected) const;
    // Private upstream-stage liveness: exact non-audible STOPPED owner,
    // independent of endpoint health. Never a device or consent witness.
    [[nodiscard]] core::Status verify_stopped_intervention_owner(std::uint64_t expected);
    // Read-only qualification of the last successfully retired finite
    // installation, with no PCM or ordinary transport authority.
    [[nodiscard]] core::Status revalidate_retired_intervention_device(
        const InterventionDeviceBinding& expected);
    [[nodiscard]] core::Status prepare_pcm(
        audio::AudioBufferView source,
        std::shared_ptr<const void> lifetime,
        std::optional<core::RealizationId> realizationId = std::nullopt);
    // SIDE-EFFECT-FREE Return-to-Source admission: probe six actual Windows
    // sink formats, authenticate any required SHA-pinned SOURCE SRC FIR and
    // allocate only a disposable candidate queue. NEVER stop/play/replace
    // the currently installed MASTER DEVICE sink.
    [[nodiscard]] core::Status preflight_source_pcm(
        audio::AudioBufferView source) const;
    // M17 candidate-only: no PROCESSED publication or active UI yet.
    // Advisory owner-thread probe of the current device preferred exact
    // output format; install rechecks against the actual selected device.
    [[nodiscard]] core::Result<core::SampleRate>
    preferred_terminal_output_rate(audio::ChannelLayout layout) const;
    [[nodiscard]] core::Status prepare_terminal_output_pcm(
        audio::AudioBufferView pcm,
        std::shared_ptr<const void> lifetime,
        core::RealizationId candidateIdentity);
    // Prepare-start advisory: read current Windows memory headroom and the
    // independently negotiated monitoring-device rate. All six proposed
    // MASTER sample rates are evaluated WITHOUT modifying the selected
    // master, reserving memory, or declaring a CPU/hardware qualification.
    // The caller supplies estimated other Prepare/DSP allocation bytes.
    // Re-evaluate before costly allocations: memory availability changes.
    [[nodiscard]] core::Result<std::vector<audio::MonitoringRateMemoryAdvice>>
    advise_prepare_master_rate_memory(
        core::SampleRate sourceRate,core::FrameCount sourceFrames,
        audio::ChannelLayout layout,
        std::uint64_t otherPrepareReserveBytes=0) const;

    // IMMINENT device PCM allocation, after MASTER is already resident:
    // obtain a NEW OS memory snapshot and count only the incremental
    // DEVICE buffer. Advice only: caller owns UX/override/block policy.
    // This is NOT yet wired into a product Prepare allocation transaction.
    [[nodiscard]] core::Result<audio::MonitoringPcmPreallocationAdvice>
    advise_imminent_monitoring_pcm_allocation(
        core::SampleRate ownedMasterRate,core::FrameCount ownedMasterFrames,
        audio::ChannelLayout layout,
        std::uint64_t otherPrepareReserveBytes=0) const;

    // Isolated monitor PREPARE seam, NOT a product rendering transaction.
    // An explicit caller-provided decision receives a fresh OS-backed
    // incremental-DEVICE budget check immediately before buffer allocation;
    // no automatic hard veto, rate change, or M17/M16 publication.
    // No decision callback = no materialization.
    [[nodiscard]] core::Result<
        std::shared_ptr<const audio::MonitoringPcmCandidate>>
    materialize_monitoring_pcm_with_preflight(
        audio::AudioBufferView alreadyOwnedMaster,
        core::FrameCount outputBlock,
        std::uint64_t otherPrepareReserveBytes,
        const std::function<core::Status(
            const audio::MonitoringPcmPreallocationAdvice&)>&
            explicitDecision) const;

    // A split-phase version of the synchronous monitor preflight.
    // Both calls run on the Qt/device OWNER thread: cheap endpoint identity,
    // currently measured OS RAM and exact approved DEVICE rate. The expensive
    // PCM conversion occurs independently off-thread between these calls.
    [[nodiscard]] core::Result<MonitoringAsyncDevicePlan>
    probe_monitoring_async_device(
        audio::AudioBufferView immutableMaster,
        const std::function<core::Status(
            const audio::MonitoringPcmPreallocationAdvice&)>& decision) const;
    [[nodiscard]] core::Status recheck_monitoring_async_device(
        const MonitoringAsyncDevicePlan& plan,
        audio::AudioBufferView immutableMaster,
        const std::function<core::Status(
            const audio::MonitoringPcmPreallocationAdvice&)>& decision) const;

    // EXPERIMENTAL device-monitoring seam: candidate PCM is separately owned
    // and already converted offline. Never substitute a new master rate or
    // claim M17 terminal/M16 LIVE ownership. No active UI publication.
    [[nodiscard]] core::Result<core::SampleRate>
    preferred_monitoring_output_rate(audio::ChannelLayout layout) const;
    [[nodiscard]] core::Status prepare_monitoring_output_pcm(
        std::shared_ptr<const audio::MonitoringPcmCandidate> candidate);
    // Private sink ownership observation and conditional retirement.
    // Neither method grants a new RealizationId or UI audition access.
    [[nodiscard]] core::Result<bool> monitoring_output_is_owned(
        std::shared_ptr<const audio::MonitoringPcmCandidate> expected) const;
    [[nodiscard]] core::Status retire_monitoring_output_if_owned(
        std::shared_ptr<const audio::MonitoringPcmCandidate> expected);
    // Exact owner check and command are serialized in ONE worker action.
    // An unowned/changed sink is never manipulated even at the same rate.
    [[nodiscard]] core::Status control_monitoring_output_if_owned(
        std::shared_ptr<const audio::MonitoringPcmCandidate> expected,
        MonitoringTransportRequest command);
    [[nodiscard]] core::Result<audio::MonitoringMasterDisplaySnapshot>
    monitoring_master_snapshot_if_owned(
        std::shared_ptr<const audio::MonitoringPcmCandidate> expected) const;
    // Monitoring-only master-coordinate controls. These are NOT the
    // IAudioPlaybackService SOURCE frame methods nor a qualified DAC clock.
    [[nodiscard]] core::Status seek_monitoring_master_frame(
        core::FrameIndex masterFrame);
    [[nodiscard]] core::Status set_monitoring_master_loop(
        std::optional<core::FrameRange> masterLoop);
    // Explicit MASTER-domain display. Generic snapshot() remains DEVICE
    // coordinates and must not be republished as master/audible proof.
    [[nodiscard]] core::Result<audio::MonitoringMasterDisplaySnapshot>
    monitoring_master_snapshot() const;
    // Research-only P2 owner-stamped SRC handoff witness. OFF by default,
    // and does not modify M16 mathematical/frozen contracts or M17 output.
    [[nodiscard]] core::Status set_research_p2_src_handoff_recovery(
        bool enabled);
    [[nodiscard]] core::Status handoff_pcm(
        audio::AudioBufferView source,
        std::shared_ptr<const void> lifetime = nullptr,
        std::optional<core::RealizationId> realizationId = std::nullopt);
    [[nodiscard]] core::Status clear() override;
    [[nodiscard]] core::Status play() override;
    [[nodiscard]] core::Status pause() override;
    [[nodiscard]] core::Status stop() override;
    [[nodiscard]] core::Status seek(core::FrameIndex position) override;
    [[nodiscard]] core::Status set_loop(
        std::optional<core::FrameRange> loop) override;
    [[nodiscard]] core::Result<core::PlaybackSnapshot> snapshot() const override;
    // C2D6: serialized worker snapshot, never an audible DAC clock or
    // qualified LIVE True Peak. An expected stale generation is rejected.
    [[nodiscard]] core::Result<WindowsConsumedOutputPrefix>
    consumed_output_prefix(
        std::optional<std::uint64_t> expectedGeneration = std::nullopt) const;

    void attach_analyzer(analysis::LiveSpectrumAnalyzer* analyzer);

private:
    friend class internal::StoppedPairQualificationAccess;
    friend class rgsml::app::internal::RpPrivateWindowsStoppedReview;
    [[nodiscard]] core::Status revoke_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,std::uint64_t token);
    [[nodiscard]] core::Status verify_active_qualification_owner(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,std::uint64_t token);
    [[nodiscard]] core::Result<std::uint64_t> prepare_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,
        audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
        std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,const InterventionStoppedEndpointPlan& expected);
    [[nodiscard]] core::Status control_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,
        std::uint64_t token,InterventionTransportRequest request);
    [[nodiscard]] core::Status advance_active_qualification(
        const std::shared_ptr<internal::StoppedPairQualification>& permit,
        std::uint64_t token,std::uint64_t frames);
    // Private application adapter only: no ordinary transport port,
    // manual laboratory clock, or retired physical comparison authority.
    [[nodiscard]] core::Result<std::uint64_t> prepare_native_active_review(
        const std::shared_ptr<internal::NativePairAuthority>& permit,
        audio::AudioBufferView withIntervention,audio::AudioBufferView withoutIntervention,
        std::shared_ptr<const void> withLifetime,std::shared_ptr<const void> withoutLifetime,
        std::optional<core::FrameRange> loop,core::AlternatingLoopClock::Arm initial,
        bool automatic,double commonGain,const InterventionStoppedEndpointPlan& expected);
    [[nodiscard]] core::Status verify_native_active_review_owner(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token);
    [[nodiscard]] core::Status revoke_native_active_review(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token);
    [[nodiscard]] core::Status control_native_active_review(
        const std::shared_ptr<internal::NativePairAuthority>& permit,std::uint64_t token,
        InterventionTransportRequest request);
    explicit WindowsAudioPlaybackService(std::shared_ptr<internal::StoppedPairQualification> qualification);
    class Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace rgsml::platform::windows
