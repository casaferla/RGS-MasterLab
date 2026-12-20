#pragma once

#include "compressor_view_model.hpp"
#include "dsp_module_adapter.hpp"
#include "eq_view_model.hpp"
#include "gain_view_model.hpp"
#include "mastering_chain_state.hpp"
#include "stereo_ms_view_model.hpp"

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QString>
#include <QVariantList>

#include <functional>
#include <memory>
#include <vector>

namespace rgsml::app {

class AuditionSourceSelector;
class PlaybackTransportViewModel;

class DspChainAdapterModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList modules READ modules NOTIFY changed)
    Q_PROPERTY(QString selectedInstanceId READ selected_instance_id WRITE selectModuleByInstanceId NOTIFY changed)
    Q_PROPERTY(int selectedIndex READ selected_index WRITE setSelectedIndex NOTIFY changed)
    Q_PROPERTY(DspModuleAdapter* selectedModule READ selected_module NOTIFY changed)
    Q_PROPERTY(DspModuleAdapter* activeModule READ active_module NOTIFY changed)
    Q_PROPERTY(QString workflowContext READ workflow_context NOTIFY changed)

public:
    explicit DspChainAdapterModel(
        GainViewModel* gainViewModel = nullptr,
        EqViewModel* eqViewModel = nullptr,
        CompressorViewModel* compressorViewModel = nullptr,
        MasteringChainState* chainState = nullptr,
        QString workflowContext = QStringLiteral("Mastering"),
        QObject* parent = nullptr,
        StereoMsViewModel* stereoMsViewModel = nullptr,
        bool includeTruePeakAnalysis = false,
        TerminalLimiterState* terminalLimiterState = nullptr,
        TerminalLimiterViewModel* terminalLimiterViewModel = nullptr,
        QObject* terminalMonitorViewModel = nullptr,
        MasteringPreviewController* p2PreviewController = nullptr);

    explicit DspChainAdapterModel(
        GainViewModel* gainViewModel,
        EqViewModel* eqViewModel,
        MasteringChainState* chainState,
        QString workflowContext = QStringLiteral("Mastering"),
        QObject* parent = nullptr)
        : DspChainAdapterModel(gainViewModel, eqViewModel, nullptr, chainState, std::move(workflowContext), parent) {}
    ~DspChainAdapterModel() override = default;

    [[nodiscard]] QVariantList modules() const;
    [[nodiscard]] QString selected_instance_id() const;
    [[nodiscard]] int selected_index() const noexcept;
    [[nodiscard]] DspModuleAdapter* selected_module() const noexcept;
    [[nodiscard]] DspModuleAdapter* active_module() const noexcept;
    [[nodiscard]] QString workflow_context() const { return workflowContext_; }

    Q_INVOKABLE void setSelectedIndex(int index);
    Q_INVOKABLE void selectModuleByInstanceId(const QString& instanceId);

    // Explicit owner hook, deliberately absent until the complete topology
    // transaction (project, preview and Undo) is installed and qualified.
    using OrdinaryRemovalHandler=std::function<core::Status(const dsp::ModuleInstanceId&)>;
    using OrdinaryRemovalAvailability=std::function<bool()>;
    using OrdinaryRemovalHistoryAvailability=std::function<bool(bool)>;
    using OrdinaryRemovalHistoryHandler=std::function<core::Status(bool)>;
    void bindOrdinaryRemovalHandler(OrdinaryRemovalHandler handler,
        OrdinaryRemovalAvailability available={},
        OrdinaryRemovalHistoryAvailability historyAvailable={},
        OrdinaryRemovalHistoryHandler historyHandler={});
    Q_INVOKABLE bool isOrdinaryRemovalTarget(const QString& instanceId) const;
    Q_INVOKABLE bool canRemoveOrdinaryModule(const QString& instanceId) const;
    Q_INVOKABLE bool requestRemoveOrdinaryModule(const QString& instanceId);
    Q_INVOKABLE bool canChangeOrdinaryRemovalHistory(bool redo) const;
    Q_INVOKABLE bool requestChangeOrdinaryRemovalHistory(bool redo);
    using OrdinaryResetPrepare=std::function<QString()>;
    using OrdinaryResetCancel=std::function<void(const QString&)>;
    using OrdinaryResetHandler=std::function<core::Status(const QString&)>;
    void bindOrdinaryResetHandler(OrdinaryRemovalAvailability available,
        OrdinaryResetPrepare prepare,OrdinaryResetCancel cancel,
        OrdinaryResetHandler handler,OrdinaryRemovalAvailability resetHistory);
    Q_INVOKABLE bool canResetOrdinaryChain() const;
    Q_INVOKABLE QString prepareOrdinaryChainReset();
    Q_INVOKABLE void cancelOrdinaryChainReset(const QString& token);
    Q_INVOKABLE bool requestResetOrdinaryChain(const QString& token);
    Q_INVOKABLE bool ordinaryHistoryIsReset() const;
    void bindOriginProvider(DspModuleAdapter::OriginProvider provider);


    // Call after canonical Product owner is constructed, before Main QML.
    // Three independent non-processing GUI rows, never project DSP instances.
    void bindAnalysisStatusViewModel(QObject* statusVm);
    // Legacy monitor editor is retained for isolated diagnostics only.
    void setLegacyMonitorRowVisible(bool visible);

    // Explicit opt-in until the shared Product QML host supports both
    // linked editor keys. Never infer it from the optional P2 controller.
    void bindLinkedEditorPreviewController(MasteringPreviewController* preview);
    void bindLinkedEditorActivity(AuditionSourceSelector* selector,PlaybackTransportViewModel* transport);

    void enableProductP2Slot(dsp::ModuleInstanceId id);
    // Clear only at a successful project identity replacement, not at
    // ordinary refresh, match adoption or undo/redo.
    void resetProductP2DraftForProjectOpen(
        const std::optional<dsp::StreamingTruePeakLimiterParameters>& draft=std::nullopt);
    [[nodiscard]] bool has_product_p2_slot()const noexcept{return productP2Draft_!=nullptr;}
    [[nodiscard]] std::optional<dsp::StreamingTruePeakLimiterParameters> product_p2_draft_for_save()const;
    // Expanded project admission requires a writable editor for each
    // additional instance and the same preview owner as ProjectSession.
    [[nodiscard]] bool supports_expanded_ordinary_editors(const MasteringChainState& candidate,
        const MasteringPreviewController* preview) const noexcept;
    void refreshFromAuthority();
    void resetForNewSource();

signals:
    void changed();
    void ordinaryRemovalRejected(const QString& reason);
    void ordinaryResetRejected(const QString& reason);
    void ordinaryRemovalAvailabilityChanged();

private:
    void rebuild_adapters_from_authority();
    void reconcile_linked_editor_rows();

    GainViewModel* gainViewModel_{nullptr};
    EqViewModel* eqViewModel_{nullptr};
    CompressorViewModel* compressorViewModel_{nullptr};
    StereoMsViewModel* stereoMsViewModel_{nullptr};
    MasteringPreviewController* p2PreviewController_{nullptr};
    QPointer<MasteringPreviewController> linkedEditorPreviewController_;
    QMetaObject::Connection linkedEditorConnection_;
    QPointer<AuditionSourceSelector> linkedActivitySelector_;
    QPointer<PlaybackTransportViewModel> linkedActivityTransport_;
    std::weak_ptr<const l3_automatch::m12_frozen::M12ImmutableProductPreviewTicket>
        lastLinkedEditorOwner_;
    std::weak_ptr<const l3_automatch::ManualMatchTransferPreviewTicket> lastProvisionalEditorOwner_;
    QStringList lastLinkedEditorIds_;
    std::optional<dsp::ModuleInstanceId> productP2SlotId_;
    std::shared_ptr<std::optional<dsp::StreamingTruePeakLimiterParameters>> productP2Draft_;
    bool includeTruePeakAnalysis_{false};
    TerminalLimiterState* terminalLimiterState_{nullptr};
    TerminalLimiterViewModel* terminalLimiterViewModel_{nullptr};
    QObject* terminalMonitorViewModel_{nullptr};
    bool legacyMonitorRowVisible_{true};
    QObject* analysisStatusViewModel_{nullptr};
    MasteringChainState* chainState_{nullptr};
    OrdinaryRemovalHandler ordinaryRemovalHandler_;
    OrdinaryRemovalAvailability ordinaryRemovalAvailable_;
    OrdinaryRemovalHistoryAvailability ordinaryRemovalHistoryAvailable_;
    OrdinaryRemovalHistoryHandler ordinaryRemovalHistoryHandler_;
    OrdinaryRemovalAvailability ordinaryResetAvailable_,ordinaryResetHistory_;
    OrdinaryResetPrepare ordinaryResetPrepare_;
    OrdinaryResetCancel ordinaryResetCancel_;
    OrdinaryResetHandler ordinaryResetHandler_;
    DspModuleAdapter::OriginProvider originProvider_;
    QString workflowContext_;

    std::vector<std::unique_ptr<DspModuleAdapter>> moduleAdapters_;
    QString selectedInstanceId_;
    QString selectedTypeId_;
};

}  // namespace rgsml::app
