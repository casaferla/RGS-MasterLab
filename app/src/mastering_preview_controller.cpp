#include "mastering_preview_controller.hpp"
// M12 worker only needs the native linked replay ticket. Product-wide
// M21 owner admission remains compile-checked at the actual app boundary
// and by its dedicated isolated dual-platform tests.
#include "internal/l3_m12_product_preview_worker_ticket.hpp"
#include "internal/offline_pcm_digest_qt.hpp"
#include "internal/l3_manual_match_transfer_project.hpp"

#include <rgsml/audio/audio_buffer_view.hpp>
#include <rgsml/core/error.hpp>
#include <rgsml/render/render_preview.hpp>
#include <rgsml/render/linked_activity_render_capture.hpp>
#include <QThread>
#include <rgsml/render/render_request.hpp>

#include <QMetaObject>
#include <QFile>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <list>
#include <span>
#include <utility>
#include <vector>

namespace rgsml::app {
namespace {

// Real Product candidate: one immutable PCM prefix per worker thread,
// bounded to 256 MiB of audio storage. SOURCE ownership is a strong
// shared_ptr<const RenderResult>; its PCM cannot mutate in place. All
// upstream module instances, typed parameters, registry and block size must
// match exactly. Nothing is shared with the GUI or WASAPI callback.
struct P2PrefixCache final {
    std::shared_ptr<const render::RenderResult> preparedOwner;
    std::shared_ptr<const dsp::ModuleRegistry> registry;
    std::vector<dsp::ModuleInstance> upstreamInstances;
    std::vector<dsp::ModuleExecutionBinding> upstreamBindings;
    std::shared_ptr<const render::RenderResult> fourDspResult;
    std::int64_t blockFrames{0};
    std::size_t bytes{0};
};

// Small worker-local LRU: multiple exact upstream configurations can be
// revisited by P2 tuning / future AutoMatch sweeps without recomputation.
// The 256 MiB cap applies to cached prefix PCM, not the independently owned
// SOURCE or published/audible render lifetimes. All operations are off-thread.
class BoundedP2PrefixLru final {
public:
    static constexpr std::size_t kMaxPcmBytes=256U*1024U*1024U;

    void invalidate_other_owner(
        const std::shared_ptr<const render::RenderResult>& prepared,
        const std::shared_ptr<const dsp::ModuleRegistry>& registry)
    {
        if(!entries_.empty()
            &&(entries_.front().preparedOwner!=prepared
               ||entries_.front().registry!=registry))
            clear();
    }

    [[nodiscard]] const P2PrefixCache* lookup(
        const std::shared_ptr<const render::RenderResult>& prepared,
        const std::shared_ptr<const dsp::ModuleRegistry>& registry,
        const std::vector<dsp::ModuleInstance>& instances,
        const std::vector<dsp::ModuleExecutionBinding>& bindings,
        std::int64_t blockFrames)
    {
        auto it=std::find_if(entries_.begin(),entries_.end(),
            [&](const P2PrefixCache& candidate) {
                return candidate.fourDspResult
                    &&candidate.preparedOwner==prepared
                    &&candidate.registry==registry
                    &&candidate.upstreamInstances==instances
                    &&candidate.upstreamBindings==bindings
                    &&candidate.blockFrames==blockFrames;
            });
        if(it==entries_.end())return nullptr;
        entries_.splice(entries_.begin(),entries_,it);
        return std::addressof(entries_.front());
    }

    void erase_mru() noexcept {
        if(entries_.empty())return;
        bytes_-=entries_.front().bytes;
        entries_.pop_front();
    }

    void store(P2PrefixCache entry) {
        if(entry.bytes>kMaxPcmBytes)return;
        invalidate_other_owner(entry.preparedOwner,entry.registry);
        while(bytes_>kMaxPcmBytes-entry.bytes && !entries_.empty()) {
            bytes_-=entries_.back().bytes;
            entries_.pop_back();
            ++evictions_;
        }
        entries_.push_front(std::move(entry));
        bytes_+=entries_.front().bytes;
    }

    void clear() noexcept {entries_.clear();bytes_=0;}
    [[nodiscard]] std::size_t size() const noexcept {return entries_.size();}
    [[nodiscard]] std::size_t bytes() const noexcept {return bytes_;}
    [[nodiscard]] std::uint64_t evictions() const noexcept {return evictions_;}
private:
    std::list<P2PrefixCache> entries_;
    std::size_t bytes_{0};
    std::uint64_t evictions_{0};
};

[[nodiscard]] bool same_pcm_and_provenance(
    const render::RenderResult& fresh,
    const render::RenderResult& incremental)
{
    if (fresh.render_window()!=incremental.render_window()
        || fresh.frame_domain_id()!=incremental.frame_domain_id()
        || fresh.chain_revision()!=incremental.chain_revision()
        || fresh.signatures()!=incremental.signatures()
        || fresh.compressor_telemetry_sidecar()
            !=incremental.compressor_telemetry_sidecar()
        // Stereo/M-S captures do not expose a structural equality
        // operator. An incremental candidate is admissible only when
        // BOTH complete render paths have NO M15 stage sidecars.
        // Never substitute or discard any genuine M15 evidence.
        || !fresh.stereo_ms_stage_output_sidecars().empty()
        || !incremental.stereo_ms_stage_output_sidecars().empty())
        return false;
    const auto a=fresh.view();
    const auto b=incremental.view();
    if(a.format()!=b.format() || a.absolute_range()!=b.absolute_range())
        return false;
    for(std::size_t ch=0;ch<a.format().channel_count();++ch) {
        const auto x=a.channel(ch);
        const auto y=b.channel(ch);
        if(!x||!y||x.value()->size()!=y.value()->size())return false;
        for(std::size_t i=0;i<x.value()->size();++i) {
            if(std::bit_cast<std::uint64_t>((*x.value())[i])
                !=std::bit_cast<std::uint64_t>((*y.value())[i]))
                return false;
        }
    }
    return true;
}

[[nodiscard]] core::Result<render::RenderResult>
render_with_bounded_p2_prefix(
    const MasteringPreviewController::PreviewJob& job,
    const dsp::ModuleRegistry& registry,
    BoundedP2PrefixLru& cache,
    bool& cacheHit)
{
    cacheHit=false;
    // No previous source/registry owner may remain pinned by the LRU after
    // a user SOURCE or Project transition, even on an ineligible chain.
    cache.invalidate_other_owner(job.preparedSnapshot,job.registry);
    const auto view=job.preparedSnapshot->view();
    const auto block=*core::FrameCount::create(4096).value();
    auto request=render::RenderRequest::create(
        view,view.absolute_range(),job.chain,job.bindings,block);
    if(!request)return core::Result<render::RenderResult>::failure(
        *request.error());
    const auto fresh=[&]() -> core::Result<render::RenderResult> {
        const auto nodes=job.chain.instances();
        const bool captureActivity=std::any_of(nodes.begin(),nodes.end(),[](const auto& n){
            return n.active()&&(n.module_type_id()=="rgsml.dsp.dynamic-eq"||
                n.module_type_id()=="rgsml.dsp.transient-shaper");
        });
        if(!captureActivity)return render::render_preview(*request.value(),registry);
        using namespace render::linked_activity;
        std::unique_ptr<LinkedActivityRenderCapture> capture;
        try {
            capture=std::make_unique<LinkedActivityRenderCapture>(job.chain,
                static_cast<std::uint32_t>(view.format().sample_rate().value()),
                static_cast<std::uint64_t>(view.frame_count().value()),
                128U*1024U*1024U,true);
        } catch(...) {
            return render::render_preview(*request.value(),registry);
        }
        const auto observed=render::RenderRequest::create(view,view.absolute_range(),
            job.chain,job.bindings,block,std::nullopt,std::nullopt,capture.get());
        if(!observed)return core::Result<render::RenderResult>::failure(*observed.error());
        auto result=render::render_preview(*observed.value(),registry);
        if(result) {
            capture->seal_after_success();
            static_cast<void>(result.value()->adopt_linked_activity(std::move(capture),
                kManualPreviewActivityIdentity));
        }
        return result;
    };
    const auto items=job.chain.instances();
    if(items.size()!=5U || job.bindings.size()!=5U
        || !job.registry
        || items[0].module_type_id()!="rgsml.dsp.gain"
        || items[1].module_type_id()!="rgsml.dsp.parametric-eq"
        || items[2].module_type_id()!="rgsml.dsp.compressor"
        || items[3].module_type_id()!="rgsml.dsp.stereo-ms"
        || items[4].module_type_id()
            !="rgsml.dsp.streaming-true-peak-limiter"
        || items[2].active() || items[3].active()
        || view.timebase().frame_domain_id()
            !=audio::FrameDomainId::SOURCE_PROCESSING_RATE)
        return fresh();
    for(std::size_t i=0;i<5U;++i)
        if(job.bindings[i].instance_id!=items[i].instance_id())
            return fresh();
    const auto frames=view.frame_count().value();
    const auto channels=view.format().channel_count();
    if(frames<=0 || channels==0 ||
        static_cast<std::uint64_t>(frames)
            >BoundedP2PrefixLru::kMaxPcmBytes/(sizeof(double)*channels))
        return fresh();

    std::vector<dsp::ModuleInstance> upstream{
        items.begin(),items.begin()+4};
    std::vector<dsp::ModuleExecutionBinding> upstreamBindings{
        job.bindings.begin(),job.bindings.begin()+4};
    if(const auto* hit=cache.lookup(
            job.preparedSnapshot,job.registry,upstream,upstreamBindings,
            block.value())) {
        auto reused=render::render_preview_p2_cached_prefix(
            *request.value(),*hit->fourDspResult,registry);
        if(reused) {
            cacheHit=true;
            return reused;
        }
        // Unknown or now-incompatible metadata: fail closed to fresh render.
        cache.erase_mru();
        return fresh();
    }

    // Cold calibration is deliberately an independent fresh oracle. An
    // unsuccessful, non-bit-exact or sidecar-bearing split NEVER enters
    // this Product cache. Cold time may be slower; changed P2 settings
    // reuse ONLY the previously verified immutable prefix.
    auto oracle=fresh();
    if(!oracle)return oracle;
    auto prefixChain=dsp::ProcessingChain::restore(
        registry,job.chain.context(),job.chain.revision(),
        std::move(upstream));
    if(!prefixChain)return oracle;
    auto prefixRequest=render::RenderRequest::create(
        view,view.absolute_range(),*prefixChain.value(),
        std::move(upstreamBindings),block);
    if(!prefixRequest)return oracle;
    auto produced=render::render_preview(*prefixRequest.value(),registry);
    if(!produced || produced.value()->compressor_telemetry_sidecar()
        || !produced.value()->stereo_ms_stage_output_sidecars().empty())
        return oracle;
    auto recomposed=render::render_preview_p2_cached_prefix(
        *request.value(),*produced.value(),registry);
    if(!recomposed
        || !same_pcm_and_provenance(*oracle.value(),*recomposed.value()))
        return oracle;
    // Cache admission is after a complete exact sample + sidecar oracle.
    // Strong SOURCE ownership, exact upstream typed key and one PCM budget.
    P2PrefixCache admitted;
    admitted.preparedOwner=job.preparedSnapshot;
    admitted.registry=job.registry;
    admitted.upstreamInstances.assign(items.begin(),items.begin()+4);
    admitted.upstreamBindings.assign(
        job.bindings.begin(),job.bindings.begin()+4);
    admitted.fourDspResult=std::make_shared<const render::RenderResult>(
        std::move(*produced.value()));
    admitted.blockFrames=block.value();
    admitted.bytes=static_cast<std::size_t>(frames)*channels*sizeof(double);
    cache.store(std::move(admitted));
    return oracle;
}

} // namespace

MasteringPreviewController::MasteringPreviewController(
    MasteringChainState* chainState,
    PreparedSnapshotProvider snapshotProvider,
    ProcessedRealizationPublisher publisher,
    QObject* parent)
    : QObject(parent)
    , chainState_(chainState)
    , snapshotProvider_(std::move(snapshotProvider))
    , publisher_(std::move(publisher))
{
    workerThread_ = std::jthread([this] { worker_loop(); });
}

MasteringPreviewController::~MasteringPreviewController()
{
    {
        const std::lock_guard<std::mutex> lock(workerMutex_);
        workerStopping_ = true;
        if(latestCancellation_)latestCancellation_->store(true,std::memory_order_release);
        pendingJob_.reset();
    }
    workerCond_.notify_all();
    // Join while every member (including research log configuration) and
    // the QObject receiving queued results is still alive.
    if(workerThread_.joinable())workerThread_.join();
}

void MasteringPreviewController::set_chain_state(MasteringChainState* chainState) noexcept
{
    chainState_ = chainState;
}

void MasteringPreviewController::set_snapshot_provider(PreparedSnapshotProvider snapshotProvider)
{
    snapshotProvider_ = std::move(snapshotProvider);
    if(rpSnapshotProviderRevision_!=(std::numeric_limits<std::uint64_t>::max)())++rpSnapshotProviderRevision_;
}

void MasteringPreviewController::set_publisher(ProcessedRealizationPublisher publisher)
{
    publisher_ = std::move(publisher);
}

void MasteringPreviewController::set_accepted_processed_provider(
    AcceptedProcessedProvider provider)
{
    if(QThread::currentThread()!=thread())return;
    acceptedProcessedProvider_=std::move(provider);
    acceptedPreviewOwner_.reset();
}

void MasteringPreviewController::set_preview_executor(PreviewExecutor executor)
{
    const std::lock_guard<std::mutex> lock(workerMutex_);
    previewExecutor_ = std::move(executor);
}

bool MasteringPreviewController::private_m12_linked_editor_owner_matches(
    const MasteringChainState& candidate) const noexcept
{
    return QThread::currentThread()==thread()&&m12ReplayTicket_&&
        chainState_==&candidate&&m12ManualChainOwner_==&candidate&&
        m12ManualRegistryOwner_&&
        candidate.registry_snapshot()==m12ManualRegistryOwner_;
}

void MasteringPreviewController::invalidate_preview_for_ticket_change()
{
    // A formerly accepted MANUAL-only PCM is not evidence for the
    // newly selected REF_LINKED realization. Fence older queued jobs.
    ++previewGeneration_;
    acceptedPreviewGeneration_=0;
    acceptedPreviewOwner_.reset();
    acceptedPreviewBindings_.clear();
    pendingPreviewBindings_.clear();
    // A queued job belongs to the PREVIOUS immutable ticket. Drop it
    // before it needlessly consumes a full-song DSP pass. A job already
    // executing remains fenced by generation, owner and binding checks
    // on its eventual Qt publication callback.
    {
        const std::lock_guard<std::mutex> lock(workerMutex_);
        if(latestCancellation_)latestCancellation_->store(true,std::memory_order_release);
        latestCancellation_.reset();
        pendingJob_.reset();
    }
    previewStatus_=QStringLiteral("IDLE");
    previewError_.clear();
}

bool MasteringPreviewController::private_rp_serial_owner_state(
    const std::shared_ptr<const render::RenderResult>& predecessor) const
{
    if(QThread::currentThread()!=thread()||!predecessor||!snapshotProvider_||
       m12ReplayTicket_||transferTicket_||native_work_outstanding()||
       previewGeneration_==(std::numeric_limits<std::uint64_t>::max)()||
       rpSnapshotProviderRevision_==(std::numeric_limits<std::uint64_t>::max)())return false;
    const auto pending=pendingPreviewPreparedOwner_.lock();
    const auto accepted=acceptedPreviewPreparedOwner_.lock();
    return (!pending||pending==predecessor)&&(!accepted||accepted==predecessor);
}

bool MasteringPreviewController::private_rp_serial_can_replace_prepared(
    const std::shared_ptr<const render::RenderResult>& predecessor) const
{
    if(!private_rp_serial_owner_state(predecessor))return false;
    const auto generation=previewGeneration_;
    const auto revision=rpSnapshotProviderRevision_;
    try{
        // Copy before invocation: a callback can replace the provider.
        const auto provider=snapshotProvider_;
        return provider&&provider()==predecessor&&
            generation==previewGeneration_&&revision==rpSnapshotProviderRevision_&&
            private_rp_serial_owner_state(predecessor);
    }catch(...){return false;}
}

bool MasteringPreviewController::private_rp_can_replace_prepared(
    const std::shared_ptr<const render::RenderResult>& predecessor) const
{
    if(QThread::currentThread()!=thread()||!predecessor||!snapshotProvider_||
       m12ReplayTicket_||transferTicket_||snapshotProvider_()!=predecessor||
       previewGeneration_==(std::numeric_limits<std::uint64_t>::max)())return false;
    const auto pending=pendingPreviewPreparedOwner_.lock();
    const auto accepted=acceptedPreviewPreparedOwner_.lock();
    return (!pending||pending==predecessor)&&(!accepted||accepted==predecessor);
}

bool MasteringPreviewController::private_rp_retire_previous_prepared_preview(
    const std::shared_ptr<const render::RenderResult>& predecessor,
    const std::shared_ptr<const render::RenderResult>& replacement)
{
    if(QThread::currentThread()!=thread()||!predecessor||!replacement||
       predecessor==replacement||!snapshotProvider_||m12ReplayTicket_||transferTicket_||
       snapshotProvider_()!=replacement||
       previewGeneration_==(std::numeric_limits<std::uint64_t>::max)())
        return false;
    // Do not cancel a successor generation or unrelated owner. Empty
    // weak owners are legal when no preview has yet been requested.
    const auto pending=pendingPreviewPreparedOwner_.lock();
    const auto accepted=acceptedPreviewPreparedOwner_.lock();
    if((pending&&pending!=predecessor)||(accepted&&accepted!=predecessor))
        return false;
    invalidate_preview_for_ticket_change();
    pendingPreviewPreparedOwner_.reset();
    acceptedPreviewPreparedOwner_.reset();
    acceptedLinkedPcmDigest_.clear();
    emit changed();
    return true;
}

void MasteringPreviewController::set_private_m12_product_preview_ticket(
    std::shared_ptr<const l3_automatch::m12_frozen::
        M12ImmutableProductPreviewTicket> ticket)
{
    if(QThread::currentThread()!=thread())return;
    invalidate_preview_for_ticket_change();
    transferTicket_.reset();
    if(chainState_)chainState_->set_private_transfer_mutation_frozen(false);
    m12ReplayTicket_=std::move(ticket);
    m12ManualChainOwner_=m12ReplayTicket_?chainState_:nullptr;
    // Capture the actual Product MANUAL registry at the same Qt-owner
    // transition that installs the REF ticket. It remains independent of
    // the extended factory registry required to execute calculated DSPs.
    m12ManualRegistryOwner_=m12ReplayTicket_&&chainState_
        ?chainState_->registry_snapshot()
        :std::shared_ptr<const dsp::ModuleRegistry>{};
    emit changed();
}

bool MasteringPreviewController::set_private_manual_transfer_preview_ticket(
    std::shared_ptr<const l3_automatch::ManualMatchTransferPreviewTicket> ticket)
{
    if(QThread::currentThread()!=thread()||!ticket||!chainState_||
       !snapshotProvider_||!ticket->matches_prepared(snapshotProvider_())||
       !ticket->matches_manual(chainState_->chain(),chainState_->execution_bindings())||
       !chainState_->registry_snapshot())return false;
    invalidate_preview_for_ticket_change();
    m12ReplayTicket_.reset();
    transferTicket_=std::move(ticket);
    chainState_->set_private_transfer_mutation_frozen(true);
    m12ManualChainOwner_=chainState_;
    m12ManualRegistryOwner_=chainState_->registry_snapshot();
    emit changed();
    return true;
}

bool MasteringPreviewController::private_manual_transfer_owner_matches(
    const MasteringChainState& candidate) const
{
    return QThread::currentThread()==thread()&&transferTicket_&&!m12ReplayTicket_&&
        chainState_==&candidate&&m12ManualChainOwner_==&candidate&&
        m12ManualRegistryOwner_&&candidate.registry_snapshot()==m12ManualRegistryOwner_&&
        snapshotProvider_&&transferTicket_->matches_prepared(snapshotProvider_())&&
        transferTicket_->matches_manual(candidate.chain(),candidate.execution_bindings());
}

void MasteringPreviewController::set_private_transferred_parameter_editor(TransferredParameterEditor editor)
{
    if(QThread::currentThread()==thread())transferredParameterEditor_=std::move(editor);
}
bool MasteringPreviewController::can_edit_private_transferred_parameter(
    const dsp::ModuleInstanceId& id) const noexcept
{
    return QThread::currentThread()==thread()&&transferTicket_&&transferredParameterEditor_&&
        transferTicket_->capture().native.manual_instance==id;
}
core::Status MasteringPreviewController::edit_private_transferred_parameter(
    const dsp::ModuleInstanceId& id,const dsp::ModuleParameterPayload& payload,
    std::optional<bool> userBypass)
{
    if(!can_edit_private_transferred_parameter(id))
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
            "MANUAL_FINE_TUNE_EDITOR_NOT_AVAILABLE"});
    return transferredParameterEditor_(id,payload,userBypass);
}

void MasteringPreviewController::set_private_transferred_edit_history(
    TransferredEditHistoryQuery query,TransferredEditHistoryAction action)
{
    if(QThread::currentThread()!=thread())return;
    transferredEditHistoryQuery_=std::move(query);
    transferredEditHistoryAction_=std::move(action);
}
bool MasteringPreviewController::can_change_private_transferred_edit_history(
    const dsp::ModuleInstanceId& id,bool redo) const noexcept
{
    if(!can_edit_private_transferred_parameter(id)||!transferredEditHistoryQuery_||
       !transferredEditHistoryAction_)return false;
    try {return transferredEditHistoryQuery_(redo);}
    catch(...){return false;}
}
core::Status MasteringPreviewController::change_private_transferred_edit_history(
    const dsp::ModuleInstanceId& id,bool redo)
{
    if(!can_change_private_transferred_edit_history(id,redo))
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
            "MANUAL_FINE_TUNE_HISTORY_NOT_AVAILABLE"});
    return transferredEditHistoryAction_(redo);
}

void MasteringPreviewController::set_research_p2_timing_log_path(QString path)
{
    // Only research startup calls this, before the first worker job.
    const std::lock_guard<std::mutex> lock(workerMutex_);
    researchP2TimingLogPath_ = std::move(path);
}

std::uint64_t MasteringPreviewController::preview_generation() const noexcept
{
    return previewGeneration_;
}

QString MasteringPreviewController::preview_status() const
{
    return previewStatus_;
}

QString MasteringPreviewController::preview_error() const
{
    return previewError_;
}

std::uint64_t MasteringPreviewController::stale_results_discarded() const noexcept
{
    return staleResultsDiscarded_;
}

bool MasteringPreviewController::published_preview_is_exact_owner(
    const std::shared_ptr<const render::RenderResult>& owner) const
{
    return owner&&published_preview_matches_current_bindings()&&acceptedPreviewOwner_.lock()==owner;
}

QString MasteringPreviewController::published_linked_pcm_sha256(
    const std::shared_ptr<const render::RenderResult>& owner) const
{
    if(QThread::currentThread()!=thread())return {};
    return m12ReplayTicket_&&published_preview_is_exact_owner(owner)?
        acceptedLinkedPcmDigest_:QString{};
}

bool MasteringPreviewController::published_preview_matches_current_bindings() const
{
    // Only the Qt owner may inspect accepted preview and mutable chain
    // identities. A background DSP worker cannot call this accessor.
    if(QThread::currentThread()!=thread())return false;
    const auto published=acceptedPreviewOwner_.lock();
    const auto prepared=acceptedPreviewPreparedOwner_.lock();
    const auto currentNodes=chainState_
        ?chainState_->chain().instances()
        :std::span<const dsp::ModuleInstance>{};
    return chainState_ &&acceptedProcessedProvider_&&published&&
        prepared&&snapshotProvider_&&snapshotProvider_()==prepared &&
        chainState_==acceptedPreviewChainOwner_ &&
        chainState_->chain().revision()==acceptedPreviewChainRevision_ &&
        currentNodes.size()==acceptedPreviewNodes_.size() &&
        std::equal(currentNodes.begin(),currentNodes.end(),
                   acceptedPreviewNodes_.begin()) &&
        ((!m12ReplayTicket_&&!transferTicket_) ||
            (chainState_==m12ManualChainOwner_ &&
             m12ManualRegistryOwner_ &&
             chainState_->registry_snapshot()==m12ManualRegistryOwner_))
        && (!transferTicket_||
            (transferTicket_->matches_prepared(prepared)&&
             transferTicket_->matches_manual(chainState_->chain(),chainState_->execution_bindings())))
        && acceptedPreviewGeneration_!=0
        && acceptedPreviewGeneration_==previewGeneration_
        && previewStatus_==QStringLiteral("READY")
        && acceptedPreviewBindings_==chainState_->execution_bindings()
        && acceptedProcessedProvider_()==published;
}

void MasteringPreviewController::bind_rp_intervention_activity(std::shared_ptr<const std::atomic<bool>> activity)
{
    if(QThread::currentThread()==thread())rpInterventionActivity_=std::move(activity);
}
bool MasteringPreviewController::native_work_outstanding() const
{
    if(QThread::currentThread()!=thread())return true;
    const std::lock_guard<std::mutex> lock(workerMutex_);
    return workerActive_||pendingJob_.has_value()||previewStatus_==QStringLiteral("RENDERING");
}
void MasteringPreviewController::request_preview()
{
    if(QThread::currentThread()!=thread()||
       (rpInterventionActivity_&&rpInterventionActivity_->load(std::memory_order_acquire)))return;
    if (!chainState_) {
        return;
    }

    ++previewGeneration_;
    {
        const std::lock_guard<std::mutex> lock(workerMutex_);
        if(latestCancellation_)latestCancellation_->store(true,std::memory_order_release);
        latestCancellation_.reset();
        pendingJob_.reset();
    }

    std::shared_ptr<const render::RenderResult> preparedSnapshot;
    if (snapshotProvider_) {
        preparedSnapshot = snapshotProvider_();
    }

    if (!preparedSnapshot) {
        previewStatus_ = QStringLiteral("IDLE");
        previewError_.clear();
        emit changed();
        return;
    }

    // A provisional transfer is not an accepted M12 replay. It must
    // nevertheless fence every render by the same immutable owners.
    if(transferTicket_&&
       (!transferTicket_->matches_prepared(preparedSnapshot)||
        !transferTicket_->matches_manual(chainState_->chain(),chainState_->execution_bindings())||
        chainState_!=m12ManualChainOwner_||
        chainState_->registry_snapshot()!=m12ManualRegistryOwner_)) {
        acceptedPreviewGeneration_=0;
        acceptedPreviewOwner_.reset();
        acceptedPreviewBindings_.clear();
        pendingPreviewBindings_.clear();
        previewStatus_=QStringLiteral("ERROR");
        previewError_=QStringLiteral("MANUAL_MATCH_TRANSFER_PREVIEW_STALE");
        emit changed();
        return;
    }

    // A genuine M12 ticket captures the immutable MANUAL input graph
    // AND the exact PREPARED PCM owner. A parameter-only edit does not
    // necessarily change ProcessingChain::revision(). Reject it here on
    // the Qt owner, BEFORE launching any full native REF/P2 render.
    // Keep the linked ticket so SaveAs cannot silently persist MANUAL
    // while an un-reconciled calculated master is still associated
    // with this session. Explicit owner revocation remains separate.
    if(m12ReplayTicket_ &&
       !m12ReplayTicket_->exact_manual_bindings.empty()) {
        const auto nodes=chainState_->chain().instances();
        const auto& ticket=*m12ReplayTicket_;
        const bool exact=preparedSnapshot==ticket.exact_prepared_owner &&
            m12ManualRegistryOwner_ &&
            chainState_==m12ManualChainOwner_ &&
            chainState_->registry_snapshot()==m12ManualRegistryOwner_ &&
            chainState_->chain().context()==dsp::ProcessingChainContext{
                dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL} &&
            chainState_->chain().revision()==
                ticket.exact_manual_chain_revision &&
            nodes.size()==ticket.exact_manual_nodes.size() &&
            std::equal(nodes.begin(),nodes.end(),
                       ticket.exact_manual_nodes.begin()) &&
            chainState_->execution_bindings()==ticket.exact_manual_bindings;
        if(!exact) {
            acceptedPreviewGeneration_=0;
            acceptedPreviewOwner_.reset();
            acceptedPreviewBindings_.clear();
            pendingPreviewBindings_.clear();
            previewStatus_=QStringLiteral("ERROR");
            previewError_=QStringLiteral(
                "L3_M12_LINKED_PREVIEW_MANUAL_OR_PREPARED_CHANGED");
            emit changed();
            return;
        }
    }

    previewStatus_ = QStringLiteral("RENDERING");
    previewError_.clear();

    PreviewJob job{
        previewGeneration_,
        std::move(preparedSnapshot),
        chainState_->chain(),
        chainState_->execution_bindings(),
        (m12ReplayTicket_&&m12ReplayTicket_->replay
            ?m12ReplayTicket_->replay->registry_owner
            :chainState_->registry_snapshot()),
        m12ReplayTicket_,transferTicket_,std::make_shared<std::atomic<bool>>(false)
    };

    // The pending snapshot is the exact DSP input of the accepted
    // preview request; unlike structural chain revision, it detects
    // parameter-only edits even while a prior PROCESSED owner survives.
    pendingPreviewBindings_=job.bindings;
    pendingPreviewPreparedOwner_=job.preparedSnapshot;
    pendingPreviewNodes_.assign(
        job.chain.instances().begin(),job.chain.instances().end());
    pendingPreviewChainRevision_=job.chain.revision();
    pendingPreviewChainOwner_=chainState_;
    {
        const std::lock_guard<std::mutex> lock(workerMutex_);
        latestCancellation_=job.cancellation;
        pendingJob_ = std::move(job);
    }
    workerCond_.notify_all();
    emit changed();
}

void MasteringPreviewController::worker_loop()
{
    // No lock or cache operations on the callback / GUI thread.
    BoundedP2PrefixLru p2Cache;
    while (true) {
        // Construct before all job-local owners, so it retires after them.
        struct WorkScope final {
            std::mutex& mutex;bool& active;bool armed{false};
            ~WorkScope(){if(armed){const std::lock_guard<std::mutex> lock(mutex);active=false;}}
        } work{workerMutex_,workerActive_};
        std::optional<PreviewJob> jobOpt;
        PreviewExecutor executor;
        QString researchLogPath;
        {
            std::unique_lock<std::mutex> lock(workerMutex_);
            workerCond_.wait(lock, [this] {
                return workerStopping_ || pendingJob_.has_value();
            });

            if (workerStopping_) {
                return;
            }

            workerActive_=true;
            work.armed=true;
            jobOpt = std::move(pendingJob_);
            pendingJob_.reset();
            executor=previewExecutor_;
            researchLogPath=researchP2TimingLogPath_;
        }

        PreviewJob job = std::move(*jobOpt);
        const auto perfStart = std::chrono::steady_clock::now();

        core::Result<render::RenderResult> renderResult = core::Result<render::RenderResult>::failure(
            core::Error{core::ErrorCode::InvalidState, "No renderer."});

        // Linked/transfer jobs do not use the ordinary P2 prefix cache.
        // Retire that cache on owner transitions even if the next job is
        // executed by a different native renderer.
        if(job.transferTicket||job.m12ReplayTicket)p2Cache.clear();
        else p2Cache.invalidate_other_owner(job.preparedSnapshot,job.registry);
        bool cacheHit=false;
        if(job.transferTicket) {
            const auto& ticket=*job.transferTicket;
            if(!job.m12ReplayTicket&&ticket.matches_prepared(job.preparedSnapshot)&&
               ticket.matches_manual(job.chain,job.bindings))
                renderResult=ticket.render(*core::FrameCount::create(4096).value(),job.cancellation.get());
            else
                renderResult=core::Result<render::RenderResult>::failure(core::Error{
                    core::ErrorCode::InvalidState,"MANUAL_MATCH_TRANSFER_WORKER_OWNER_STALE"});
        } else if (job.m12ReplayTicket) {
            // Never permit an optional custom PreviewExecutor to bypass
            // immutable linked ownership checks. This uses the ordinary
            // native renderer, with real REF before optional terminal P2.
            renderResult=l3_automatch::m12_frozen::
                render_m12_exact_product_preview_job(
                    *job.m12ReplayTicket,job,
                    *core::FrameCount::create(4096).value());
        } else if (executor) {
            renderResult = executor(job);
        } else {
            // Immutable registry corresponding to the exact accepted
            // five-DSP snapshot: no fallback to an unrelated P2 factory.
            const auto& jobRegistry = job.registry ? *job.registry : registry_;
            renderResult = render_with_bounded_p2_prefix(
                job,jobRegistry,p2Cache,cacheHit);
        }

        {
            const std::lock_guard<std::mutex> lock(workerMutex_);
            if(workerStopping_)return;
        }

        const auto renderMs = std::chrono::duration_cast<
            std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - perfStart).count();
        // Research only; no log I/O on GUI thread, DSP process, or WASAPI
        // callback. Record wall time even for errors/cancelled generations.
        if (!researchLogPath.isEmpty()) {
            const auto view = job.preparedSnapshot->view();
            unsigned activeCount = 0;
            bool p2Active = false;
            bool p2Present = false;
            for (const auto& node : job.chain.instances()) {
                if (node.active()) ++activeCount;
                if (node.module_type_id()
                    == "rgsml.dsp.streaming-true-peak-limiter") {
                    p2Present = true;
                    p2Active = node.active();
                }
            }
            QFile log{researchLogPath};
            if (log.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
                const auto row = QStringLiteral(
                    "generation=%1\tframes=%2\trate_hz=%3\tdsp_active=%4\tp2_present=%5\tp2_active=%6\trender_ms=%7\tresult=%8\tcache_hit=%9\tcache_entries=%10\tcache_pcm_bytes=%11\tcache_evictions=%12\n")
                    .arg(job.generation)
                    .arg(view.frame_count().value())
                    .arg(view.format().sample_rate().value())
                    .arg(activeCount)
                    .arg(p2Present ? 1 : 0)
                    .arg(p2Active ? 1 : 0)
                    .arg(renderMs)
                    .arg(renderResult ? QStringLiteral("OK") : QStringLiteral("ERROR"))
                    .arg(cacheHit?1:0)
                    .arg(static_cast<qulonglong>(p2Cache.size()))
                    .arg(static_cast<qulonglong>(p2Cache.bytes()))
                    .arg(static_cast<qulonglong>(p2Cache.evictions()));
                log.write(row.toUtf8());
            }
        }
        // Hash the immutable linked render on the existing worker. The
        // real Product publisher moves this exact PCM into the selector.
        // Diagnostic failure must not change numerical acceptance.
        QString nativeDigest;
        if(job.m12ReplayTicket&&renderResult) {
            try {nativeDigest=internal::native_pcm_sha256(renderResult.value()->view());}
            catch(...) {}
        }
        auto outcome = std::make_shared<core::Result<render::RenderResult>>(std::move(renderResult));
        const auto gen = job.generation;
        const auto preparedForJob = job.preparedSnapshot;
        // Only the opt-in REF worker needs this extra owner-thread
        // post-render guard: the queued job may finish AFTER a parameter
        // edit that did not itself request a new preview generation.
        const auto linkedTicket = job.m12ReplayTicket;
        const auto transferTicket = job.transferTicket;
        const auto jobRegistry = job.registry;
        const auto jobRevision = job.chain.revision();
        const auto jobContext = job.chain.context();
        const std::vector<dsp::ModuleInstance> jobNodes{
            job.chain.instances().begin(),job.chain.instances().end()};
        const auto jobBindings = job.bindings;

        QMetaObject::invokeMethod(
            this,
            [this, gen, outcome, preparedForJob,
             linkedTicket, transferTicket, jobRegistry, jobRevision, jobContext,
             jobNodes, jobBindings, nativeDigest] {
                // A source switch may not trigger a new DSP preview; check
                // the ORIGINAL prepared owner before publishing stale audio.
                if (!snapshotProvider_ || snapshotProvider_() != preparedForJob) {
                    ++staleResultsDiscarded_;
                    if(gen==previewGeneration_) {
                        previewStatus_=QStringLiteral("IDLE");
                        previewError_=QStringLiteral("PREVIEW_PREPARED_OWNER_CHANGED");
                        emit changed();
                    }
                    return;
                }
                if(!linkedTicket&&!transferTicket&&gen==previewGeneration_) {
                    const auto* state=chainState_;
                    const auto nodes=state?state->chain().instances():
                        std::span<const dsp::ModuleInstance>{};
                    const bool exact=state&&state==pendingPreviewChainOwner_&&
                        !m12ReplayTicket_&&!transferTicket_&&
                        state->registry_snapshot()==jobRegistry&&
                        state->chain().revision()==jobRevision&&
                        state->chain().context()==jobContext&&
                        nodes.size()==jobNodes.size()&&
                        std::equal(nodes.begin(),nodes.end(),jobNodes.begin())&&
                        state->execution_bindings()==jobBindings;
                    if(!exact) {
                        ++staleResultsDiscarded_;
                        previewStatus_=QStringLiteral("IDLE");
                        previewError_=QStringLiteral("PREVIEW_MANUAL_OWNER_CHANGED");
                        emit changed();
                        return;
                    }
                }
                if(transferTicket) {
                    const auto* state=chainState_;
                    if(!state||transferTicket_!=transferTicket||m12ReplayTicket_||
                       state!=m12ManualChainOwner_||
                       state->registry_snapshot()!=m12ManualRegistryOwner_||
                       jobRegistry!=m12ManualRegistryOwner_||
                       !transferTicket->matches_prepared(preparedForJob)||
                       !transferTicket->matches_manual(state->chain(),state->execution_bindings())) {
                        ++staleResultsDiscarded_;
                        if(gen==previewGeneration_) {
                            previewStatus_=QStringLiteral("IDLE");
                            previewError_=QStringLiteral("MANUAL_MATCH_TRANSFER_PREVIEW_STALE");
                            emit changed();
                        }
                        return;
                    }
                }
                if(linkedTicket) {
                    const auto* state=chainState_;
                    const auto nodes=state
                        ?state->chain().instances()
                        :std::span<const dsp::ModuleInstance>{};
                    const bool exact=state &&
                        m12ReplayTicket_==linkedTicket &&
                        m12ManualRegistryOwner_ &&
                        state==m12ManualChainOwner_ &&
                        state->registry_snapshot()==m12ManualRegistryOwner_ &&
                        (linkedTicket->replay
                            ?jobRegistry==linkedTicket->replay->registry_owner
                            :jobRegistry==m12ManualRegistryOwner_) &&
                        state->chain().revision()==jobRevision &&
                        state->chain().context()==jobContext &&
                        nodes.size()==jobNodes.size() &&
                        std::equal(nodes.begin(),nodes.end(),jobNodes.begin()) &&
                        state->execution_bindings()==jobBindings;
                    if(!exact) {
                        ++staleResultsDiscarded_;
                        // Never publish a now-stale full REF master.
                        // The next Product-owned render must begin with a
                        // newly attested immutable ticket and PCM owner.
                        if(gen==previewGeneration_) {
                            previewStatus_=QStringLiteral("IDLE");
                            previewError_=QStringLiteral(
                                "L3_M12_LINKED_PREVIEW_OWNER_CHANGED");
                            emit changed();
                        }
                        return;
                    }
                }
                publish_preview_result(gen, outcome,nativeDigest);
            },
            Qt::QueuedConnection);
    }
}

void MasteringPreviewController::publish_preview_result(
    std::uint64_t generation,
    std::shared_ptr<core::Result<render::RenderResult>> outcome,QString nativeDigest)
{
    if (generation != previewGeneration_) {
        ++staleResultsDiscarded_;
        return;
    }

    if (!outcome || !*outcome) {
        previewStatus_ = QStringLiteral("ERROR");
        if (outcome && outcome->error()) {
            previewError_ = QString::fromStdString(outcome->error()->message());
        } else {
            previewError_ = QStringLiteral("Render failed.");
        }
        emit changed();
        return;
    }

    render::RenderResult result = std::move(*outcome->value());

    if (publisher_) {
        const auto status = publisher_(std::move(result));
        if (!status) {
            previewStatus_ = QStringLiteral("ERROR");
            previewError_ = QString::fromStdString(status.error()->message());
            emit changed();
            return;
        }
    }

    // Capture the actual newly installed PCM owner only AFTER the
    // real Product publisher confirms success. If another source/owner
    // replaced it, M21 refuses stale PROCESSED even with matching DSP
    // parameters and the same (unchanged) structural chain revision.
    acceptedPreviewOwner_=acceptedProcessedProvider_
        ?acceptedProcessedProvider_()
        :std::shared_ptr<const render::RenderResult>{};
    acceptedPreviewBindings_=pendingPreviewBindings_;
    acceptedPreviewPreparedOwner_=pendingPreviewPreparedOwner_;
    acceptedPreviewNodes_=pendingPreviewNodes_;
    acceptedPreviewChainRevision_=pendingPreviewChainRevision_;
    acceptedPreviewChainOwner_=pendingPreviewChainOwner_;
    acceptedPreviewGeneration_=generation;
    acceptedLinkedPcmDigest_=std::move(nativeDigest);
    previewStatus_ = QStringLiteral("READY");
    previewError_.clear();
    emit changed();
}

}  // namespace rgsml::app
