#pragma once
#include "audition_source_selector.hpp"
#include "terminal_private_product_session.hpp"
#include "terminal_limiter_state.hpp"
#include "terminal_limiter_view_model.hpp"
#include "playback_transport_view_model.hpp"
#include "master_output_rate_state.hpp"
#include <QObject>
#include <QElapsedTimer>
#include <QTimer>
#include <optional>
#include <cstdint>
#include <functional>
#include <utility>
#include <thread>
#include <atomic>
#include <memory>
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/monitoring_pcm_candidate.hpp>
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>

namespace rgsml::app {
// Audio truth coordinator for the first M17 product ON/BYPASS transition.
// The output-rate PCM is an AUDITION realization only, not a final WAV;
// a limiter state bit alone never counts as audible M17 verification.
class TerminalProductActivationCoordinator final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool directReturnAvailable READ direct_return_available NOTIFY directReturnChanged)
public:
    TerminalProductActivationCoordinator(
        TerminalLimiterState&,TerminalLimiterViewModel&,
        AuditionSourceSelector&,PlaybackTransportViewModel&,
        TerminalPrivateProductSession&,QObject* parent=nullptr);
    ~TerminalProductActivationCoordinator() override;
    [[nodiscard]] bool device_active() const noexcept {return deviceActive_;}
    void bind_rp_intervention_activity(std::shared_ptr<const std::atomic<bool>> activity);
    [[nodiscard]] bool rp_intervention_conflict() const noexcept;
    [[nodiscard]] bool direct_return_available() const noexcept;
    // Park a previously rendered exact M17 candidate before switching
    // the DEVICE from PROCESSED to PREPARED or REFERENCE. A pending M17
    // render is deliberately NOT sacrificed to a normal audition click.
    // Pure, owner-thread-only read gate. Must be called before consuming
    // an M18 switch_target epoch: refusing an in-flight M17 render must
    // leave both Product epochs and audible DEVICE ownership unchanged.
    [[nodiscard]] core::Status can_begin_independent_audition(
        AuditionTarget target) const;
    [[nodiscard]] core::Status before_independent_audition(
        AuditionTarget target);
    // Explicit UI Return from current exact M17 direct OUTPUT_RATE owner.
    // Never route to anonymous MASTER->DEVICE monitor or issue new Prepare.
    Q_INVOKABLE bool returnToSource();
    // Explicit A/B return only: reinstall the retained, verified Preview
    // after a successful independent REFERENCE/PREPARED comparison.
    // No Render Master, no foreign sink replacement, no M16 certificate.
    Q_INVOKABLE bool resumeParkedPreview();
    // Explicit user handoff from an already installed M17 Preview Prepared
    // to Master Audition. Retires the exact M17 DEVICE owner, restores
    // MANUAL and keeps the SAME verified MASTER; never runs Prepare.
    [[nodiscard]] bool can_handoff_installed_to_monitor() const;
    [[nodiscard]] core::Status handoff_installed_to_monitor();
    // Re-presents retained READY after a successful exact monitor Return.
    void restore_ready_after_monitor_return();
    // Product-only authority: M17 Prepare targets PROJECT MASTER, never the
    // Windows endpoint. Absent binding preserves legacy isolated fixtures.
    void set_master_rate_state(MasterOutputRateState& masterState);
    // Snapshot before rendering: previously ACCEPTED full Prepare only.
    using HostTotalEtaProvider=std::function<
        std::optional<std::pair<std::int64_t,std::int64_t>>(std::int64_t)>;
    void set_host_total_eta_provider(HostTotalEtaProvider provider) {
        hostTotalEtaProvider_=std::move(provider);
    }
    void set_provisional_dsp_eta_provider(HostTotalEtaProvider provider) {
        provisionalDspEtaProvider_=std::move(provider);
    }
    // Keep Active user intent across ordinary accepted MANUAL rerenders and
    // SOURCE Loop Region edits; never claim terminal PCM during preparation.
    void manual_preview_changed(const QString& previewStatus);
    void loop_context_changed();
    // Called only after a newly selected SOURCE has been committed and
    // its PREPARED owner accepted. Clear an obsolete M17 audio error only
    // when no private DEVICE/MASTER transaction is still owned.
    void source_committed_successfully();
    // Windows-only DEVICE preflight, always on this Qt owner thread. Only
    // immutable MASTER PCM and scalar endpoint metadata enter the FIR worker.
    using MeasuredAsyncPlan=platform::windows::MonitoringAsyncDevicePlan;
    using MeasuredProbe=std::function<core::Result<MeasuredAsyncPlan>(
        audio::AudioBufferView)>;
    using MeasuredRecheck=std::function<core::Status(
        const MeasuredAsyncPlan&,audio::AudioBufferView)>;
    void set_measured_device_async(MeasuredProbe probe,MeasuredRecheck recheck) {
        measuredProbe_=std::move(probe);
        measuredRecheck_=std::move(recheck);
    }
signals:
    void directReturnChanged();
private:
    void limiter_accepted();
    void master_rate_changed();
    void private_session_changed();
    void external_context_changed();
    void maybe_rearm_parked_master();
    void begin_activation();
    void prepare_requested();
    void cancel_requested();
    void preview_requested();
    void preview_nonconforming_requested();
    void begin_measured_crossrate_audition();
    void cancel_measured_crossrate_audition();
    void refresh_measured_crossrate_action();
    void deactivate(bool keepActiveIntent);
    void finish_activation(bool nonconforming=false);
    void commit_ready_output(bool nonconforming=false);
    void update_render_elapsed();
    void fail_closed(const QString&);
    void resume_previous_state();
    TerminalLimiterState* state_;
    TerminalLimiterViewModel* view_;
    AuditionSourceSelector* selector_;
    PlaybackTransportViewModel* transport_;
    TerminalPrivateProductSession* session_;
    MasterOutputRateState* masterRateState_{nullptr};
    std::optional<AuditionSourceSelector::TerminalActivationIntent> intent_;
    std::shared_ptr<const std::atomic<bool>> rpInterventionActivity_;
    [[nodiscard]] bool rp_intervention_active()const noexcept{
        return rpInterventionActivity_&&rpInterventionActivity_->load(std::memory_order_acquire);
    }
    bool transitioning_{false};
    bool deviceActive_{false};
    bool handoffStarted_{false};
    bool readyToPreview_{false};
    bool manualPreviewInProgress_{false};
    bool waitingForManualPreview_{false};
    // Bypass changes the terminal ProcessingChain revision but NOT its
    // sonic Ceiling revision. Only the latter invalidates a cached A/B PCM.
    std::uint64_t lastParameterRevision_{0};
    QElapsedTimer renderElapsed_;
    QElapsedTimer corePhaseElapsed_;
    QElapsedTimer srcPhaseElapsed_;
    QElapsedTimer m16PhaseElapsed_;
    QElapsedTimer verificationTrimElapsed_;
    bool corePhaseObserved_{false};
    bool srcPhaseObserved_{false};
    bool m16PhaseObserved_{false};
    std::int64_t observedCoreMs_{0};
    std::int64_t observedPrimaryM16Ms_{0};
    render::TerminalRenderProgressPhase lastObservedM16Phase_{
        render::TerminalRenderProgressPhase::IDLE};
    QTimer renderHeartbeat_;
    QTimer measuredProgressTimer_;
    MeasuredProbe measuredProbe_;
    MeasuredRecheck measuredRecheck_;
    std::jthread measuredWorker_;
    std::shared_ptr<std::atomic_bool> measuredCancel_;
    std::atomic_bool measuredWorkerRunning_{false};
    std::atomic<std::int64_t> measuredCompletedFrames_{0};
    std::atomic<std::int64_t> measuredTotalFrames_{0};
    std::uint64_t measuredSerial_{0};
    bool measuredPreparing_{false};
    TerminalPrivateProductSession::MeasuredMasterCapture pendingMeasured_;
    HostTotalEtaProvider hostTotalEtaProvider_;
    HostTotalEtaProvider provisionalDspEtaProvider_;
    std::optional<std::pair<std::int64_t,std::int64_t>> activeWholeEtaUs_;
    std::optional<std::pair<std::int64_t,std::int64_t>> activeDspEtaUs_;
};
} // namespace rgsml::app
