#pragma once

#include <rgsml/project/project_snapshot.hpp>
#include <rgsml/project/m18_master_wav_preference.hpp>
#include "internal/l3_m12_product_materialization_receipt.hpp"
#include "internal/l3_m13_product_fresh_postmaterialization_probe.hpp"
#include "internal/l3_m13_provisional_verification_assessment.hpp"
#include "internal/l3_m13_provisional_report_codec.hpp"
#include <rgsml/core/resource_reference.hpp>

#include <QObject>
#include <QThread>
#include <QString>
#include <QUrl>
#include <QVariant>
#include <array>

#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <memory>
#include <utility>
#include <vector>

namespace rgsml::audio { class SourceResource; }
namespace rgsml::dsp { class ModuleRegistry; }
namespace rgsml::render { class RenderResult; }
namespace rgsml::app {
namespace internal { class RpOrdinaryProjectCommit; class RpDcReopenSourceDispatch; class RpDcReviewCoordinator; }

namespace l3_automatch {
struct NativeAutoMatchWorkerResult;
struct ManualMatchTransferCapture;
class ManualMatchTransferAudition;
struct ManualMatchTransferConfirmation;
struct ManualMatchTransferAdoptionDraft;
struct ManualMatchTransferHistory;
struct TransferredManualEditHistory;
}
namespace l3_automatch::m10_frozen { struct P2NativeProductWorkerScope; }
namespace l3_automatch::canonical { class CleanApplyTransaction; class CleanSessionCheckpoint; struct CleanApplyRequest; class CleanHistoryCursor; class ActualProductReadback; }
namespace l3_automatch::m12_frozen {
struct AcceptedPlanAndOwner;
struct M12ProjectTransactionExpected;
struct M12PreparedProjectTransaction;
struct M12ImmutableProductPreviewTicket;
}

namespace l3_automatch::m13_frozen {
class M13ActualNativeWorkerCompletion;
}

class SourceSelectionViewModel;
class GoldSelectionViewModel;
class AuditionRegionViewModel;
class PlaybackTransportViewModel;
class MasteringChainState;
class GainViewModel;
class EqViewModel;
class DspChainAdapterModel;
class MasteringPreviewController;
class MasterOutputRateState;

class ProjectSessionViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool canSaveProject READ can_save_project NOTIFY changed)
    Q_PROPERTY(QString errorMessage READ error_message NOTIFY changed)
    Q_PROPERTY(bool degraded READ degraded NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)
    Q_PROPERTY(QString projectDisplayName READ project_display_name NOTIFY changed)
    Q_PROPERTY(int m18WavEncodingIndex READ m18_wav_encoding_index NOTIFY changed)
    Q_PROPERTY(QVariantList autoMatchAmounts READ auto_match_amounts NOTIFY autoMatchAmountsChanged)

public:
    using UuidFactory = std::function<core::Uuid()>;

    ProjectSessionViewModel(SourceSelectionViewModel* source,
                            GoldSelectionViewModel* gold,
                            AuditionRegionViewModel* region,
                            PlaybackTransportViewModel* playback,
                            MasteringChainState* masteringChainState = nullptr,
                            GainViewModel* gainViewModel = nullptr,
                            EqViewModel* eqViewModel = nullptr,
                            MasteringPreviewController* previewController = nullptr,
                            UuidFactory uuidFactory = {},
                            QObject* parent = nullptr);

    ProjectSessionViewModel(SourceSelectionViewModel* source,
                            GoldSelectionViewModel* gold,
                            AuditionRegionViewModel* region,
                            PlaybackTransportViewModel* playback,
                            MasteringChainState* masteringChainState,
                            GainViewModel* gainViewModel,
                            EqViewModel* eqViewModel,
                            DspChainAdapterModel* adapterModel,
                            MasteringPreviewController* previewController = nullptr,
                            UuidFactory uuidFactory = {},
                            QObject* parent = nullptr);

    // Optional independent REFERENCE timeline. Install once on Qt owner,
    // before Project Open; no DSP or extra Project epoch authority.
    void set_reference_region_view_model(AuditionRegionViewModel* region);

    // M18 PREPRODUCTION: one opt-in Product-authoritative epoch gate
    // before the FIRST destructive Project-open or SaveAs publication.
    // No production caller installs this until all other mutators are
    // reconciled. This gate MUST be shared with SOURCE/MASTER admission.
    using M18ProjectMutationAdmission=std::function<core::Status(const char*)>;
    void set_private_m18_project_mutation_admission(
        M18ProjectMutationAdmission gate)
    {
        if(QThread::currentThread()!=thread()||m18ProjectOperationActive_)return;
        m18ProjectMutationAdmission_=std::move(gate);
        advance_rp_serial_gate_revision();
    }
    // M18 PREPRODUCTION: optional one-shot Product batch transaction,
    // acquired BEFORE stopping the transport and kept alive until the
    // entire Project-open function has returned (including error paths).
    // Product may install this INSTEAD of a per-step open admission.
    // This opaque RAII token must itself own the genuine exclusive epoch
    // batch lease and is never sent to a worker. No GUI caller sets it.
    using M18ProjectOpenBatchBegin=
        std::function<core::Result<std::shared_ptr<const void>>()>;
    void set_private_m18_project_open_batch_begin(
        M18ProjectOpenBatchBegin begin)
    {
        if(QThread::currentThread()!=thread()||m18ProjectOperationActive_)return;
        m18ProjectOpenBatchBegin_=std::move(begin);
        advance_rp_serial_gate_revision();
    }
    // A Project-open batch and a one-shot generic Project gate cannot be
    // installed together; SaveAs still needs a separate Product admission.
    // If a batch is configured without this additional SaveAs guard,
    // SaveAs MUST fail closed (never write an unguarded .rgsml file).
    using M18ProjectSaveAdmission=std::function<core::Status(const char*)>;
    void set_private_m18_project_save_admission(
        M18ProjectSaveAdmission gate)
    {
        if(QThread::currentThread()!=thread()||m18ProjectOperationActive_)return;
        m18ProjectSaveAdmission_=std::move(gate);
    }
    // Unlike a one-shot status admission, this Product-issued RAII token
    // holds a real exclusive mutation epoch across snapshot serialization,
    // file creation, postwrite verification and Project state publication.
    // Required whenever an M18 Project-open batch has been configured.
    using M18ProjectSaveBatchBegin=
        std::function<core::Result<std::shared_ptr<const void>>()>;
    void set_private_m18_project_save_batch_begin(
        M18ProjectSaveBatchBegin begin)
    {
        if(QThread::currentThread()!=thread()||m18ProjectOperationActive_)return;
        m18ProjectSaveBatchBegin_=std::move(begin);
        advance_rp_serial_gate_revision();
    }
    using M18CanonicalEpochProbe=std::function<bool(std::uint64_t)>;
    void set_private_canonical_epoch_probe(M18CanonicalEpochProbe probe)
    {
        if(QThread::currentThread()!=thread()||m18ProjectOperationActive_)return;
        m18CanonicalEpochProbe_=std::move(probe);
        advance_rp_serial_gate_revision();
    }
    // Read-only evidence probe: pure audition switches may preserve PCM evidence.
    // Never use this probe for checkpoint, Apply, Undo or export authorization.
    void set_private_canonical_readback_epoch_probe(M18CanonicalEpochProbe probe)
    {
        if(QThread::currentThread()!=thread()||m18ProjectOperationActive_)return;
        m18CanonicalReadbackEpochProbe_=std::move(probe);
    }
    [[nodiscard]] bool m18_open_batch_installed() const noexcept
    {return static_cast<bool>(m18ProjectOpenBatchBegin_);}
    [[nodiscard]] bool m18_save_batch_installed() const noexcept
    {return static_cast<bool>(m18ProjectSaveBatchBegin_);}
    [[nodiscard]] bool m18_project_one_shot_installed() const noexcept
    {return static_cast<bool>(m18ProjectMutationAdmission_);}
    [[nodiscard]] bool m18_save_one_shot_installed() const noexcept
    {return static_cast<bool>(m18ProjectSaveAdmission_);}
    void set_master_output_rate_state(MasterOutputRateState* state) noexcept {
        masterOutputRateState_ = state;
    }
    [[nodiscard]] bool can_save_project() const;
    // Restricted ordinary session only, before a physical RP mutation.
    // No implicit dismantling of REF_LINKED or transferred projects.
    [[nodiscard]] bool private_rp_prepared_replacement_available(
        const std::shared_ptr<const render::RenderResult>& predecessor) const;
    // Read-only, non-issuing development archive capture on the Project owner.
    // The returned exact snapshot may be shared with a prospective worker;
    // it does not authorize opening it or mint a physical mutation lease.
    [[nodiscard]] core::Result<std::shared_ptr<const project::ProjectSnapshot>>
    capture_private_rp_reopen_archive(const QUrl& selectedFile);
    // Read-only epoch reauthentication for prospective AutoHeal archive
    // reconstruction; no physical mutation admission or consent.
    [[nodiscard]] bool private_rp_reopen_epoch_current(std::uint64_t epoch)const {
        return QThread::currentThread()==thread()&&!m18ProjectOperationActive_&&
            !isCommittingProjectOpen_&&m18ProjectOpenBatchBegin_&&m18ProjectSaveBatchBegin_&&
            !m18ProjectMutationAdmission_&&m18CanonicalEpochProbe_&&epoch&&m18CanonicalEpochProbe_(epoch);
    }
    // Native nonpublishing preflight of the complete ordinary Project
    // envelope against the exact, guarded AutoHeal reconstruction offer.
    [[nodiscard]] bool preflight_private_rp_reopen(
        internal::RpDcReopenSourceDispatch& offer,std::uint64_t epoch);
    // Native development commit, restricted to an initially empty owner.
    // No public picker, issuing archive, or implicit permission.
    [[nodiscard]] bool commit_private_rp_reopen(
        internal::RpDcReopenSourceDispatch& offer,std::uint64_t epoch,bool explicitOwnerChoice);
    [[nodiscard]] bool is_committing_project_open() const noexcept { return isCommittingProjectOpen_; }
    // Borrowed only while the real Project-owned SOURCE child is executing.
    // No QML exposure, no registration outside the synchronous transaction.
    [[nodiscard]] internal::RpDcReopenSourceDispatch* private_rp_reopen_source_dispatch() const noexcept {
        if(QThread::currentThread()!=thread()||!m18ProjectOperationActive_||
           !isCommittingProjectOpen_)return nullptr;
        return rpReopenSourceDispatch_;
    }
    [[nodiscard]] QString error_message() const { return errorMessage_; }
    [[nodiscard]] bool degraded() const noexcept { return degraded_; }
    [[nodiscard]] QString status_text() const { return statusText_; }
    [[nodiscard]] QString project_display_name() const { return projectDisplayName_; }

    // Persist only an explicit user choice. This is NOT WAV publication,
    // a DSP change or a Master epoch authorization. It is read by the
    // Product Export action on the Qt owner thread at consent time.
    [[nodiscard]] int m18_wav_encoding_index() const noexcept {
        return m18OutputPreference_
            &&m18OutputPreference_->encoding
                ==project::M18MasterWavEncoding::IEEE_FLOAT32?1:0;
    }
    [[nodiscard]] std::uint64_t m18_pcm24_seed() const noexcept {
        return m18OutputPreference_
            &&m18OutputPreference_->encoding
                ==project::M18MasterWavEncoding::PCM24_TPDF
            &&m18OutputPreference_->pcm24_dither_seed
            ?*m18OutputPreference_->pcm24_dither_seed
            :project::M18MasterWavPreferenceCodec::default_pcm24_seed();
    }
    Q_INVOKABLE bool chooseM18WavEncoding(int index);
    [[nodiscard]] QVariantList auto_match_amounts() const;
    Q_INVOKABLE bool setAutoMatchAmounts(const QVariantList& amounts);

    Q_INVOKABLE void openProject(const QUrl& selectedFile);
    Q_INVOKABLE void saveProjectAs(const QUrl& selectedFile);
    Q_INVOKABLE void cancelProjectOpen() noexcept;
    Q_INVOKABLE void cancelProjectSave() noexcept;

    // Capture the live pre-search document under the same physical
    // owner lease; neither SaveAs nor a prior on-disk project is required.
    // No REF graph, receipt or history is installed by capture.
    [[nodiscard]] core::Result<project::ProjectSnapshot>
    capture_private_m12_search_baseline(bool require_owned_replacement=false);

    // Canonical Apply preproduction: synchronous owner-thread readback
    // with an unchanged physical epoch; never acquires a mutation lease.
    [[nodiscard]] core::Result<std::shared_ptr<const l3_automatch::canonical::CleanSessionCheckpoint>>
    capture_private_canonical_clean_checkpoint(
        const l3_automatch::canonical::CleanApplyTransaction& transaction,
        const l3_automatch::m10_frozen::P2NativeProductWorkerScope& owners);

    // Isolated Qt integration qualification only. No QML action or
    // production AutoMatch dispatch calls this provisional publisher.
    [[nodiscard]] core::Status apply_private_canonical_clean_for_qualification(
        const l3_automatch::canonical::CleanApplyRequest& request);
    // Read-only routing preflight. Does not mint an epoch or an Apply ticket.
    [[nodiscard]] bool private_canonical_clean_route_available(bool expanded_ordinary=false) const;
    [[nodiscard]] bool can_change_private_canonical_history(bool redo,std::uint64_t physicalEpoch) const;
    [[nodiscard]] core::Status change_private_canonical_history_for_qualification(
        bool redo,std::uint64_t physicalEpoch);
    // Read-only post-Apply evidence gate. The selector realization ID
    // must also be rechecked by the caller on the actual Qt owner.
    [[nodiscard]] core::Result<project::ProjectSnapshot> capture_private_canonical_current_project(
        const l3_automatch::canonical::ActualProductReadback& readback);
    [[nodiscard]] bool private_canonical_actual_readback_current(
        const l3_automatch::canonical::ActualProductReadback& readback);

    // M12 PRIVATE Qt-Product transaction, never directly Q_INVOKABLE.
    // Requires the existing real exclusive M18 Project mutation batch,
    // a pre-reviewed exact draft and the current immutable PREPARED PCM.
    // Failure must leave Project, ticket and Undo history unchanged.
    [[nodiscard]] core::Result<l3_automatch::m12_frozen::
        M12ProductMaterializationReceipt> apply_private_m12_materialization(
        const l3_automatch::m12_frozen::M12PreparedProjectTransaction& draft,
        std::shared_ptr<const dsp::ModuleRegistry> executionRegistry,
        std::shared_ptr<const render::RenderResult> preparedOwner);
    // Owner-thread handoff from the completed native worker. The
    // pre-search Project snapshot is not replaced by a fresh baseline.
    [[nodiscard]] core::Result<l3_automatch::m12_frozen::
        M12ProductMaterializationReceipt> apply_private_m12_current_native_search(
        const l3_automatch::NativeAutoMatchWorkerResult& worker,
        const l3_automatch::m12_frozen::AcceptedPlanAndOwner& accepted,
        const l3_automatch::m10_frozen::P2NativeProductWorkerScope& owners,
        const std::string& exactGeneration,
        const project::ProjectSnapshot& preSearchProject,
        core::Uuid linkedChainId,
        const l3_automatch::m12_frozen::M12ProjectTransactionExpected& expected);
    // Explicit, separately reviewed Fixed-only transaction. Positive
    // no-correction removes the exact owned REF segment; Amount zero
    // suspends its nodes without altering identities or parameters.
    [[nodiscard]] core::Status apply_private_m12_fixed_only_match(
        const project::ProjectSnapshot& expected,
        core::Uuid controller_id,core::Uuid linked_id,
        const std::shared_ptr<const render::RenderResult>& prepared,
        bool suspend_for_zero_amount);
    // Capture an exact candidate for the separate off-thread audition;
    // no live mutation or accepted solver receipt is issued by capture.
    [[nodiscard]] core::Result<std::shared_ptr<const l3_automatch::ManualMatchTransferCapture>>
    capture_private_manual_match_transfer(const core::Uuid& linked_instance);
    [[nodiscard]] bool private_manual_match_transfer_owner_current(
        const l3_automatch::ManualMatchTransferCapture& capture) const;
    [[nodiscard]] bool private_manual_match_transfer_still_current(
        const l3_automatch::ManualMatchTransferCapture& capture);
    // Nonpublishing GUI confirmation preflight. Any later adoption
    // must recapture and revalidate under the physical Product lease.
    [[nodiscard]] core::Result<std::shared_ptr<const l3_automatch::ManualMatchTransferAdoptionDraft>>
    prepare_private_manual_match_transfer_adoption(
        std::shared_ptr<const l3_automatch::ManualMatchTransferAudition> audition,
        const l3_automatch::ManualMatchTransferConfirmation& confirmation);
    [[nodiscard]] core::Status apply_private_manual_match_transfer(
        std::shared_ptr<const l3_automatch::ManualMatchTransferAudition> audition,
        const l3_automatch::ManualMatchTransferConfirmation& confirmation);
    [[nodiscard]] core::Status apply_private_transferred_manual_parameter_edit(
        const dsp::ModuleInstanceId& instance,
        const dsp::ModuleParameterPayload& replacement,
        std::optional<bool> userBypass=std::nullopt);
    [[nodiscard]] bool can_undo_private_transferred_manual_edit() const;
    [[nodiscard]] bool can_redo_private_transferred_manual_edit() const;
    [[nodiscard]] core::Status undo_private_transferred_manual_edit();
    [[nodiscard]] core::Status redo_private_transferred_manual_edit();
    [[nodiscard]] bool can_undo_private_manual_match_transfer() const;
    [[nodiscard]] bool can_redo_private_manual_match_transfer() const;
    [[nodiscard]] core::Status undo_private_manual_match_transfer();
    [[nodiscard]] core::Status redo_private_manual_match_transfer();
    // Non-mutating eligibility; actual operations recheck under M18.
    enum class M12CurrentMatchState {none,active,suspended,stale,manual_transfer};
    [[nodiscard]] M12CurrentMatchState private_m12_match_state() const;
    // Owner-only audition refresh after a successful M12 transition.
    void request_private_m12_audition_refresh();
    enum class M12AuditionPublication {not_connected,pending,ready,failed};
    [[nodiscard]] M12AuditionPublication private_m12_audition_publication() const;
    [[nodiscard]] QString private_m12_audition_publication_detail() const;
    // M21 read-only provenance, independent of export consent. Linked
    // render revisions need not equal the structural MANUAL revision.
    [[nodiscard]] bool private_m21_processed_scope_current(
        const std::shared_ptr<const render::RenderResult>& owner) const;
    [[nodiscard]] QString private_current_linked_pcm_sha256(
        const std::shared_ptr<const render::RenderResult>& owner) const;
    [[nodiscard]] bool can_undo_private_m12_materialization() const;
    [[nodiscard]] bool can_redo_private_m12_materialization() const;
    [[nodiscard]] bool can_resume_private_m12_suspension() const;
    [[nodiscard]] core::Status resume_private_m12_suspension();
    [[nodiscard]] core::Status undo_private_m12_materialization();
    [[nodiscard]] core::Status redo_private_m12_materialization();

    // M13 PRE-verifier: capture only on Product Qt owner, then run the
    // immutable full-Master DSP/analysis probe on a separate worker.
    // This does not perform M13 27-feature/QTP verification or qualify
    // the result as VERIFIED.
    [[nodiscard]] core::Result<l3_automatch::m13_frozen::
        M13ImmutableProductFreshProbeRequest>
    capture_private_m13_fresh_postmaterialization_probe(
        double independent_m16_safety_ceiling_db_tp);
    // Reauthentication AFTER numerical worker completion, on the Qt
    // Product owner. A stale job may retain its immutable PCM for audit
    // but must never be accepted as current verification evidence.
    [[nodiscard]] bool private_m13_fresh_probe_still_current(
        const l3_automatch::m13_frozen::
            M13ImmutableProductFreshProbeRequest& completed_request);
    // Worker completion on the Qt owner: only authentic live Product M12
    // state can be projected as CURRENT. The returned diagnosis remains
    // nonpublishing and cannot mint a VERIFIED report from provisional QTP.
    [[nodiscard]] l3_automatch::m13_frozen::M13ProvisionalAssessment
    assess_private_m13_completed_fresh_worker(
        const l3_automatch::m13_frozen::
            M13ImmutableProductFreshProbeRequest& request,
        const l3_automatch::m13_frozen::M13FreshProductMasterProbe& result,
        const l3_automatch::m13_frozen::M13TwentySevenConformance& native,
        const l3_automatch::m13_frozen::FullM08Comparison& proximity,
        bool independent_reference_and_scopes_current,
        l3_automatch::m13_frozen::MandatoryHardPredicate m11_protected,
        l3_automatch::m13_frozen::MandatoryHardPredicate other_hard_safety);
    // Owner-thread only: seal a diagnostic after actual post-worker
    // currentness admission. Never a persisted P01 VERIFIED report.
    [[nodiscard]] core::Result<
        l3_automatch::m13_frozen::M13ProvisionalDiagnosticEnvelope>
    seal_private_m13_provisional_diagnostic(
        const l3_automatch::m13_frozen::
            M13ImmutableProductFreshProbeRequest& request,
        const l3_automatch::m13_frozen::M13FreshProductMasterProbe& result,
        const l3_automatch::m13_frozen::M13TwentySevenConformance& native,
        const l3_automatch::m13_frozen::FullM08Comparison& proximity,
        bool independent_reference_and_scopes_current,
        l3_automatch::m13_frozen::MandatoryHardPredicate m11_protected,
        l3_automatch::m13_frozen::MandatoryHardPredicate other_hard_safety);

    // Seal only the immutable completion produced by the actual worker,
    // after rechecking the Product epoch and independent reference owner.
    [[nodiscard]] core::Result<
        l3_automatch::m13_frozen::M13ProvisionalDiagnosticEnvelope>
    seal_private_m13_actual_native_completion(
        const l3_automatch::m13_frozen::M13ActualNativeWorkerCompletion& completion);

signals:
    void autoMatchAmountsChanged();
    void autoMatchAmountsRestored();
    void changed();

private:
    friend class internal::RpOrdinaryProjectCommit;
    friend class internal::RpDcReviewCoordinator;
    [[nodiscard]] bool private_rp_replacement_state_preflight(
        const std::shared_ptr<const render::RenderResult>& predecessor,
        bool requireRuntimeRestoration) const;
    [[nodiscard]] bool private_rp_replacement_preflight(
        const std::shared_ptr<const render::RenderResult>& predecessor,
        bool requireRuntimeRestoration) const;
    // Native archive already loaded by the public entry; never reacquire
    // the Project-operation guard or reread the selected path here.
    [[nodiscard]] bool open_loaded_ordinary_project(project::ProjectSnapshot* ordinary,
        internal::RpDcReopenSourceDispatch* reopen=nullptr,bool preflightOnly=true);
    [[nodiscard]] core::Status adopt_project_source(audio::SourceResource candidate,
        const std::shared_ptr<const void>& projectBatch,
        internal::RpDcReopenSourceDispatch* reopen=nullptr);
    [[nodiscard]] core::Status admit_m18_project_mutation(
        const char* operation) const;
    [[nodiscard]] core::Result<std::shared_ptr<const void>>
    begin_m18_project_save() const;
    [[nodiscard]] core::Result<project::ProjectSnapshot> current_snapshot(
        const QString& destinationStem);
    [[nodiscard]] core::Uuid next_id();
    void publish_error(const core::Error& error);
    void clear_error();
    void invalidate_private_canonical_history() noexcept;
    enum class OrdinaryTopologyChange { removal, reset };
    [[nodiscard]] bool ordinary_topology_edit_available(bool allowUnsavedReset=false) const;
    [[nodiscard]] QString prepare_ordinary_reset_confirmation();
    void cancel_ordinary_reset_confirmation(const QString& token);
    [[nodiscard]] core::Status reset_ordinary_dsp_chain(const QString& token);
    [[nodiscard]] bool ordinary_reset_history_kind() const noexcept;
    [[nodiscard]] core::Status remove_ordinary_dsp(const dsp::ModuleInstanceId& id);
    [[nodiscard]] bool ordinary_removal_history_available(bool redo) const;
    [[nodiscard]] core::Status change_ordinary_removal_history(bool redo);
    [[nodiscard]] core::Status commit_ordinary_topology_change(
        MasteringChainState replacement,bool history_step,bool redo,
        OrdinaryTopologyChange kind=OrdinaryTopologyChange::removal);
    void on_source_changed();
    void on_gold_changed();
    void on_region_changed();
    void on_reference_region_changed();

    SourceSelectionViewModel* source_;
    GoldSelectionViewModel* gold_;
    AuditionRegionViewModel* region_;
    AuditionRegionViewModel* referenceRegion_{nullptr};
    PlaybackTransportViewModel* playback_;
    MasteringChainState* masteringChainState_{nullptr};
    GainViewModel* gainViewModel_{nullptr};
    EqViewModel* eqViewModel_{nullptr};
    DspChainAdapterModel* adapterModel_{nullptr};
    MasteringPreviewController* previewController_{nullptr};
    MasterOutputRateState* masterOutputRateState_{nullptr};
    std::optional<project::M18MasterWavPreference> m18OutputPreference_;
    std::optional<std::array<int,5>> autoMatchAmounts_;
    M18ProjectMutationAdmission m18ProjectMutationAdmission_;
    M18ProjectOpenBatchBegin m18ProjectOpenBatchBegin_;
    M18ProjectSaveAdmission m18ProjectSaveAdmission_;
    M18ProjectSaveBatchBegin m18ProjectSaveBatchBegin_;
    M18CanonicalEpochProbe m18CanonicalEpochProbe_;
    M18CanonicalEpochProbe m18CanonicalReadbackEpochProbe_;
    // Owner-thread only, scoped to one Open/Save command including
    // synchronous signals and filesystem readback. With any M18 policy
    // installed, nested Project operations fail before another admission.
    bool m18ProjectOperationActive_{false};
    // Private serial read-only preflight recursion fence; never a writer lease.
    bool rpSerialPreflightActive_{false};
    std::uint64_t rpSerialGateRevision_{1U};
    void advance_rp_serial_gate_revision()noexcept{
        if(rpSerialGateRevision_!=(std::numeric_limits<std::uint64_t>::max)())++rpSerialGateRevision_;
    }
    UuidFactory uuidFactory_;
    bool isCommittingProjectOpen_{false};
    internal::RpDcReopenSourceDispatch* rpReopenSourceDispatch_{nullptr};
    bool rpReopenQuarantined_{false};
    // Product session-local M12 ownership epoch. Not a project schema
    // revision or a DSP parameter counter. Invalidates M13 worker
    // results across Undo/Redo and identical-source Project reopen.
    std::uint64_t m12ProductOwnershipEpoch_{1U};
    // One exact, session-local topology Undo/Redo record. Any subsequent
    // unrelated owner/graph/project change makes it inapplicable.
    struct OrdinaryTopologyHistory final {
        std::shared_ptr<const MasteringChainState> before,after,expected;
        project::ProjectSnapshot expectedProject;
        std::shared_ptr<const render::RenderResult> prepared;
        std::uint64_t epoch{};
        bool applied{true};
        OrdinaryTopologyChange kind{OrdinaryTopologyChange::removal};
    };
    std::optional<OrdinaryTopologyHistory> ordinaryTopologyHistory_;
    // One consumed owner-scoped confirmation, never a QML-held graph or
    // mutation lease. A changed owner/graph/prepared PCM forces reconfirmation.
    struct OrdinaryResetConfirmation final {
        QString token;
        std::shared_ptr<const MasteringChainState> graph;
        std::weak_ptr<const render::RenderResult> prepared;
        std::uint64_t epoch{};
        std::optional<core::Uuid> projectId,sourceId;
    };
    std::optional<OrdinaryResetConfirmation> ordinaryResetConfirmation_;
    std::uint64_t ordinaryResetSerial_{};
    std::shared_ptr<const l3_automatch::canonical::CleanHistoryCursor> canonicalHistory_;
    std::uint64_t canonicalHistoryEpoch_{};
    std::shared_ptr<const render::RenderResult> canonicalHistoryPrepared_;
    [[nodiscard]] bool private_manual_match_transfer_history_current(bool applied) const;
    [[nodiscard]] core::Status change_private_manual_match_transfer_history(bool apply);
    std::shared_ptr<const l3_automatch::ManualMatchTransferHistory> manualTransferHistory_;
    std::uint64_t manualTransferHistoryEpoch_{};
    bool manualTransferHistoryApplied_{false};
    [[nodiscard]] bool private_transferred_manual_edit_history_current(bool redo) const;
    [[nodiscard]] core::Status change_private_transferred_manual_edit_history(bool redo);
    std::vector<std::shared_ptr<const l3_automatch::TransferredManualEditHistory>> manualEditUndo_;
    std::vector<std::shared_ptr<const l3_automatch::TransferredManualEditHistory>> manualEditRedo_;
    std::optional<project::ProjectSnapshot> opened_;
    struct M12MaterializationHistoryEntry final {
        project::ProjectSnapshot before;
        project::ProjectSnapshot after;
        std::shared_ptr<const l3_automatch::m12_frozen::
            M12ImmutableProductPreviewTicket> beforeTicket;
        std::shared_ptr<const l3_automatch::m12_frozen::
            M12ImmutableProductPreviewTicket> afterTicket;
        std::optional<l3_automatch::m12_frozen::
            M12ProductMaterializationReceipt> receipt;
    };
    // Product-owned exact snapshots, not a parallel DSP engine.
    std::vector<M12MaterializationHistoryEntry> m12UndoHistory_;
    std::vector<M12MaterializationHistoryEntry> m12RedoHistory_;
    // Exact independent Product readback of an adopted persisted replay.
    // This binds the actual graph to its current ticket without claiming
    // a NEW M12 materialization receipt or fresh numerical verification.
    std::optional<project::ProjectSnapshot> m12ExactReplayReadback_;
    // Never an executable or resumable ticket after a dependency change.
    // Retains the prior exact graph identity for a state-only stale rebind.
    std::shared_ptr<const l3_automatch::m12_frozen::RestoredM12NativeReplayPlan>
        m12RetiredReplayIdentity_;
    std::optional<core::Uuid> projectId_;
    std::optional<core::Uuid> sourceId_;
    std::optional<core::Uuid> goldId_;
    std::optional<core::Uuid> referenceId_;
    std::optional<core::Uuid> regionId_;
    std::optional<core::Uuid> clearedRegionId_;
    std::optional<core::Uuid> referenceRegionId_;
    std::optional<core::ResourceReference> lastSource_;
    std::optional<core::ResourceReference> lastGold_;
    bool degraded_{false};
    bool sessionChainMaterialized_{false};
    QString projectDisplayName_;
    QString errorMessage_;
    QString statusText_;
};

}  // namespace rgsml::app
