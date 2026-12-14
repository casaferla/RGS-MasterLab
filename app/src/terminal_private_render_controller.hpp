#pragma once
#include "terminal_candidate_gate.hpp"
#include "terminal_limiter_state.hpp"
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/render/true_peak_limiter_terminal_candidate.hpp>
#include <QObject>
#include <QString>
#include <QUrl>
#include <atomic>
#include <cstdint>
#include <limits>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace rgsml::app {
// Product-owned but PRIVATE. Never grants UI ON, audibility or M16 LIVE.
// Output rate must be independently negotiated, never assumed to be 48 kHz.
class TerminalPrivateRenderController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool originalQ0Ready READ full_original_q0_family_ready
               NOTIFY originalQ0FamilyChanged)
    Q_PROPERTY(QString originalQ0Status READ original_q0_status
               NOTIFY originalQ0FamilyChanged)
public:
    // A REAL accepted whole-master Prepare observation, not a microprobe,
    // predicted ETA, released Final SRC, or evidence of M16 LIVE. UI-owned
    // lifetime only; no PCM, file path, personal metadata or device identity.
    struct ApprovedPrepareTiming final {
        core::SampleRate source_rate;
        core::SampleRate master_rate;
        core::FrameCount source_frames;
        audio::ChannelLayout layout;
        double ceiling_db_tp{0.0};
        std::uint64_t manual_chain_revision{0};
        std::uint64_t terminal_chain_revision{0};
        std::uint64_t terminal_parameter_revision{0};
        std::int64_t queue_us{-1};
        std::int64_t render_wall_us{-1};
        std::int64_t src_us{-1};
        std::int64_t m17_core_us{-1};
        std::int64_t m16_primary_us{-1};
        std::int64_t verification_trim_us{-1};
        std::int64_t m16_secondary_us{-1};
    };
    // This is *only* observational admission to a local timing history.
    // A valid audible output is not sufficient evidence of complete stage
    // telemetry. In particular, a cross-rate MASTER requires an actual
    // nonnegative Final SRC timing; never learn from missing measurements.
    [[nodiscard]] static bool approved_timing_eligible(
        const ApprovedPrepareTiming& x) noexcept {
        return x.source_frames.value()>0
            && x.queue_us>=0 && x.render_wall_us>0
            && x.render_wall_us<=
               std::numeric_limits<std::int64_t>::max()-x.queue_us
            && x.m17_core_us>=0 && x.m16_primary_us>=0
            && x.src_us>=-1
            && (x.source_rate==x.master_rate || x.src_us>=0);
    }
    using Snapshot=std::function<std::shared_ptr<const render::RenderResult>()>;
    using ManualId=std::function<std::optional<core::RealizationId>()>;
    using ManualChain=std::function<dsp::ProcessingChain()>;
    TerminalPrivateRenderController(
        TerminalCandidateGate&,TerminalLimiterState&,
        Snapshot prepared,Snapshot manual,ManualId,ManualChain,
        QObject* parent=nullptr);
    ~TerminalPrivateRenderController() override;
    TerminalPrivateRenderController(const TerminalPrivateRenderController&)=delete;
    TerminalPrivateRenderController& operator=(const TerminalPrivateRenderController&)=delete;
    // One explicit, original SHA-authenticated 14-FIR offline package.
    // It is not embedded in public GitHub; missing/altered FIR fails closed.
    void set_original_q0_fir_root(std::filesystem::path root);
    // Persist a *reference* to the user's EXISTING 14-file original Q0 bank.
    // Never copy/release private taps or trust the path without frozen pins.
    // Called only on GUI thread while the M17 renderer is idle.
    Q_INVOKABLE bool remember_existing_original_q0_folder(const QUrl& folder);
    [[nodiscard]] QString original_q0_status() const {return originalQ0Status_;}
    [[nodiscard]] bool full_original_q0_family_ready() const noexcept {
        return privateOriginalFirFamilyReady_;
    }
    // Internal Product composition, independent of persisted parameters.
    void bind_rp_intervention_activity(std::shared_ptr<const std::atomic<bool>> activity);
    void bind_rp_diagnostic_activity(std::shared_ptr<const std::atomic<bool>> activity);
    // Includes a cancelled worker that has not drained, regardless of UI state.
    [[nodiscard]] bool native_work_outstanding() const;
    [[nodiscard]] core::Status request_private(core::SampleRate outputRate);
    // M18 PREPRODUCTION ONLY: refuse render-epoch withdrawal if a worker
    // holds an authorized file commit. Does not replace the legacy M17
    // no-throw invalidate path; caller migration remains a hard blocker.
    [[nodiscard]] core::Status try_invalidate_for_m18();
    void invalidate();
    [[nodiscard]] QString status() const {return status_;}
    [[nodiscard]] QString error() const {return error_;}
    // Preserve the original renderer category and code for accurate
    // worker -> session -> product diagnostics; text is not an oracle.
    [[nodiscard]] std::optional<core::Error> last_error() const
    { return lastError_; }
    [[nodiscard]] std::uint64_t stale_discarded() const noexcept {return staleDiscarded_;}
    // Passive proof of actual M17 whole-resource invocation count. This is
    // not a WAV-export certificate, GUI progress metric or audio callback.
    // Monitor SRC/replay must NOT increment it for the same MASTER owner.
    // Last still-current accepted MASTER only. Discarded, canceled, stale,
    // measured-nonconforming and errored runs MUST NOT train timing profiles.
    [[nodiscard]] std::optional<ApprovedPrepareTiming>
    last_approved_prepare_timing() const { return lastApprovedPrepareTiming_; }
    struct ApprovedPrepareHistoricalRange final {
        std::int64_t minimum_wall_us;
        std::int64_t maximum_wall_us;
        std::size_t compatible_samples;
    };
    // Small process-local REAL accepted history. Never a six-rate total ETA:
    // it only compares EXACT (SOURCE,MASTER,frames,channels,Ceiling) matches
    // and refuses to predict from one sample or unrelated DSP work.
    [[nodiscard]] std::optional<ApprovedPrepareHistoricalRange>
    exact_historical_prepare_range(
        core::SampleRate source,core::SampleRate master,
        core::FrameCount frames,audio::ChannelLayout layout,double ceiling,
        std::uint64_t manualRevision,std::uint64_t terminalChainRevision,
        std::uint64_t terminalParameterRevision) const noexcept;
    [[nodiscard]] std::uint64_t render_invocation_count() const noexcept {
        return renderInvocationCount_.load(std::memory_order_acquire);
    }
    // Lock-free GUI-thread observation; worker reports only complete
    // post-block counters, never partial audio publication.
    [[nodiscard]] render::TerminalRenderProgress progress() const noexcept {
        const auto phase=progressPhase_.load(std::memory_order_acquire);
        return {static_cast<render::TerminalRenderProgressPhase>(phase),
            progressFrames_.load(std::memory_order_relaxed),
            progressTotal_.load(std::memory_order_relaxed)};
    }
signals:
    void changed();
    void originalQ0FamilyChanged();
private:
    void invalidate_local_after_candidate_gate(bool gateAlreadyInvalidated);
    struct Job {
        std::uint64_t serial;
        TerminalCandidateGate::Capture capture;
        dsp::ProcessingChain manualChain;
        dsp::ProcessingChain terminalChain;
        std::vector<dsp::ModuleExecutionBinding> bindings;
        core::FrameCount block;
        std::chrono::steady_clock::time_point enqueuedAt;
        std::vector<std::uint8_t> authenticatedOriginalFir;
    };
    void worker_loop();
    void complete(std::uint64_t,TerminalCandidateGate::Capture,
        std::shared_ptr<core::Result<render::TruePeakLimiterOwnedSourceCandidate>>,
        std::shared_ptr<std::optional<render::TruePeakLimiterOwnedMeasuredNonconformingCandidate>>,
    ApprovedPrepareTiming);
    TerminalCandidateGate* gate_;
    TerminalLimiterState* terminal_;
    Snapshot prepared_;
    Snapshot manual_;
    ManualId id_;
    ManualChain chain_;
    dsp::ModuleRegistry registry_{
        *dsp::ModuleRegistry::create_dsp_package_v1().value()};
    // Only the UI thread increments serial_; the worker reads the atomic
    // mirror to cancel stale jobs at canonical block boundaries.
    std::uint64_t serial_{0};
    std::atomic<std::uint64_t> activeSerial_{0};
    std::atomic<std::uint8_t> progressPhase_{0};
    std::atomic<std::int64_t> progressFrames_{0};
    std::atomic<std::int64_t> progressTotal_{0};
    std::uint64_t staleDiscarded_{0};
    std::optional<ApprovedPrepareTiming> lastApprovedPrepareTiming_;
    std::vector<ApprovedPrepareTiming> approvedPrepareHistory_;
    std::atomic<std::uint64_t> renderInvocationCount_{0};
    QString status_{QStringLiteral("IDLE")};
    QString error_;
    std::optional<core::Error> lastError_;
    std::shared_ptr<const std::atomic<bool>> rpDiagnosticActivity_;
    std::shared_ptr<const std::atomic<bool>> rpInterventionActivity_;
    std::atomic<bool> workerActive_{false};
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::optional<Job> pending_;
    std::filesystem::path privateOriginalFirRoot_;
    bool privateOriginalFirFamilyReady_{false}; // GUI-thread verified original bank
    QString originalQ0Status_{QStringLiteral("14 original Q0 FIRs not available")};
    bool stopping_{false};
    std::jthread worker_;
};
} // namespace rgsml::app
