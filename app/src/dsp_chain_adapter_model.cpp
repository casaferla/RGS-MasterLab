#include "dsp_chain_adapter_model.hpp"
#include "internal/l3_linked_dsp_module_adapter.hpp"

#include <QVariant>

namespace rgsml::app {

DspChainAdapterModel::DspChainAdapterModel(
    GainViewModel* gainViewModel,
    EqViewModel* eqViewModel,
    CompressorViewModel* compressorViewModel,
    MasteringChainState* chainState,
    QString workflowContext,
    QObject* parent,
    StereoMsViewModel* stereoMsViewModel,
    bool includeTruePeakAnalysis,
    TerminalLimiterState* terminalLimiterState,
    TerminalLimiterViewModel* terminalLimiterViewModel,
    QObject* terminalMonitorViewModel,
    MasteringPreviewController* p2PreviewController)
    : QObject(parent)
    , gainViewModel_(gainViewModel)
    , eqViewModel_(eqViewModel)
    , compressorViewModel_(compressorViewModel)
    , stereoMsViewModel_(stereoMsViewModel)
    , p2PreviewController_(p2PreviewController)
    , includeTruePeakAnalysis_(includeTruePeakAnalysis)
    , terminalLimiterState_(terminalLimiterState)
    , terminalLimiterViewModel_(terminalLimiterViewModel)
    , terminalMonitorViewModel_(terminalMonitorViewModel)
    , chainState_(chainState)
    , workflowContext_(std::move(workflowContext))
{
    rebuild_adapters_from_authority();
}

void DspChainAdapterModel::rebuild_adapters_from_authority()
{
    const bool selectedWasLinkedInstance=lastLinkedEditorIds_.contains(selectedInstanceId_);
    moduleAdapters_.clear();

    lastLinkedEditorOwner_.reset();
    lastProvisionalEditorOwner_.reset();
    lastLinkedEditorIds_.clear();
    const auto linked=(linkedEditorPreviewController_&&chainState_)
        ?l3_automatch::inspect_current_linked_editors(
            *linkedEditorPreviewController_,*chainState_)
        :std::nullopt;
    bool linkedAppended=false;
    const auto appendLinked=[&] {
        if(linkedAppended)return;
        linkedAppended=true;
        if(!linked||linked->empty())return;
        lastLinkedEditorOwner_=linked->front().exact_owner;
        lastProvisionalEditorOwner_=linked->front().provisional_owner;
        for(const auto& snapshot:*linked) {
            auto adapter=std::make_unique<l3_automatch::LinkedDspModuleAdapter>(
                snapshot,*linkedEditorPreviewController_,*chainState_,workflowContext_);
            adapter->bind_activity(linkedActivitySelector_.data(),linkedActivityTransport_.data());
            lastLinkedEditorIds_.append(adapter->instance_id());
            connect(adapter.get(),&DspModuleAdapter::changed,
                this,&DspChainAdapterModel::changed);
            moduleAdapters_.push_back(std::move(adapter));
        }
    };

    if (chainState_ != nullptr) {
        for (const auto& instance : chainState_->instances()) {
            const auto typeId = instance.module_type_id();
            if (typeId == "rgsml.dsp.gain") {
                std::unique_ptr<GainViewModel> extra;
                auto* editor=gainViewModel_;
                if(instance.instance_id()!=chainState_->gain_instance_id()){
                    auto* preview=p2PreviewController_?p2PreviewController_:
                        (gainViewModel_?gainViewModel_->preview_controller():nullptr);
                    if(!preview)continue; // never alias a secondary row to the primary editor
                    extra=std::make_unique<GainViewModel>(chainState_,preview,nullptr,instance.instance_id());
                    editor=extra.get();
                }
                auto gainAdapter = std::make_unique<InputGainModuleAdapter>(editor, chainState_, workflowContext_);
                if(extra){extra->setParent(gainAdapter.get());extra.release();}
                connect(gainAdapter.get(), &DspModuleAdapter::changed, this, &DspChainAdapterModel::changed);
                moduleAdapters_.push_back(std::move(gainAdapter));
            } else if (typeId == "rgsml.dsp.parametric-eq" || typeId == "rgsml.dsp.multiband-eq") {
                std::unique_ptr<EqViewModel> extra;
                auto* editor=eqViewModel_;
                if(instance.instance_id()!=chainState_->eq_instance_id()){
                    auto* preview=p2PreviewController_?p2PreviewController_:
                        (eqViewModel_?eqViewModel_->preview_controller():nullptr);
                    if(!preview)continue;
                    extra=std::make_unique<EqViewModel>(chainState_,preview,EqViewModel::IdGenerator{},nullptr,instance.instance_id());
                    editor=extra.get();
                }
                auto eqAdapter = std::make_unique<ParametricEqModuleAdapter>(editor, chainState_, workflowContext_);
                if(extra){extra->setParent(eqAdapter.get());extra.release();}
                connect(eqAdapter.get(), &DspModuleAdapter::changed, this, &DspChainAdapterModel::changed);
                moduleAdapters_.push_back(std::move(eqAdapter));
            } else if (typeId == "rgsml.dsp.dynamic-eq") {
                auto adapter=std::make_unique<ManualDynamicEqModuleAdapter>(
                    chainState_,p2PreviewController_,workflowContext_,nullptr,instance.instance_id());
                adapter->bind_manual_activity(chainState_,p2PreviewController_,linkedActivitySelector_.data(),linkedActivityTransport_.data());
                connect(adapter.get(),&DspModuleAdapter::changed,
                        this,&DspChainAdapterModel::changed);
                moduleAdapters_.push_back(std::move(adapter));
            } else if (typeId == "rgsml.dsp.transient-shaper") {
                auto adapter=std::make_unique<ManualTransientShaperModuleAdapter>(
                    chainState_,p2PreviewController_,workflowContext_,nullptr,instance.instance_id());
                adapter->bind_manual_activity(chainState_,p2PreviewController_,linkedActivitySelector_.data(),linkedActivityTransport_.data());
                connect(adapter.get(),&DspModuleAdapter::changed,
                        this,&DspChainAdapterModel::changed);
                moduleAdapters_.push_back(std::move(adapter));
            } else if (typeId == "rgsml.dsp.compressor") {
                std::unique_ptr<CompressorViewModel> extra;
                auto* editor=compressorViewModel_;
                if(instance.instance_id()!=chainState_->compressor_instance_id()){
                    auto* preview=p2PreviewController_?p2PreviewController_:
                        (compressorViewModel_?compressorViewModel_->preview_controller():nullptr);
                    if(!preview)continue;
                    extra=std::make_unique<CompressorViewModel>(chainState_,preview,nullptr,instance.instance_id());
                    editor=extra.get();
                }
                auto compAdapter = std::make_unique<CompressorModuleAdapter>(editor, chainState_, workflowContext_);
                if(extra){extra->setParent(compAdapter.get());extra.release();}
                connect(compAdapter.get(), &DspModuleAdapter::changed, this, &DspChainAdapterModel::changed);
                moduleAdapters_.push_back(std::move(compAdapter));
            } else if (typeId == "rgsml.dsp.stereo-ms" && stereoMsViewModel_ != nullptr) {
                // Authority-driven enumeration: never promote a 3-node project.
                std::unique_ptr<StereoMsViewModel> extra;
                auto* editor=stereoMsViewModel_;
                if(chainState_->stereo_ms_instance_id()!=instance.instance_id()){
                    auto* preview=p2PreviewController_?p2PreviewController_:stereoMsViewModel_->preview_controller();
                    if(!preview)continue;
                    extra=std::make_unique<StereoMsViewModel>(chainState_,preview,nullptr,instance.instance_id());
                    if(const auto& provider=preview->snapshot_provider();provider){
                        if(const auto prepared=provider())
                            extra->setSignalFormat(prepared->view().format().sample_rate().value(),
                                static_cast<int>(prepared->view().format().channel_count()));
                    }
                    extra->reuseObservationProviders(*stereoMsViewModel_);
                    editor=extra.get();
                }
                auto adapter = std::make_unique<StereoMsModuleAdapter>(
                    editor, chainState_, workflowContext_);
                if(extra){extra->setParent(adapter.get());extra.release();}
                connect(adapter.get(), &DspModuleAdapter::changed,
                        this, &DspChainAdapterModel::changed);
                moduleAdapters_.push_back(std::move(adapter));
            } else if (typeId=="rgsml.dsp.streaming-true-peak-limiter") {
                // Native linked processing precedes the optional terminal P2.
                appendLinked();
                // Real fifth MANUAL instance only; no presentation-only fake.
                auto adapter=std::make_unique<StreamingTruePeakPreviewModuleAdapter>(
                    chainState_,p2PreviewController_,workflowContext_,nullptr,productP2SlotId_,productP2Draft_);
                connect(adapter.get(),&DspModuleAdapter::changed,
                        this,&DspChainAdapterModel::changed);
                moduleAdapters_.push_back(std::move(adapter));
            }
        }
    } else {
        // Fallback default topology when no chainState provided
        auto gainAdapter = std::make_unique<InputGainModuleAdapter>(gainViewModel_, chainState_, workflowContext_);
        connect(gainAdapter.get(), &DspModuleAdapter::changed, this, &DspChainAdapterModel::changed);
        moduleAdapters_.push_back(std::move(gainAdapter));

        auto eqAdapter = std::make_unique<ParametricEqModuleAdapter>(eqViewModel_, chainState_, workflowContext_);
        connect(eqAdapter.get(), &DspModuleAdapter::changed, this, &DspChainAdapterModel::changed);
        moduleAdapters_.push_back(std::move(eqAdapter));

        auto compAdapter = std::make_unique<CompressorModuleAdapter>(compressorViewModel_, chainState_, workflowContext_);
        connect(compAdapter.get(), &DspModuleAdapter::changed, this, &DspChainAdapterModel::changed);
        moduleAdapters_.push_back(std::move(compAdapter));
    }

    appendLinked();
    const bool hasP2=std::any_of(moduleAdapters_.begin(),moduleAdapters_.end(),[](const auto& a){
        return a->type_id()==QStringLiteral("rgsml.dsp.streaming-true-peak-limiter");
    });
    if(productP2SlotId_&&chainState_&&chainState_->stereo_ms_instance_id()&&!hasP2) {
        auto slot=std::make_unique<StreamingTruePeakPreviewModuleAdapter>(
            chainState_,p2PreviewController_,workflowContext_,nullptr,productP2SlotId_,productP2Draft_);
        connect(slot.get(),&DspModuleAdapter::changed,this,&DspChainAdapterModel::changed);
        moduleAdapters_.push_back(std::move(slot));
    }

    // Analysis-only presentation entry, never a ProcessingChain instance.
    // Opt-in keeps legacy project/standalone tests and DSP topology unchanged.
    if (includeTruePeakAnalysis_) {
        auto analysis = std::make_unique<TruePeakAnalysisModuleAdapter>(workflowContext_);
        connect(analysis.get(), &DspModuleAdapter::changed,
                this, &DspChainAdapterModel::changed);
        moduleAdapters_.push_back(std::move(analysis));
    }

    // Terminal instance is separate from the MANUAL mastering chain.
    if (terminalLimiterState_ && terminalLimiterViewModel_
        && terminalLimiterState_->chain().context().stage == dsp::ProcessingStage::MASTER
        && terminalLimiterState_->chain().context().segment == dsp::ChainSegment::TERMINAL
        && terminalLimiterState_->chain().instances().size() == 1
        && terminalLimiterState_->chain().instances()[0].module_type_id()
            == "rgsml.dsp.true-peak-limiter") {
        auto limiter=std::make_unique<TruePeakLimiterModuleAdapter>(
            terminalLimiterState_,terminalLimiterViewModel_,workflowContext_);
        connect(limiter.get(),&DspModuleAdapter::changed,this,
                &DspChainAdapterModel::changed);
        moduleAdapters_.push_back(std::move(limiter));
    }

    // Visual order: M17, M19 Levels, M20 Tonal/Stereo, M21 Delta,
    // Master Audition. These observers are not ProcessingChain modules.
    if(analysisStatusViewModel_) {
        for(const int milestone:{19,20,21}) {
            auto panel=std::make_unique<ProductAnalysisModuleAdapter>(
                milestone,analysisStatusViewModel_,workflowContext_);
            connect(panel.get(),&DspModuleAdapter::changed,
                    this,&DspChainAdapterModel::changed);
            moduleAdapters_.push_back(std::move(panel));
        }
    }

    // The utility comes after M17 in the VISUAL chain only.
    // No ModuleRegistry/ProcessingChain insert and no audio transform.
    if (terminalMonitorViewModel_ && legacyMonitorRowVisible_) {
        auto monitor=std::make_unique<MonitorServiceModuleAdapter>(
            terminalMonitorViewModel_,workflowContext_);
        connect(monitor.get(),&DspModuleAdapter::changed,
                this,&DspChainAdapterModel::changed);
        moduleAdapters_.push_back(std::move(monitor));
    }

    for(const auto& adapter:moduleAdapters_)adapter->bind_origin_provider(originProvider_);

    // Authoritative selection reconciliation following rehydration
    bool selectionFound = false;
    for (const auto& adapter : moduleAdapters_) {
        if (adapter->instance_id() == selectedInstanceId_) {
            selectionFound = true;
            selectedTypeId_ = adapter->type_id();
            break;
        }
    }

    // Never replace a retired REF_LINKED instance with a different one
    // merely because the new plan happens to use the same DSP type.
    const bool selectedWasLinked=selectedWasLinkedInstance||selectedTypeId_==QStringLiteral("rgsml.dsp.dynamic-eq")||
        selectedTypeId_==QStringLiteral("rgsml.dsp.transient-shaper")||
        selectedTypeId_==QStringLiteral("rgsml.dsp.streaming-true-peak-limiter");
    if (!selectionFound && !selectedTypeId_.isEmpty()&&!selectedWasLinked) {
        for (const auto& adapter : moduleAdapters_) {
            if (adapter->type_id() == selectedTypeId_) {
                selectedInstanceId_ = adapter->instance_id();
                selectionFound = true;
                break;
            }
        }
    }

    if (!selectionFound && !moduleAdapters_.empty()) {
        selectedInstanceId_ = moduleAdapters_.front()->instance_id();
        selectedTypeId_ = moduleAdapters_.front()->type_id();
    }
}

void DspChainAdapterModel::bindOriginProvider(DspModuleAdapter::OriginProvider provider)
{
    originProvider_=std::move(provider);
    for(const auto& adapter:moduleAdapters_)adapter->bind_origin_provider(originProvider_);
}

QVariantList DspChainAdapterModel::modules() const
{
    QVariantList list;
    list.reserve(static_cast<qsizetype>(moduleAdapters_.size()));
    for (const auto& adapter : moduleAdapters_) {
        list.append(QVariant::fromValue(adapter.get()));
    }
    return list;
}

QString DspChainAdapterModel::selected_instance_id() const
{
    return selectedInstanceId_;
}

int DspChainAdapterModel::selected_index() const noexcept
{
    for (std::size_t idx = 0; idx < moduleAdapters_.size(); ++idx) {
        if (moduleAdapters_[idx]->instance_id() == selectedInstanceId_) {
            return static_cast<int>(idx);
        }
    }
    return 0;
}

DspModuleAdapter* DspChainAdapterModel::selected_module() const noexcept
{
    for (const auto& adapter : moduleAdapters_) {
        if (adapter->instance_id() == selectedInstanceId_) {
            return adapter.get();
        }
    }
    if (!moduleAdapters_.empty()) {
        return moduleAdapters_.front().get();
    }
    return nullptr;
}

DspModuleAdapter* DspChainAdapterModel::active_module() const noexcept
{
    return selected_module();
}

void DspChainAdapterModel::setSelectedIndex(int index)
{
    if (index >= 0 && static_cast<std::size_t>(index) < moduleAdapters_.size()) {
        const QString newId = moduleAdapters_[static_cast<std::size_t>(index)]->instance_id();
        selectModuleByInstanceId(newId);
    }
}

void DspChainAdapterModel::selectModuleByInstanceId(const QString& instanceId)
{
    if (instanceId.isEmpty()) {
        return;
    }
    for (const auto& adapter : moduleAdapters_) {
        if (adapter->instance_id() == instanceId) {
            if (selectedInstanceId_ != instanceId) {
                selectedInstanceId_ = instanceId;
                selectedTypeId_ = adapter->type_id();
                emit changed();
            }
            return;
        }
    }
}

void DspChainAdapterModel::bindOrdinaryRemovalHandler(OrdinaryRemovalHandler handler,
    OrdinaryRemovalAvailability available,OrdinaryRemovalHistoryAvailability historyAvailable,
    OrdinaryRemovalHistoryHandler historyHandler)
{
    ordinaryRemovalHandler_=std::move(handler);
    ordinaryRemovalAvailable_=std::move(available);
    ordinaryRemovalHistoryAvailable_=std::move(historyAvailable);
    ordinaryRemovalHistoryHandler_=std::move(historyHandler);
    emit changed();
}

bool DspChainAdapterModel::isOrdinaryRemovalTarget(const QString& instanceId) const
{
    if(!ordinaryRemovalHandler_||!chainState_)return false;
    const auto uuid=core::Uuid::parse(instanceId.toStdString());
    if(!uuid)return false;
    const auto id=dsp::ModuleInstanceId::from_uuid(*uuid.value());
    return id&&chainState_->is_removable_ordinary_addition(*id.value());
}

bool DspChainAdapterModel::canRemoveOrdinaryModule(const QString& instanceId) const
{
    return isOrdinaryRemovalTarget(instanceId)&&
        (!ordinaryRemovalAvailable_||ordinaryRemovalAvailable_());
}

bool DspChainAdapterModel::requestRemoveOrdinaryModule(const QString& instanceId)
{
    if(!canRemoveOrdinaryModule(instanceId)){
        emit ordinaryRemovalRejected(QStringLiteral("The selected DSP is no longer removable. Stop playback and check the current project."));
        return false;
    }
    const auto uuid=core::Uuid::parse(instanceId.toStdString());
    const auto id=dsp::ModuleInstanceId::from_uuid(*uuid.value());
    // Copy the callback: the owner may synchronously rebuild the adapters.
    const auto handler=ordinaryRemovalHandler_;
    const auto status=handler(*id.value());
    if(!status){
        emit ordinaryRemovalRejected(QString::fromStdString(status.error()->message()));
        return false;
    }
    return true;
}

bool DspChainAdapterModel::canChangeOrdinaryRemovalHistory(bool redo) const
{
    return ordinaryRemovalHistoryAvailable_&&ordinaryRemovalHistoryHandler_&&
        ordinaryRemovalHistoryAvailable_(redo);
}

bool DspChainAdapterModel::requestChangeOrdinaryRemovalHistory(bool redo)
{
    if(!canChangeOrdinaryRemovalHistory(redo))return false;
    const auto handler=ordinaryRemovalHistoryHandler_;
    const auto status=handler(redo);
    if(!status){
        emit ordinaryRemovalRejected(QString::fromStdString(status.error()->message()));
        return false;
    }
    return true;
}

void DspChainAdapterModel::bindOrdinaryResetHandler(OrdinaryRemovalAvailability available,
    OrdinaryResetPrepare prepare,OrdinaryResetCancel cancel,
    OrdinaryResetHandler handler,OrdinaryRemovalAvailability resetHistory)
{
    ordinaryResetAvailable_=std::move(available);
    ordinaryResetPrepare_=std::move(prepare);
    ordinaryResetCancel_=std::move(cancel);
    ordinaryResetHandler_=std::move(handler);
    ordinaryResetHistory_=std::move(resetHistory);
    emit changed();
}

bool DspChainAdapterModel::canResetOrdinaryChain() const
{
    return ordinaryResetAvailable_&&ordinaryResetPrepare_&&ordinaryResetCancel_&&ordinaryResetHandler_&&
        ordinaryResetAvailable_();
}

QString DspChainAdapterModel::prepareOrdinaryChainReset()
{
    const auto token=canResetOrdinaryChain()?ordinaryResetPrepare_():QString{};
    if(token.isEmpty())
        emit ordinaryResetRejected(QStringLiteral("Stop playback and check the current ordinary DSP chain."));
    return token;
}

void DspChainAdapterModel::cancelOrdinaryChainReset(const QString& token)
{
    if(ordinaryResetCancel_&&!token.isEmpty())ordinaryResetCancel_(token);
}

bool DspChainAdapterModel::requestResetOrdinaryChain(const QString& token)
{
    if(!ordinaryResetHandler_||token.isEmpty())return false;
    const auto handler=ordinaryResetHandler_; // owner may rebuild native adapters
    const auto status=handler(token);
    if(!status){
        emit ordinaryResetRejected(QString::fromStdString(status.error()->message()));
        return false;
    }
    return true;
}

bool DspChainAdapterModel::ordinaryHistoryIsReset() const
{
    return ordinaryResetHistory_&&ordinaryResetHistory_();
}

void DspChainAdapterModel::setLegacyMonitorRowVisible(bool visible)
{
    if(legacyMonitorRowVisible_==visible)return;
    legacyMonitorRowVisible_=visible;
    rebuild_adapters_from_authority();
    emit changed();
}

void DspChainAdapterModel::bindAnalysisStatusViewModel(QObject* statusVm)
{
    if(analysisStatusViewModel_==statusVm)return;
    analysisStatusViewModel_=statusVm;
    rebuild_adapters_from_authority();
    emit changed();
}

void DspChainAdapterModel::bindLinkedEditorPreviewController(MasteringPreviewController* preview)
{
    if(linkedEditorPreviewController_==preview)return;
    disconnect(linkedEditorConnection_);
    linkedEditorPreviewController_=preview;
    if(preview) {
        // A queued rebuild cannot destroy an adapter while its own
        // preview-change notification is still on the stack.
        linkedEditorConnection_=connect(preview,&MasteringPreviewController::changed,
            this,&DspChainAdapterModel::reconcile_linked_editor_rows,
            Qt::QueuedConnection);
    }
    rebuild_adapters_from_authority();
    emit changed();
}

void DspChainAdapterModel::bindLinkedEditorActivity(AuditionSourceSelector* selector,PlaybackTransportViewModel* transport)
{
    if(linkedActivitySelector_==selector&&linkedActivityTransport_==transport)return;
    linkedActivitySelector_=selector;
    linkedActivityTransport_=transport;
    rebuild_adapters_from_authority();
    emit changed();
}

void DspChainAdapterModel::reconcile_linked_editor_rows()
{
    QStringList ids;
    std::shared_ptr<const l3_automatch::LinkedEditorSnapshot::Ticket> owner;
    std::shared_ptr<const l3_automatch::ManualMatchTransferPreviewTicket> provisional;
    if(linkedEditorPreviewController_&&chainState_) {
        const auto linked=l3_automatch::inspect_current_linked_editors(
            *linkedEditorPreviewController_,*chainState_);
        if(linked&&!linked->empty()) {
            owner=linked->front().exact_owner;
            provisional=linked->front().provisional_owner;
            for(const auto& snapshot:*linked)
                ids.append(QString::fromStdString(snapshot.instance.instance_id().to_string()));
        }
    }
    const auto prior=lastProvisionalEditorOwner_.lock();
    if(ids==lastLinkedEditorIds_&&owner==lastLinkedEditorOwner_.lock()&&provisional==prior)return;
    if(ids==lastLinkedEditorIds_&&!owner&&!lastLinkedEditorOwner_.lock()&&prior&&provisional&&
       prior->capture_owner()==provisional->capture_owner()) {
        std::size_t rebound=0;
        for(const auto& item:moduleAdapters_) {
            auto* adapter=dynamic_cast<l3_automatch::LinkedDspModuleAdapter*>(item.get());
            if(adapter&&adapter->rebind_fine_tuned_owner(prior,provisional))++rebound;
        }
        if(rebound==static_cast<std::size_t>(ids.size())) {
            lastProvisionalEditorOwner_=provisional;
            emit changed();
            return;
        }
    }
    rebuild_adapters_from_authority();
    emit changed();
}

void DspChainAdapterModel::enableProductP2Slot(dsp::ModuleInstanceId id)
{
    productP2SlotId_=id;
    productP2Draft_=std::make_shared<std::optional<dsp::StreamingTruePeakLimiterParameters>>();
    rebuild_adapters_from_authority();emit changed();
}

void DspChainAdapterModel::resetProductP2DraftForProjectOpen(
    const std::optional<dsp::StreamingTruePeakLimiterParameters>& draft)
{
    if(productP2Draft_)*productP2Draft_=draft;
}

std::optional<dsp::StreamingTruePeakLimiterParameters>
DspChainAdapterModel::product_p2_draft_for_save()const
{
    // An actual MANUAL node owns the authoritative typed parameters.
    // Never duplicate that audio state in presentation metadata.
    if(!productP2Draft_||!chainState_||chainState_->streaming_p2_preview_instance_id())return {};
    return *productP2Draft_;
}

bool DspChainAdapterModel::supports_expanded_ordinary_editors(
    const MasteringChainState& candidate,const MasteringPreviewController* preview) const noexcept
{
    if(!chainState_||!preview||!gainViewModel_||!eqViewModel_||!compressorViewModel_||
       (candidate.additional_ordinary_bindings().empty()&&!candidate.streaming_p2_preview_instance_id()))return false;
    if(candidate.stereo_ms_instance_id()&&!stereoMsViewModel_)return false;
    if((candidate.dynamic_eq_instance_id()||candidate.transient_shaper_instance_id()||
        candidate.streaming_p2_preview_instance_id())&&p2PreviewController_!=preview)return false;
    for(const auto& binding:candidate.additional_ordinary_bindings()){
        if(std::holds_alternative<dsp::GainParameters>(binding.parameters)){
            if((p2PreviewController_?p2PreviewController_:gainViewModel_->preview_controller())!=preview)return false;
        }else if(std::holds_alternative<dsp::ParametricEqParameters>(binding.parameters)||
                 std::holds_alternative<dsp::MultiBandEqParameters>(binding.parameters)){
            if((p2PreviewController_?p2PreviewController_:eqViewModel_->preview_controller())!=preview)return false;
        }else if(std::holds_alternative<dsp::CompressorParameters>(binding.parameters)){
            if((p2PreviewController_?p2PreviewController_:compressorViewModel_->preview_controller())!=preview)return false;
        }else if(std::holds_alternative<dsp::StereoMsParameters>(binding.parameters)){
            if(!stereoMsViewModel_||
               (p2PreviewController_?p2PreviewController_:stereoMsViewModel_->preview_controller())!=preview)return false;
        }else if(std::holds_alternative<dsp::DynamicEqParameters>(binding.parameters)||
                 std::holds_alternative<dsp::TransientShaperParameters>(binding.parameters)){
            if(p2PreviewController_!=preview)return false;
        }else return false;
    }
    return true;
}

void DspChainAdapterModel::refreshFromAuthority()
{
    if (gainViewModel_ != nullptr) {
        gainViewModel_->refreshFromAuthority();
    }
    if (eqViewModel_ != nullptr) {
        eqViewModel_->refreshFromAuthority();
    }
    if (compressorViewModel_ != nullptr) {
        compressorViewModel_->refreshFromAuthority();
    }
    if (stereoMsViewModel_ != nullptr) {
        stereoMsViewModel_->refreshFromAuthority();
    }
    rebuild_adapters_from_authority();
    emit changed();
}

void DspChainAdapterModel::resetForNewSource()
{
    // New SOURCE resets every writable ordinary editor, not just the
    // historical primary rows. Preserve the topology and concrete UUIDs.
    // Preview notifications can rebuild adapters; never retain raw child
    // pointers across those callbacks.
    std::vector<QPointer<GainViewModel>> gains;
    std::vector<QPointer<EqViewModel>> eqs;
    std::vector<QPointer<CompressorViewModel>> compressors;
    std::vector<QPointer<StereoMsViewModel>> stereos;
    std::vector<QPointer<ManualDynamicEqModuleAdapter>> dynamicEqs;
    std::vector<QPointer<ManualTransientShaperModuleAdapter>> transients;
    for(const auto& adapter:moduleAdapters_){
        if(auto* vm=adapter->gain_view_model();vm&&vm!=gainViewModel_)gains.emplace_back(vm);
        if(auto* vm=adapter->eq_view_model();vm&&vm!=eqViewModel_)eqs.emplace_back(vm);
        if(auto* vm=adapter->compressor_view_model();vm&&vm!=compressorViewModel_)compressors.emplace_back(vm);
        if(auto* vm=adapter->stereo_ms_view_model();vm&&vm!=stereoMsViewModel_)stereos.emplace_back(vm);
        if(auto* de=qobject_cast<ManualDynamicEqModuleAdapter*>(adapter.get()))dynamicEqs.emplace_back(de);
        if(auto* ts=qobject_cast<ManualTransientShaperModuleAdapter*>(adapter.get()))transients.emplace_back(ts);
    }
    if (gainViewModel_ != nullptr) {
        gainViewModel_->resetForNewSource();
    }
    if (eqViewModel_ != nullptr) {
        eqViewModel_->resetForNewSource();
    }
    if (compressorViewModel_ != nullptr) {
        compressorViewModel_->resetForNewSource();
    }
    if (stereoMsViewModel_ != nullptr) {
        stereoMsViewModel_->resetForNewSource();
    }
    for(const auto& vm:gains)if(vm&&vm->instance_current())vm->resetForNewSource();
    for(const auto& vm:eqs)if(vm&&vm->instance_current())vm->resetForNewSource();
    for(const auto& vm:compressors)if(vm&&vm->instance_current())vm->resetForNewSource();
    for(const auto& vm:stereos)if(vm&&vm->available())vm->resetForNewSource();
    for(const auto& vm:dynamicEqs)if(vm)vm->resetAdditionalForNewSource();
    for(const auto& vm:transients)if(vm)vm->resetAdditionalForNewSource();
    emit changed();
}

}  // namespace rgsml::app
