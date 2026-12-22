#pragma once
#include "internal/l3_native_qt_product_action.hpp"
#include "internal/l3_manual_match_transfer_project.hpp"
#include "internal/l3_automatch_product_route.hpp"
#include "internal/offline_processing_profile_preference.hpp"
#include <future>
#include <QObject>
#include <atomic>
#include <memory>
#include <utility>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QElapsedTimer>
#include <QPointer>
#include <QVariant>

namespace rgsml::app {
class PlaybackTransportViewModel;
namespace l3_automatch::canonical { class CleanProductAction; }
class AutoMatchViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool canStart READ can_start NOTIFY changed)
    Q_PROPERTY(bool canBalance READ can_balance NOTIFY changed)
    Q_PROPERTY(bool transferBusy READ transfer_busy NOTIFY changed)
    Q_PROPERTY(bool transferReady READ transfer_ready NOTIFY changed)
    Q_PROPERTY(bool transferListening READ transfer_listening NOTIFY changed)
    Q_PROPERTY(bool canBeginTransfer READ can_begin_transfer NOTIFY changed)
    Q_PROPERTY(QString transferText READ transfer_text NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canAdopt READ can_adopt NOTIFY changed)
    Q_PROPERTY(bool canCancel READ can_cancel NOTIFY changed)
    Q_PROPERTY(bool canUndo READ can_undo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ can_redo NOTIFY changed)
    Q_PROPERTY(bool canResume READ can_resume NOTIFY changed)
    Q_PROPERTY(QString currentMatchText READ current_match_text NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)
    Q_PROPERTY(QString directAdmissionText READ direct_admission_text NOTIFY changed)
    Q_PROPERTY(QString errorText READ error_text NOTIFY changed)
    Q_PROPERTY(QString reviewText READ review_text NOTIFY changed)
    Q_PROPERTY(QString reviewMetricsText READ review_metrics_text NOTIFY changed)
    Q_PROPERTY(QString failureDiagnosticsText READ failure_diagnostics_text NOTIFY changed)
    Q_PROPERTY(QString elapsedTimeText READ elapsed_time_text NOTIFY changed)
    Q_PROPERTY(QString verificationNote READ verification_note NOTIFY changed)
    Q_PROPERTY(bool canCopyVerificationDiagnostics READ can_copy_verification_diagnostics NOTIFY changed)
    Q_PROPERTY(bool historyEvidenceAvailable READ history_evidence_available NOTIFY changed)
    Q_PROPERTY(bool canCopyHistoryVerification READ can_copy_history_verification NOTIFY changed)
    Q_PROPERTY(bool canCopyHistoryDiagnostics READ can_copy_history_diagnostics NOTIFY changed)
    Q_PROPERTY(QVariantList historyGlobalMatch READ history_global_match NOTIFY changed)
    Q_PROPERTY(QString historyStatusText READ history_status_text NOTIFY changed)
    Q_PROPERTY(QVariantList restoredGlobalMatch READ restored_global_match NOTIFY changed)
    Q_PROPERTY(bool canCopyRestoredMeasurement READ can_copy_restored_measurement NOTIFY changed)
    Q_PROPERTY(QVariantList achievedMatch READ achieved_match NOTIFY changed)
    Q_PROPERTY(QVariantList globalActualMatch READ global_actual_match NOTIFY changed)
    Q_PROPERTY(QVariantList previousGlobalMatch READ previous_global_match NOTIFY changed)
    Q_PROPERTY(QVariantList globalUnchangedMatch READ global_unchanged_match NOTIFY changed)
    Q_PROPERTY(QVariantList globalReviewMatch READ global_review_match NOTIFY changed)
    Q_PROPERTY(QVariantList searchPreviewMatch READ search_preview_match NOTIFY changed)
    Q_PROPERTY(QVariantList reviewPreviewMatch READ review_preview_match NOTIFY changed)
    Q_PROPERTY(bool endpointButtonMode READ endpoint_button_mode CONSTANT)
    Q_PROPERTY(bool endpointDirectMode READ endpoint_direct_mode CONSTANT)
    Q_PROPERTY(QStringList evaluatingDspTypes READ evaluating_dsp_types NOTIFY changed)
    Q_PROPERTY(int evaluatingDomainMask READ evaluating_domain_mask NOTIFY changed)
    Q_PROPERTY(bool breathingActive READ breathing_active NOTIFY changed)
    Q_PROPERTY(bool processingProfilesAvailable READ processing_profiles_available NOTIFY changed)
    Q_PROPERTY(QString processingProfileKey READ processing_profile_key NOTIFY changed)
    Q_PROPERTY(bool engineMenuAvailable READ engine_menu_available CONSTANT)
    Q_PROPERTY(bool engineMenuEditable READ engine_menu_editable NOTIFY changed)
    Q_PROPERTY(QString engineChoice READ engine_choice NOTIFY changed)
    Q_PROPERTY(QString engineResultText READ engine_result_text NOTIFY changed)
public:
    using Action=l3_automatch::NativeQtProductAction;
    enum class EngineComposition {v1, v2_qualification, v2_product};
    AutoMatchViewModel(Action::Controllers product,const Action::Fanout& fanout,
        AuditionSourceSelector& selector,const GoldSelectionViewModel& gold,
        QObject* parent=nullptr,bool direct_ordinary_product=false,bool product_parallel_default=false,
        EngineComposition engine_composition=EngineComposition::v1,
        std::shared_ptr<offline::ProcessingProfilePreference> profile_preference={});
    ~AutoMatchViewModel() override;
    void bind_offline_transport(PlaybackTransportViewModel& transport);
    // Internal composition only; never supplied by QML or project data.
    void bind_rp_intervention_activity(std::shared_ptr<const std::atomic<bool>> activity) {
        if(owner())rpInterventionActivity_=std::move(activity);
    }
    void refresh_rp_intervention_admission(){if(owner())emit changed();}
    void bind_rp_diagnostic_activity(std::shared_ptr<const std::atomic<bool>> activity) {
        if(owner())rpDiagnosticActivity_=std::move(activity);
    }
    // Process-local route selection at composition time; never persisted
    // and never set by QML. Preview refuses even historic linked owners.
    void enable_canonical_product_preview() noexcept;
    void enable_canonical_product_default() noexcept;
    [[nodiscard]] bool transfer_busy()const;
    [[nodiscard]] bool transfer_ready()const;
    [[nodiscard]] bool can_begin_transfer()const;
    [[nodiscard]] QString transfer_text()const;
    Q_INVOKABLE bool beginTransfer(const QString& instanceId);
    [[nodiscard]] bool transfer_listening()const;
    Q_INVOKABLE bool listenTransfer();
    Q_INVOKABLE bool stopTransferListening();
    Q_INVOKABLE void discardTransfer();
    Q_INVOKABLE bool applyTransfer();
    [[nodiscard]] bool can_start()const;
    [[nodiscard]] bool can_balance()const;
    [[nodiscard]] bool busy()const;
    [[nodiscard]] bool can_adopt()const;
    // Native occupancy query does not mask an existing offer with RP activity.
    [[nodiscard]] bool adoption_pending()const;
    [[nodiscard]] bool can_cancel()const;
    [[nodiscard]] bool can_undo()const;
    [[nodiscard]] bool can_redo()const;
    [[nodiscard]] bool can_resume()const;
    [[nodiscard]] QString current_match_text()const;
    [[nodiscard]] QString status_text()const;
    [[nodiscard]] QString direct_admission_text()const;
    [[nodiscard]] QString error_text()const;
    [[nodiscard]] QString review_text()const;
    [[nodiscard]] QString review_metrics_text()const;
    [[nodiscard]] QString failure_diagnostics_text()const;
    Q_INVOKABLE bool copyFailureDiagnostics()const;
    Q_INVOKABLE bool copyVerificationDiagnostics()const;
    // Same owner-checked report used by Copy; callable in headless qualification.
    [[nodiscard]] QString verification_diagnostics_text()const;
    [[nodiscard]] bool can_copy_verification_diagnostics()const;
    [[nodiscard]] bool history_evidence_available()const;
    [[nodiscard]] bool can_copy_history_verification()const;
    [[nodiscard]] bool can_copy_history_diagnostics()const;
    [[nodiscard]] QString history_verification_text()const;
    [[nodiscard]] QString history_diagnostics_text()const;
    [[nodiscard]] QVariantList history_global_match()const;
    [[nodiscard]] QString history_status_text()const;
    [[nodiscard]] QVariantList restored_global_match()const;
    [[nodiscard]] QString restored_measurement_text()const;
    [[nodiscard]] bool can_copy_restored_measurement()const;
    Q_INVOKABLE bool copyRestoredMeasurement()const;
    Q_INVOKABLE bool copyHistoryVerification()const;
    Q_INVOKABLE bool copyHistoryDiagnostics()const;
    [[nodiscard]] QString elapsed_time_text()const;
    [[nodiscard]] QString verification_note()const;
    [[nodiscard]] QVariantList achieved_match()const;
    [[nodiscard]] QVariantList global_actual_match()const;
    [[nodiscard]] QVariantList previous_global_match()const;
    [[nodiscard]] QVariantList global_unchanged_match()const;
    [[nodiscard]] QVariantList global_review_match()const;
    [[nodiscard]] QVariantList search_preview_match()const;
    [[nodiscard]] QVariantList review_preview_match()const;
    [[nodiscard]] bool endpoint_button_mode()const noexcept{return endpoint_button_mode_||endpoint_direct_mode();}
    [[nodiscard]] bool endpoint_direct_mode()const noexcept{return direct_ordinary_product_||endpoint_direct_mode_;}
    [[nodiscard]] QStringList evaluating_dsp_types()const;
    [[nodiscard]] int evaluating_domain_mask()const;
    [[nodiscard]] bool breathing_active()const;
    [[nodiscard]] bool processing_profiles_available()const noexcept;
    [[nodiscard]] QString processing_profile_key()const;
    Q_INVOKABLE bool toggleProcessingProfile(const QString& key);
    [[nodiscard]] bool engine_menu_available()const noexcept;
    [[nodiscard]] bool engine_menu_editable()const;
    [[nodiscard]] QString engine_choice()const;
    [[nodiscard]] QString engine_result_text()const;
    Q_INVOKABLE bool selectEngine(const QString& name);
    // All values are captured once before dispatch; the ceiling is the
    // independent AutoMatch/M16 safety limit, never the WAV Export setting.
    // Product presents only the five artistic amounts. The independent
    // M16 safety policy is fixed at 0 dBTP, not an artistic parameter.
    Q_INVOKABLE bool startProduct(double total,double tonal,double dynamics,double stereo,
        double loudness);
    // Explicit endpoints. A domain invocation is a single search against
    // the CURRENT ordinary owner, not a simultaneous multi-domain request.
    // Successive explicit Apply operations implement the sequential path.
    Q_INVOKABLE bool startJoint();
    Q_INVOKABLE bool startBalance();
    Q_INVOKABLE bool startDomain(int domain);
    // Explicit native entry for research and regression tests.
    bool start(double total,double tonal,double dynamics,double stereo,
        double loudness,double ceiling);
    // Explicit native qualification entry; QML uses startProduct and the
    // compatibility-aware Product route selected by the application.
    bool start_canonical_for_qualification(double total,double tonal,double dynamics,double stereo,
        double loudness,double ceiling);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool adopt();
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    Q_INVOKABLE bool resume();
    Q_INVOKABLE void refresh();
signals:
    void changed();
private:
    std::shared_ptr<const std::atomic<bool>> rpDiagnosticActivity_;
    std::shared_ptr<const std::atomic<bool>> rpInterventionActivity_;
    [[nodiscard]] bool rp_diagnostic_active()const noexcept {
        return (rpDiagnosticActivity_&&rpDiagnosticActivity_->load(std::memory_order_acquire))||
            (rpInterventionActivity_&&rpInterventionActivity_->load(std::memory_order_acquire));
    }
    [[nodiscard]] bool owner()const;
    bool start_impl(double total,double tonal,double dynamics,double stereo,double loudness,double ceiling,bool canonical,bool direct_endpoint=false,bool balance_selection=false);
    [[nodiscard]] bool canonical_selected()const noexcept{return canonicalSelected_;}
    [[nodiscard]] bool can_change_canonical_history(bool redo) const;
    bool change_canonical_history(bool redo);
    // Historical readouts never extend numerical_evidence() or Apply authority.
    // A weak source identity prevents pinning full native PCM across projects.
    struct HistoryEvidence {
        std::weak_ptr<const render::RenderResult> prepared;
        std::uint64_t referenceRevision{};
        QString verification,diagnostics;
        QVariantList global;
        bool active{};
    };
    [[nodiscard]] bool history_context_current()const;
    [[nodiscard]] HistoryEvidence capture_history_evidence()const;
    HistoryEvidence historyEvidence_;
    // Presentation only; captured from measured current PCM before the next admitted AM.
    QVariantList previousGlobalMatch_;
    std::weak_ptr<const render::RenderResult> previousMatchPrepared_;
    std::uint64_t previousMatchReferenceRevision_{};
    Action::Controllers product_;
    const Action::Fanout& fanout_;
    AuditionSourceSelector& selector_;
    const GoldSelectionViewModel& gold_;
    Action action_;
    std::unique_ptr<l3_automatch::canonical::CleanProductAction> canonicalAction_;
    // Immutable composition-time selection, never an editable GUI setting.
    const bool direct_ordinary_product_;
    const bool product_parallel_default_;
    // Immutable native composition; never selected by QML or project data.
    const EngineComposition engine_composition_;
    // Process-local choice; never serialized into a project or changed during review.
    QString engine_choice_;
    [[nodiscard]] bool native_am_par_requested()const noexcept;
    const bool endpoint_button_mode_{qEnvironmentVariableIntValue("RGSML_AM_ENDPOINT_BUTTON_TEST")==1};
    const bool endpoint_direct_mode_{qEnvironmentVariableIntValue("RGSML_AM_ENDPOINT_DIRECT_TEST")==1};
    bool canonicalSelected_{};
    bool retirePreviousProject_{};
    l3_automatch::ProductRouteMode productRouteMode_{l3_automatch::ProductRouteMode::legacy_research};
    std::shared_ptr<l3_automatch::CandidateActivity> candidate_activity_;
    std::uint32_t activity_snapshot_{},requested_domain_bits_{};
    QPointer<PlaybackTransportViewModel> offline_transport_;
    bool direct_transport_stopped_{};
    std::shared_ptr<offline::PlaybackAdmission> offline_playback_=
        std::make_shared<offline::PlaybackAdmission>();
    const std::shared_ptr<offline::ProcessingProfilePreference> profile_preference_;
    void refresh_offline_playback();
    using TransferResult=core::Result<l3_automatch::ManualMatchTransferAudition>;
    std::shared_ptr<std::atomic<bool>> transfer_cancel_;
    std::future<TransferResult> transfer_worker_;
    std::shared_ptr<const l3_automatch::ManualMatchTransferAudition> transfer_candidate_;
    QString transfer_text_;
    std::uint64_t transfer_reference_revision_{};
    void poll_transfer();
    bool stop_transfer_listening_impl();
    void discard_transfer_impl();
    QTimer timer_;
    // Monotonic wall clock for this actual Product search, distinct from
    // native phase-duration accounting and later M13 verification.
    QElapsedTimer search_clock_;
    qint64 finished_search_ms_{-1};
    bool search_clock_running_{false};
    QString error_;
    std::uint64_t amount_revision_{};
    bool publishing_{};
    bool refreshing_{};
    // True only during final changed(), never during mutation/polling.
    // This is read permission for Balance, not command admission.
    bool refresh_snapshot_ready_{};
};
} // namespace rgsml::app
