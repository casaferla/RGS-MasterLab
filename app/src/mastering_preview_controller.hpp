#pragma once

#include "mastering_chain_state.hpp"

#include <rgsml/core/result.hpp>
#include <rgsml/dsp/module_execution_binding.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/processing_chain.hpp>
#include <rgsml/render/render_result.hpp>

#include <QObject>
#include <QString>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace rgsml::app {
namespace l3_automatch { class ManualMatchTransferPreviewTicket; }
namespace l3_automatch::m12_frozen {
struct M12ImmutableProductPreviewTicket;
}

class MasteringPreviewController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(quint64 previewGeneration READ preview_generation NOTIFY changed)
    Q_PROPERTY(QString previewStatus READ preview_status NOTIFY changed)
    Q_PROPERTY(QString previewError READ preview_error NOTIFY changed)

public:
    using PreparedSnapshotProvider = std::function<std::shared_ptr<const render::RenderResult>()>;
    using ProcessedRealizationPublisher = std::function<core::Status(render::RenderResult)>;
    using AcceptedProcessedProvider =
        std::function<std::shared_ptr<const render::RenderResult>()>;

    struct PreviewJob final {
        std::uint64_t generation{0};
        std::shared_ptr<const render::RenderResult> preparedSnapshot;
        dsp::ProcessingChain chain;
        std::vector<dsp::ModuleExecutionBinding> bindings;
        // Immutable registry snapshot corresponding to this exact chain.
        // Keeps the P2 opt-in factory alive through the worker lifetime.
        std::shared_ptr<const dsp::ModuleRegistry> registry;
        // Present only after a future real Product M12 ownership gate.
        // A copied immutable ticket cannot be retargeted mid-render.
        std::shared_ptr<const l3_automatch::m12_frozen::
            M12ImmutableProductPreviewTicket> m12ReplayTicket;
        std::shared_ptr<const l3_automatch::ManualMatchTransferPreviewTicket> transferTicket{};
        // A superseded or retired generation may stop native rendering.
        std::shared_ptr<std::atomic<bool>> cancellation{};
    };

    using PreviewExecutor = std::function<core::Result<render::RenderResult>(const PreviewJob& job)>;

    explicit MasteringPreviewController(
        MasteringChainState* chainState = nullptr,
        PreparedSnapshotProvider snapshotProvider = nullptr,
        ProcessedRealizationPublisher publisher = nullptr,
        QObject* parent = nullptr);
    ~MasteringPreviewController() override;

    MasteringPreviewController(const MasteringPreviewController&) = delete;
    MasteringPreviewController& operator=(const MasteringPreviewController&) = delete;

    void set_chain_state(MasteringChainState* chainState) noexcept;
    void set_snapshot_provider(PreparedSnapshotProvider snapshotProvider);
    void set_publisher(ProcessedRealizationPublisher publisher);
    // The exact accepted immutable PCM is read ONLY after a successful
    // Product publisher callback, on the Qt owner thread. No copy of PCM.
    void set_accepted_processed_provider(AcceptedProcessedProvider provider);
    void set_preview_executor(PreviewExecutor executor);
    // Owner-thread Product admission; also covers cancelled work still draining.
    void bind_rp_intervention_activity(std::shared_ptr<const std::atomic<bool>> activity);
    [[nodiscard]] bool native_work_outstanding() const;
    // Opt-in Product seam only; NOT a Q_INVOKABLE and not installed
    // by default. Source/Project writer must authorize its future use.
    // Replacing it invalidates any old accepted PROCESSED generation.
    void set_private_m12_product_preview_ticket(
        std::shared_ptr<const l3_automatch::m12_frozen::
            M12ImmutableProductPreviewTicket> ticket);
    // Distinct provisional graph; installing it revokes accepted M12 identity.
    // The owner must already have staged the exact MANUAL after-state.
    [[nodiscard]] bool set_private_manual_transfer_preview_ticket(
        std::shared_ptr<const l3_automatch::ManualMatchTransferPreviewTicket> ticket);
    [[nodiscard]] std::shared_ptr<const l3_automatch::ManualMatchTransferPreviewTicket>
    private_manual_transfer_preview_ticket() const noexcept {return transferTicket_;}
    [[nodiscard]] bool private_manual_transfer_owner_matches(
        const MasteringChainState& candidate) const;
    using TransferredParameterEditor=std::function<core::Status(
        const dsp::ModuleInstanceId&,const dsp::ModuleParameterPayload&,std::optional<bool>)>;
    void set_private_transferred_parameter_editor(TransferredParameterEditor editor);
    [[nodiscard]] bool can_edit_private_transferred_parameter(const dsp::ModuleInstanceId& id) const noexcept;
    [[nodiscard]] core::Status edit_private_transferred_parameter(
        const dsp::ModuleInstanceId& id,const dsp::ModuleParameterPayload& payload,
        std::optional<bool> userBypass=std::nullopt);
    using TransferredEditHistoryQuery=std::function<bool(bool)>;
    using TransferredEditHistoryAction=std::function<core::Status(bool)>;
    void set_private_transferred_edit_history(TransferredEditHistoryQuery query,
        TransferredEditHistoryAction action);
    [[nodiscard]] bool can_change_private_transferred_edit_history(
        const dsp::ModuleInstanceId& id,bool redo) const noexcept;
    [[nodiscard]] core::Status change_private_transferred_edit_history(
        const dsp::ModuleInstanceId& id,bool redo);
    // Owner-thread inspection only. Source/Reference transitions must
    // revoke a linked realization before an unrelated Project loads.
    [[nodiscard]] bool has_private_m12_product_preview_ticket()
        const noexcept {return static_cast<bool>(m12ReplayTicket_);}
    // Owner-only immutable identity for ProjectSession's atomic M12
    // commit / Undo / Redo. Never a QML-visible mutation capability.
    [[nodiscard]] std::shared_ptr<const l3_automatch::m12_frozen::
        M12ImmutableProductPreviewTicket>
    private_m12_product_preview_ticket() const noexcept
    {return m12ReplayTicket_;}
    // Read-only linked editor inspection must use the actual installed
    // MANUAL chain and registry owner, never an equivalent foreign copy.
    [[nodiscard]] bool private_m12_linked_editor_owner_matches(
        const MasteringChainState& candidate) const noexcept;
    // Research-only timing evidence, never used in ordinary Product builds.
    // Call once on the owner thread before scheduling any preview jobs.
    void set_research_p2_timing_log_path(QString path);

    [[nodiscard]] const PreparedSnapshotProvider& snapshot_provider() const noexcept { return snapshotProvider_; }
    [[nodiscard]] std::uint64_t preview_generation() const noexcept;
    [[nodiscard]] QString preview_status() const;
    [[nodiscard]] QString preview_error() const;
    [[nodiscard]] std::uint64_t stale_results_discarded() const noexcept;
    // Exact Product MANUAL owner proof for M21: an old PROCESSED PCM
    // cannot be analyzed under new parameter-only DSP settings merely
    // because ProcessingChain::revision() remains unchanged.
    [[nodiscard]] bool published_preview_matches_current_bindings() const;
    [[nodiscard]] bool published_preview_is_exact_owner(const std::shared_ptr<const render::RenderResult>& owner) const;
    [[nodiscard]] QString published_linked_pcm_sha256(const std::shared_ptr<const render::RenderResult>& owner) const;

    // Only the actual Product publisher can satisfy audition closure.
    [[nodiscard]] bool has_processed_publisher() const noexcept
    {return static_cast<bool>(publisher_)&&static_cast<bool>(acceptedProcessedProvider_);}

    // Restricted ordinary-RP consumer seam. Called on the Product owner
    // after an authorized exact PREPARED replacement and before requesting
    // a new preview. Never silently retire linked/transfer ticket owners.
    // Separate read-only serial qualification; no preview retirement.
    [[nodiscard]] bool private_rp_serial_owner_state(
        const std::shared_ptr<const render::RenderResult>& predecessor) const;
    [[nodiscard]] bool private_rp_serial_can_replace_prepared(
        const std::shared_ptr<const render::RenderResult>& predecessor) const;
    [[nodiscard]] std::uint64_t private_rp_snapshot_provider_revision()const noexcept{
        return rpSnapshotProviderRevision_;
    }
    [[nodiscard]] bool private_rp_can_replace_prepared(
        const std::shared_ptr<const render::RenderResult>& predecessor) const;
    [[nodiscard]] bool private_rp_retire_previous_prepared_preview(
        const std::shared_ptr<const render::RenderResult>& predecessor,
        const std::shared_ptr<const render::RenderResult>& replacement);

    Q_INVOKABLE void request_preview();

signals:
    void changed();

private:
    void invalidate_preview_for_ticket_change();
    void worker_loop();
    void publish_preview_result(
        std::uint64_t generation,
        std::shared_ptr<core::Result<render::RenderResult>> outcome,QString nativeDigest);

    MasteringChainState* chainState_{nullptr};
    PreparedSnapshotProvider snapshotProvider_;
    std::uint64_t rpSnapshotProviderRevision_{1U};
    ProcessedRealizationPublisher publisher_;
    AcceptedProcessedProvider acceptedProcessedProvider_;
    PreviewExecutor previewExecutor_;
    TransferredParameterEditor transferredParameterEditor_;
    TransferredEditHistoryQuery transferredEditHistoryQuery_;
    TransferredEditHistoryAction transferredEditHistoryAction_;
    std::shared_ptr<const l3_automatch::m12_frozen::
        M12ImmutableProductPreviewTicket> m12ReplayTicket_;
    std::shared_ptr<const l3_automatch::ManualMatchTransferPreviewTicket> transferTicket_;
    // The immutable MANUAL Product registry is not necessarily the
    // extended REF_LINKED execution registry. Fence the former when
    // accepting worker results; execute the full replay with the latter.
    std::shared_ptr<const dsp::ModuleRegistry> m12ManualRegistryOwner_;
    MasteringChainState* m12ManualChainOwner_{nullptr};
    dsp::ModuleRegistry registry_{*dsp::ModuleRegistry::create_dsp_package_v1().value()};

    std::uint64_t previewGeneration_{0};
    std::uint64_t staleResultsDiscarded_{0};
    QString previewStatus_{QStringLiteral("IDLE")};
    QString previewError_;
    std::uint64_t acceptedPreviewGeneration_{0};
    std::vector<dsp::ModuleExecutionBinding> pendingPreviewBindings_{};
    std::vector<dsp::ModuleExecutionBinding> acceptedPreviewBindings_{};
    // An accepted output is a function of the EXACT PREPARED PCM owner,
    // complete instance activation/structural revision, and Product
    // MANUAL chain owner, not just the parameter execution bindings.
    // Observe Product PCM ownership without pinning a previous song
    // in RAM after Source replacement or Preview cancellation.
    std::weak_ptr<const render::RenderResult> pendingPreviewPreparedOwner_;
    std::weak_ptr<const render::RenderResult> acceptedPreviewPreparedOwner_;
    std::vector<dsp::ModuleInstance> pendingPreviewNodes_;
    std::vector<dsp::ModuleInstance> acceptedPreviewNodes_;
    std::uint64_t pendingPreviewChainRevision_{};
    std::uint64_t acceptedPreviewChainRevision_{};
    MasteringChainState* pendingPreviewChainOwner_{nullptr};
    MasteringChainState* acceptedPreviewChainOwner_{nullptr};
    std::weak_ptr<const render::RenderResult> acceptedPreviewOwner_{};
    QString acceptedLinkedPcmDigest_;

    std::shared_ptr<const std::atomic<bool>> rpInterventionActivity_;
    mutable std::mutex workerMutex_;
    bool workerActive_{false}; // workerMutex_
    std::condition_variable workerCond_;
    std::optional<PreviewJob> pendingJob_;
    std::shared_ptr<std::atomic<bool>> latestCancellation_; // workerMutex_
    bool workerStopping_{false};
    std::jthread workerThread_;
    QString researchP2TimingLogPath_;
};

}  // namespace rgsml::app
