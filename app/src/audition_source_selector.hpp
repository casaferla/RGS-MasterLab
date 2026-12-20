#pragma once

#include <rgsml/core/frame_time.hpp>
#include <rgsml/core/audio_playback_service.hpp>
#include <rgsml/core/realization_identity.hpp>
#include <rgsml/core/resource_reference.hpp>
#include <rgsml/core/result.hpp>
#include <rgsml/dsp/dc_observation.hpp>
#include <rgsml/render/render_result.hpp>

#include <QObject>
#include <QThread>
#include <QString>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

namespace rgsml::app {

class PlaybackTransportViewModel;
namespace internal { enum class RpPcmPhase; class RpPcmAllocationLease; class RpDcCorrectionCandidate; class RpDcReopenArchiveRequest; class RpOrdinaryProjectCommit; class RpDcReviewCoordinator; template<class Service> class RpDehumFiniteTransport; class RpDehumReviewDecision; class RpPrivateSerialClosure; class RpPrivateWindowsReviewPreflight; }

enum class AuditionTarget {
    PREPARED,
    PROCESSED,
    GOLD,
    RAW, // separate native source PCM, never a MASTER realization
};

class AuditionSourceSelector final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool rawAvailable READ raw_available NOTIFY changed)
    Q_PROPERTY(bool preparedAvailable READ prepared_available NOTIFY changed)
    Q_PROPERTY(bool restoredAvailable READ restored_available NOTIFY changed)
    Q_PROPERTY(bool processedAvailable READ processed_available NOTIFY changed)
    Q_PROPERTY(bool goldAvailable READ gold_available NOTIFY changed)
    Q_PROPERTY(QString activeTarget READ active_target_label NOTIFY changed)
    Q_PROPERTY(bool goldActive READ gold_active NOTIFY changed)
    Q_PROPERTY(bool sourcePlayheadVisible READ source_playhead_visible NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)

public:
    using SourceLoopProvider = std::function<std::optional<core::FrameRange>()>;
    // Product coordinator can park an already-verified M17 output BEFORE
    // changing from PROCESSED to an independent PREPARED/REFERENCE target.
    // No callback is installed in legacy/frozen selector tests.
    using BeforeIndependentAudition=std::function<core::Status(AuditionTarget)>;

    explicit AuditionSourceSelector(
        PlaybackTransportViewModel* playback,
        QObject* parent = nullptr);
    ~AuditionSourceSelector() noexcept override;

    [[nodiscard]] bool raw_available() const noexcept;
    [[nodiscard]] bool prepared_available() const noexcept;
    // Product provenance: a retained baseline alone is not a restoration.
    [[nodiscard]] bool restored_available() const noexcept;
    [[nodiscard]] bool processed_available() const noexcept;
    [[nodiscard]] bool gold_available() const noexcept;
    [[nodiscard]] QString active_target_label() const;
    [[nodiscard]] bool gold_active() const noexcept;
    [[nodiscard]] bool source_playhead_visible() const noexcept;
    [[nodiscard]] QString status_text() const;
    // Clear ONLY the transient refusal issued when the user tried to
    // change audition targets during an unfinished M17 whole-Master render.
    // Called after that render has ended, not during an active render;
    // unrelated SOURCE/REFERENCE/M18/transport faults remain visible.
    void clear_completed_m17_render_switch_refusal();
    [[nodiscard]] std::optional<AuditionTarget> active_target() const noexcept;
    [[nodiscard]] core::FrameIndex source_derived_cue() const noexcept;
    [[nodiscard]] core::FrameIndex gold_cue() const noexcept;
    [[nodiscard]] std::shared_ptr<const render::RenderResult> prepared_realization_snapshot() const noexcept;
    [[nodiscard]] std::shared_ptr<const render::RenderResult> processed_realization_snapshot() const noexcept;
    // Identity of the last ACCEPTED, published Processed RenderResult.
    // Not necessarily audible; PlaybackSnapshot is the independent authority.
    [[nodiscard]] std::optional<core::RealizationId>
    processed_realization_id() const noexcept;

    // A user-requested, non-audible selection bound to the current SOURCE
    // epoch and accepted complete PREPARED/PROCESSED owners. It never writes
    // activeTarget_, allocates a DEVICE identity or certifies M16 LIVE.
    [[nodiscard]] core::Status authorize_offline_processed_for_final_master();
    [[nodiscard]] bool offline_processed_selected_for_final_master() const;
    // SOURCE/OWNER provenance only. This deliberately does NOT imply that
    // the DEVICE is empty, owned, audible, or suitable for an install.
    // A separate endpoint guard remains mandatory before any audio action.
    [[nodiscard]] bool offline_processed_provenance_current() const;

    // Capture the one exact SOURCE/PROCESSED handoff intent BEFORE stopping
    // playback for M17. A preflight is not an activation or permission to
    // publish terminal output; post-stop and post-install guards still apply.
    struct TerminalActivationIntent final {
        std::shared_ptr<const render::RenderResult> manualOwner;
        core::RealizationId manualId;
        core::FrameIndex sourceCue;
        std::optional<core::FrameRange> sourceLoop;
        core::PlaybackState previousPlaybackState;
        std::uint64_t seekSerial;
        std::uint64_t traversalSerial;
        std::uint64_t loopWrapCount;
    };
    [[nodiscard]] core::Result<TerminalActivationIntent>
    capture_terminal_activation_intent() const;

    // Allocate a distinct, monotonic M17 terminal identity from the SAME
    // sequence as the accepted manual PROCESSED realizations. This reserves
    // an ID only: it does not publish PCM, change audition targets, or grant
    // M16 LIVE authority. Caller must additionally present a valid accepted
    // TerminalCandidateGate owner to the separate private session gate.
    [[nodiscard]] core::Result<core::RealizationId>
    reserve_private_terminal_realization_id(
        std::shared_ptr<const render::RenderResult> prepared_owner,
        std::shared_ptr<const render::RenderResult> manual_owner,
        std::optional<core::RealizationId> manual_id);

    // PREPRODUCTION M18. The actual Product has NOT installed this
    // admission and must coordinate the SAME epoch across selectors,
    // chain, output rate, terminal gate and every other Source mutator.
    using M18MutationAdmission=std::function<core::Status(const char*)>;
    void set_private_m18_mutation_admission(M18MutationAdmission guard)
    {
        // Guard installation/removal is an owner-thread Product mutation.
        // A callback or Qt observer must never erase its active closure.
        if(QThread::currentThread()!=thread())return;
        if(m18SourceAdmissionActive_||m18SourcePublicationActive_)return;
        m18MutationAdmission_=std::move(guard);
    }
    [[nodiscard]] bool m18_mutation_admission_installed() const noexcept
    {return static_cast<bool>(m18MutationAdmission_);}
    void set_source_loop_provider(SourceLoopProvider provider);
    // Own REFERENCE loop provider: independent of the SOURCE/M18 loop epoch.
    void set_reference_loop_provider(SourceLoopProvider provider);
    // True only inside the verified GOLD file->DEVICE installation and
    // loop reinstatement interval. Never exposed as an audition target,
    // and never grants an M17/M18 ownership or rendering certificate.
    [[nodiscard]] bool reference_device_installing() const noexcept
    {return referenceDeviceInstalling_;}
    // Pure preflight for the same coordinator: a rejected M17 switch
    // must not consume an M18 epoch, while an M18 denial must not park
    // a live M17 DEVICE owner. The real parking callback stays separate.
    void set_independent_audition_preflight(BeforeIndependentAudition callback)
    { independentAuditionPreflight_=std::move(callback); }
    void set_before_independent_audition(BeforeIndependentAudition callback)
    { beforeIndependentAudition_=std::move(callback); }
    // Experimental P2-only SOURCE/SOURCE A-B handoff. Disabled by default,
    // never enabled by saved Product projects or M17 terminal sessions.
    void set_research_p2_seamless_target_switch(bool enabled) noexcept
    { researchP2SeamlessTargetSwitch_ = enabled; }
    // Explicit retention policy: default does not change legacy memory use.
    // RAW must own the actual immutable pre-restoration decode, not an
    // alias to a potentially modified PREPARED realization or a re-opened file.
    enum class RawRetention { discard_after_prepare, retain_immutable };
    // Synchronous owner policy at the real allocation boundary. The reader's
    // exact geometry is supplied; this callback is not a PCM/lease owner.
    // A caller must separately account for scratch and live reservations.
    struct RawAllocationRequest final {
        core::ResourceReference resource;
        std::uint64_t selector_source_epoch;
        audio::AudioFormat format;
        core::FrameCount frames;
        internal::RpPcmPhase phase;
        // Bounded PCM/encoded payload only; caller must also reserve all
        // other scratch/IO/allocator and concurrent work envelopes.
        std::uint64_t known_phase_payload_scratch_bytes;
    };
    using RawAllocationAdmission=std::function<core::Status(const RawAllocationRequest&)>;
    // Lease must cover the actual allocation lifetime, including retained
    // snapshots. The owner coordinator, not the selector, owns the ledger.
    using RawAllocationLeaseProvider=std::function<std::shared_ptr<const internal::RpPcmAllocationLease>(const RawAllocationRequest&)>;
    struct RawSourceSnapshot final {
        core::ResourceReference resource;
        std::uint64_t selector_source_epoch;
        std::shared_ptr<const audio::AudioBuffer> pcm;
    };
    [[nodiscard]] core::Status source_committed(
        const core::ResourceReference& source,
        const dsp::RawDcObservationRequest* raw_dc_request = nullptr,
        RawRetention raw_retention = RawRetention::discard_after_prepare,
        RawAllocationAdmission raw_admission = {},
        RawAllocationLeaseProvider raw_lease_provider = {});
    // Private owner-thread readback; retaining a snapshot does not confer
    // permission to publish/modify audio. External M18 freshness must still
    // be checked by the actual Product owner before any future action.
    [[nodiscard]] std::optional<RawSourceSnapshot> raw_source_snapshot() const;
    // Private diagnostic readback only: current must be freshly captured by
    // the real owner. No source/transport/plan mutation and no QML exposure.
    [[nodiscard]] std::optional<dsp::RawDcObservation> raw_dc_observation(
        const dsp::RawDcObservationRequest& current) const;
    // Explicit owner-only transition before capturing a repair candidate.
    // Park only a stopped native RAW/PREPARED audition; never interrupt
    // playback, a private candidate, REFERENCE, or a terminal/MASTER owner.
    [[nodiscard]] core::Status park_stopped_restore_audition();
    [[nodiscard]] core::Status set_prepared_realization(
        render::RenderResult realization);
    [[nodiscard]] core::Status set_processed_realization(
        render::RenderResult realization);
    [[nodiscard]] core::Status set_gold(
        core::ResourceReference reference,
        core::SampleRate sampleRate,
        core::FrameCount frameCount);
    [[nodiscard]] core::Status clear_gold();
    [[nodiscard]] core::Status switch_to(AuditionTarget target);

    // Strict future M17 BYPASS/rollback seam. Call ONLY after retiring the
    // exact private terminal owner; restore the ORIGINAL, immutable manual
    // PROCESSED PCM without allocating a new identity, invoking DSP, changing
    // the selected target, or copying OUTPUT_RATE samples to SOURCE_RATE.
    // The caller must supply the pre-revocation source playhead and verify
    // successful playback restoration before claiming audible BYPASS.
    [[nodiscard]] core::Status restore_manual_processed_after_terminal(
        std::shared_ptr<const render::RenderResult> expectedManual,
        core::RealizationId expectedManualId,
        core::FrameIndex sourceCue);

    // Provisional audition has no published PROCESSED or accepted M12 ID.
    // Enter from PREPARED only, after any private terminal owner is parked.
    [[nodiscard]] core::Status begin_private_transfer_audition(
        std::shared_ptr<const render::RenderResult> candidate,
        std::shared_ptr<const render::RenderResult> expectedPrepared);
    [[nodiscard]] core::Status end_private_transfer_audition();
    [[nodiscard]] bool private_transfer_audition_active() const noexcept {
        return static_cast<bool>(privateTransferAudition_);
    }
    Q_INVOKABLE void selectRaw();
    Q_INVOKABLE void selectPrepared();
    Q_INVOKABLE void selectProcessed();
    Q_INVOKABLE void selectGold();

signals:
    void changed();

private:
    friend class internal::RpDcCorrectionCandidate;
    friend class internal::RpOrdinaryProjectCommit;
    friend class internal::RpDcReviewCoordinator;
    template<class Service> friend class internal::RpDehumFiniteTransport;
    friend class internal::RpDehumReviewDecision;
    friend class internal::RpPrivateSerialClosure;
    friend class internal::RpPrivateWindowsReviewPreflight;
    friend class internal::RpDcReopenArchiveRequest;
    // Restricted prospective SOURCE adoption. Caller owns the exact archive,
    // both verified leased PCM owners and the checked physical Project/SOURCE batch.
    // No disk decode, DSP render, DEVICE activation or public QML entry point.
    [[nodiscard]] core::Status install_inactive_rp_reopen_pair(
        const core::ResourceReference& source,std::uint64_t prospectiveEpoch,
        const std::shared_ptr<const audio::AudioBuffer>& raw,
        const std::shared_ptr<const render::RenderResult>& prepared);
    // Restricted first repair transaction: no active device/target, exact
    // RAW/predecessor and already verified shared candidate. A Product owner
    // must independently establish consent and coordinate ProjectSession
    // before ever calling this seam; no QML entry point.
    [[nodiscard]] core::Status preflight_inactive_rp_prepared_candidate(
        const RawSourceSnapshot& expected_raw,
        const std::shared_ptr<const render::RenderResult>& predecessor,
        const std::shared_ptr<const render::RenderResult>& candidate,
        bool exactHistoryRoot=false) const;
    [[nodiscard]] core::Status install_inactive_rp_prepared_candidate(
        const RawSourceSnapshot& expected_raw,
        const std::shared_ptr<const render::RenderResult>& predecessor,
        const std::shared_ptr<const render::RenderResult>& candidate,
        bool exactHistoryRoot=false);
    // A GOLD clear is one Product epoch; its fallback to PREPARED or
    // PROCESSED must not request a second independent admission.
    [[nodiscard]] core::Status switch_to_after_authorized_mutation(
        AuditionTarget target);
    [[nodiscard]] core::Status admit_m18_source_mutation(
        const char* operation) const;
    [[nodiscard]] core::Status store_active_cue();
    [[nodiscard]] core::Status prepare_realization(
        const render::RenderResult& realization,
        std::shared_ptr<const void> lifetime = nullptr,
        std::optional<core::RealizationId> realizationId = std::nullopt);
    [[nodiscard]] core::Status prepare_source_pcm(
        audio::AudioBufferView view, core::FrameRange range,
        std::shared_ptr<const void> lifetime,
        std::optional<core::RealizationId> realizationId);
    [[nodiscard]] core::Status materialize_prepared(
        const core::ResourceReference& source,
        const dsp::RawDcObservationRequest* raw_dc_request,
        RawRetention raw_retention,
        const RawAllocationAdmission& raw_admission,
        const RawAllocationLeaseProvider& raw_lease_provider);
    [[nodiscard]] core::Status retire_private_transfer_audition();
    void fail_closed(const core::Error& error);
    void publish_error(QString message);

    PlaybackTransportViewModel* playback_;
    bool researchP2SeamlessTargetSwitch_{false};
    M18MutationAdmission m18MutationAdmission_;
    // Owner-thread scoped: every public selector mutation must complete
    // playback handoff and changed() callbacks before reentry is allowed.
    mutable bool m18SourceAdmissionActive_{false};
    bool m18SourcePublicationActive_{false};
    SourceLoopProvider sourceLoopProvider_;
    SourceLoopProvider referenceLoopProvider_;
    // Qt-owner scoped activation guard; restores false before target
    // publication, failure reporting or returning to event loop.
    bool referenceDeviceInstalling_{false};
    BeforeIndependentAudition independentAuditionPreflight_;
    BeforeIndependentAudition beforeIndependentAudition_;
    std::optional<core::ResourceReference> source_;
    std::optional<dsp::RawDcObservation> rawDcObservation_;
    std::optional<RawSourceSnapshot> rawSource_;
    std::shared_ptr<const render::RenderResult> prepared_;
    std::shared_ptr<const render::RenderResult> processed_;
    std::optional<core::RealizationId> processedRealizationId_;
    // Shared MANUAL + TERMINAL monotonic namespace. Never reset at Source switch.
    std::uint64_t nextRealizationIdValue_{1};
    std::optional<core::ResourceReference> gold_;
    std::optional<core::SampleRate> goldRate_;
    std::optional<core::FrameCount> goldFrames_;
    std::optional<AuditionTarget> activeTarget_;
    std::shared_ptr<const render::RenderResult> privateTransferAudition_;
    struct OfflineProcessedAuthority {
        std::uint64_t sourceEpoch;
        std::shared_ptr<const render::RenderResult> prepared;
        std::shared_ptr<const render::RenderResult> processed;
        core::RealizationId manualId;
        std::optional<core::FrameRange> loop;
    };
    std::uint64_t sourceEpoch_{0};
    std::optional<OfflineProcessedAuthority> offlineProcessedAuthority_;
    core::FrameIndex sourceDerivedCue_{0};
    core::FrameIndex goldCue_{0};
    QString statusText_;
};

}  // namespace rgsml::app
