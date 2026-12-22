#include "internal/rp_pcm_memory_policy.hpp"
#include "internal/rp_pcm_lifetime_tracker.hpp"
#include "audition_source_selector.hpp"
#include "internal/rp_native_wav_decode.hpp"

#include "playback_transport_view_model.hpp"
#include <QThread>

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/wav_reader.hpp>
#include <rgsml/dsp/module_execution_binding.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/processing_chain.hpp>
#include <rgsml/platform/windows/windows_resource_identity.hpp>
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#include <rgsml/render/render_preview.hpp>
#include <rgsml/render/render_request.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace rgsml::app {
namespace {

constexpr std::int64_t kRealizationBlockFrames = 4096;

[[nodiscard]] QString target_label(AuditionTarget target)
{
    switch (target) {
    case AuditionTarget::PREPARED:
        return QStringLiteral("PREPARED");
    case AuditionTarget::PROCESSED:
        return QStringLiteral("PROCESSED");
    case AuditionTarget::GOLD:
        return QStringLiteral("GOLD");
    case AuditionTarget::RAW:
        return QStringLiteral("RAW");
    }
    return QStringLiteral("NONE");
}

[[nodiscard]] core::Status unavailable(const char* message)
{
    return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState, message});
}

// Owner-thread only. The scoped flag persists through playback handoffs
// and synchronous Qt signals; no worker thread is ever blocked on it.
struct M18ScopedAuditionMutation final {
    explicit M18ScopedAuditionMutation(bool* state) noexcept
        : state_(state) {if(state_)*state_=true;}
    M18ScopedAuditionMutation(const M18ScopedAuditionMutation&)=delete;
    M18ScopedAuditionMutation& operator=(const M18ScopedAuditionMutation&)=delete;
    ~M18ScopedAuditionMutation(){if(state_)*state_=false;}
private:
    bool* state_;
};

}  // namespace

core::Status AuditionSourceSelector::admit_m18_source_mutation(
    const char* operation) const
{
    if(!m18MutationAdmission_)return core::Status::success();
    if(QThread::currentThread()!=thread())
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_SOURCE_MUTATION_REQUIRES_QT_OWNER_THREAD"});
    if(m18SourceAdmissionActive_||m18SourcePublicationActive_)
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_SOURCE_MUTATION_REENTRANT_EPOCH_DENIED"});
    m18SourceAdmissionActive_=true;
    M18ScopedAuditionMutation scoped{&m18SourceAdmissionActive_};
    try{return m18MutationAdmission_(operation);}
    catch(...){return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,
        "M18_SOURCE_MUTATION_ADMISSION_THROWN"});}
}

AuditionSourceSelector::AuditionSourceSelector(
    PlaybackTransportViewModel* playback,
    QObject* parent)
    : QObject(parent)
    , playback_(playback)
{
}

AuditionSourceSelector::~AuditionSourceSelector() noexcept
{
    if (playback_ != nullptr) {
        static_cast<void>(playback_->stop_and_clear());
    }
}

bool AuditionSourceSelector::prepared_available() const noexcept
{
    return prepared_ != nullptr;
}

bool AuditionSourceSelector::restored_available() const noexcept
{
    // The existing verified RP install/reopen path supplies the tagged owner.
    // An ordinary empty RESTORE_PREP render never carries this marker.
    return prepared_ && prepared_->runtime_restore_candidate();
}

bool AuditionSourceSelector::processed_available() const noexcept
{
    return processed_ != nullptr;
}

bool AuditionSourceSelector::gold_available() const noexcept
{
    return gold_.has_value();
}

QString AuditionSourceSelector::active_target_label() const
{
    if(privateTransferAudition_)return QStringLiteral("TRANSFER CANDIDATE");
    return activeTarget_ ? target_label(*activeTarget_) : QStringLiteral("NONE");
}

bool AuditionSourceSelector::gold_active() const noexcept
{
    return activeTarget_ == AuditionTarget::GOLD;
}

bool AuditionSourceSelector::source_playhead_visible() const noexcept
{
    return !gold_active()&&!privateTransferAudition_;
}

QString AuditionSourceSelector::status_text() const
{
    return statusText_;
}

std::optional<AuditionTarget> AuditionSourceSelector::active_target() const noexcept
{
    return activeTarget_;
}

core::FrameIndex AuditionSourceSelector::source_derived_cue() const noexcept
{
    return sourceDerivedCue_;
}

core::FrameIndex AuditionSourceSelector::gold_cue() const noexcept
{
    return goldCue_;
}

std::shared_ptr<const render::RenderResult>
AuditionSourceSelector::prepared_realization_snapshot() const noexcept
{
    return prepared_;
}

std::shared_ptr<const render::RenderResult>
AuditionSourceSelector::processed_realization_snapshot() const noexcept
{
    return processed_;
}

std::optional<core::RealizationId>
AuditionSourceSelector::processed_realization_id() const noexcept
{
    return processedRealizationId_;
}

bool AuditionSourceSelector::offline_processed_provenance_current() const
{
    return offlineProcessedAuthority_ && source_
        &&!activeTarget_&&!privateTransferAudition_ &&sourceDerivedCue_==core::FrameIndex{0}
        &&sourceEpoch_==offlineProcessedAuthority_->sourceEpoch
        &&prepared_==offlineProcessedAuthority_->prepared
        &&processed_==offlineProcessedAuthority_->processed
        &&processedRealizationId_
            ==std::optional{offlineProcessedAuthority_->manualId}
        &&(sourceLoopProvider_?sourceLoopProvider_():std::nullopt)
            ==offlineProcessedAuthority_->loop;
}

bool AuditionSourceSelector::offline_processed_selected_for_final_master() const
{
    if(!offline_processed_provenance_current()||!playback_)return false;
    const auto sink=playback_->playback_snapshot();
    return sink
        &&sink.value()->state==core::PlaybackState::NO_SOURCE
        &&sink.value()->audibleRealization.phase
            ==core::AudibleHandoffPhase::UNAVAILABLE
        &&!sink.value()->audibleRealization.realizationId
        &&sink.value()->position==core::FrameIndex{0}
        &&!sink.value()->duration &&!sink.value()->loop;
}

core::Status AuditionSourceSelector::authorize_offline_processed_for_final_master()
{
    if(const auto admission=admit_m18_source_mutation("authorize_offline");
       !admission)return admission;
    M18ScopedAuditionMutation lifetime{
        m18MutationAdmission_?&m18SourcePublicationActive_:nullptr};
    (void)lifetime;
    offlineProcessedAuthority_.reset();
    if(!source_ ||sourceEpoch_==0 ||activeTarget_ ||privateTransferAudition_||!playback_
       ||!prepared_ ||!processed_ ||!processedRealizationId_
       ||processedRealizationId_->value==0
       ||sourceDerivedCue_!=core::FrameIndex{0})
        return unavailable("OFFLINE_MASTER_REQUIRES_ACCEPTED_SOURCE_PROCESSED");
    const auto p=prepared_->view();
    const auto m=processed_->view();
    if(prepared_->frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE
       ||processed_->frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE
       ||p.absolute_start_frame()!=core::FrameIndex{0}
       ||m.absolute_start_frame()!=core::FrameIndex{0}
       ||p.frame_count().value()<=0 ||p.frame_count()!=m.frame_count()
       ||p.format()!=m.format()
       ||prepared_->render_window()!=p.absolute_range()
       ||processed_->render_window()!=m.absolute_range())
        return unavailable("OFFLINE_MASTER_REQUIRES_COMPLETE_SOURCE_OWNERS");
    // First offline admission deliberately rejects active Loop Region;
    // the whole SOURCE programme and source cue zero must be unambiguous.
    const auto loop=sourceLoopProvider_?sourceLoopProvider_():std::nullopt;
    if(loop)return unavailable("OFFLINE_MASTER_REQUIRES_NO_SOURCE_LOOP");
    const auto before=playback_->playback_snapshot();
    if(!before)return core::Status::failure(*before.error());
    if(before.value()->state!=core::PlaybackState::NO_SOURCE
       ||before.value()->audibleRealization.phase
            !=core::AudibleHandoffPhase::UNAVAILABLE
       ||before.value()->audibleRealization.realizationId
       ||before.value()->position!=core::FrameIndex{0}
       ||before.value()->duration ||before.value()->loop)
        return unavailable("OFFLINE_MASTER_REFUSES_NONEMPTY_OR_ALIEN_DEVICE");
    offlineProcessedAuthority_.emplace(OfflineProcessedAuthority{
        sourceEpoch_,prepared_,processed_,*processedRealizationId_,loop});
    return core::Status::success();
}

core::Result<AuditionSourceSelector::TerminalActivationIntent>
AuditionSourceSelector::capture_terminal_activation_intent() const
{
    using I=TerminalActivationIntent;
    auto refused=[](const char* message)->core::Result<I> {
        return core::Result<I>::failure(core::Error{
            core::ErrorCode::InvalidState,message});
    };
    // Distinguish target state from published manual availability. Both
    // are required and neither is permission to borrow an old device
    // realization. The coordinator will surface this precise diagnostic,
    // while every later SOURCE and sink-ownership guard remains unchanged.
    if (!playback_)
        return refused("M17 activation has no playback transport.");
    if (activeTarget_ != AuditionTarget::PROCESSED)
        return refused("M17 activation requires PROCESSED audition target.");
    if (!prepared_ || !processed_ || !processedRealizationId_
        || processedRealizationId_->value == 0)
        return refused("M17 activation has no accepted complete PROCESSED manual owner.");
    const auto& manual=*processed_;
    const auto range=manual.render_window();
    if(range.begin().value()!=0
       ||manual.frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE
       ||manual.view().frame_count().value()<=0
       ||manual.view().absolute_start_frame().value()!=0)
        return refused("M17 activation needs an origin-zero complete SOURCE manual owner.");
    const auto before=playback_->playback_snapshot();
    if(!before)return core::Result<I>::failure(*before.error());
    if(before.value()->state!=core::PlaybackState::STOPPED
       &&before.value()->state!=core::PlaybackState::PLAYING
       &&before.value()->state!=core::PlaybackState::PAUSED)
        return refused("M17 activation has no valid audible transport state.");
    if(before.value()->audibleRealization.phase
            !=core::AudibleHandoffPhase::NEW
       ||before.value()->audibleRealization.realizationId
            !=processedRealizationId_
       ||before.value()->duration!=std::optional{manual.view().frame_count()})
        return refused("M17 activation cannot borrow another device realization.");
    const auto source=playback_->source_display_snapshot();
    const auto after=playback_->playback_snapshot();
    if(!source)return core::Result<I>::failure(*source.error());
    if(!after)return core::Result<I>::failure(*after.error());
    // Snapshot is an eligibility capture only. A later user seek, device
    // handoff, region edit or source change MUST invalidate it before install.
    // PLAYING advances frames between otherwise stable serialized reads.
    // Match owner/epoch/loop/state instead of requiring an impossible
    // byte-identical playhead. The middle SOURCE snapshot is the cue to save.
    if(after.value()->state!=before.value()->state
       ||after.value()->audibleRealization
           !=before.value()->audibleRealization
       ||after.value()->duration!=before.value()->duration
       ||after.value()->loop!=before.value()->loop
       ||after.value()->seekSerial!=before.value()->seekSerial
       ||after.value()->traversalSerial!=before.value()->traversalSerial
       ||after.value()->loopWrapCount!=before.value()->loopWrapCount
       ||source.value()->position.value()<0
       ||source.value()->position>range.end()
       ||source.value()->duration!=manual.view().frame_count()
       ||source.value()->state!=before.value()->state)
        return refused("M17 activation SOURCE and device clocks are not stable.");
    const auto actualLoop=sourceLoopProvider_?sourceLoopProvider_():std::nullopt;
    if(source.value()->loop!=actualLoop
       ||(actualLoop&&(actualLoop->begin()<range.begin()
                      ||actualLoop->end()>range.end())))
        return refused("M17 activation loop snapshot is stale.");
    return core::Result<I>::success(I{
        processed_,*processedRealizationId_,source.value()->position,
        actualLoop,before.value()->state,before.value()->seekSerial,
        before.value()->traversalSerial,before.value()->loopWrapCount});
}

core::Result<core::RealizationId>
AuditionSourceSelector::reserve_private_terminal_realization_id(
    std::shared_ptr<const render::RenderResult> prepared_owner,
    std::shared_ptr<const render::RenderResult> manual_owner,
    std::optional<core::RealizationId> manual_id)
{
    // Ownership and audible-device authority are independent. A private
    // terminal candidate may never borrow an unselected or stale Manual ID.
    if (!prepared_owner || !manual_owner || !manual_id
        || manual_id->value == 0
        || prepared_ != prepared_owner || processed_ != manual_owner
        || processedRealizationId_ != manual_id
        || activeTarget_ != AuditionTarget::PROCESSED
        || !playback_) {
        return core::Result<core::RealizationId>::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M17 private ID requires current PREPARED/MANUAL owners and the selected PROCESSED target."});
    }
    auto current = playback_->playback_snapshot();
    if (!current) {
        return core::Result<core::RealizationId>::failure(*current.error());
    }
    const auto range = manual_owner->render_window();
    if (range.begin().value() != 0
        || current.value()->state != core::PlaybackState::STOPPED
        || current.value()->audibleRealization.phase
            != core::AudibleHandoffPhase::NEW
        || current.value()->audibleRealization.realizationId != manual_id
        || !current.value()->duration
        || *current.value()->duration != manual_owner->view().frame_count()) {
        return core::Result<core::RealizationId>::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M17 private ID requires the stopped exact audible manual PROCESSED realization."});
    }
    if (nextRealizationIdValue_
        == std::numeric_limits<std::uint64_t>::max()) {
        return core::Result<core::RealizationId>::failure(core::Error{
            core::ErrorCode::IntegerOverflow,
            "The shared MANUAL/TERMINAL realization ID sequence is exhausted."});
    }
    // Burn the reserved ID even if a subsequent terminal prepare fails:
    // another audio owner may have briefly observed that identity.
    const core::RealizationId terminalId{nextRealizationIdValue_++};
    return core::Result<core::RealizationId>::success(terminalId);
}

void AuditionSourceSelector::set_source_loop_provider(SourceLoopProvider provider)
{
    sourceLoopProvider_ = std::move(provider);
}

void AuditionSourceSelector::set_reference_loop_provider(SourceLoopProvider provider)
{
    referenceLoopProvider_ = std::move(provider);
}

std::optional<dsp::RawDcObservation> AuditionSourceSelector::raw_dc_observation(
    const dsp::RawDcObservationRequest& current) const
{
    if(QThread::currentThread()!=thread()||m18SourceAdmissionActive_||
       m18SourcePublicationActive_||!source_||!prepared_||
       !source_->same_resource_identity(current.resource)||!rawDcObservation_||
       !rawDcObservation_->matches_current_request(current))
        return std::nullopt;
    return rawDcObservation_;
}

bool AuditionSourceSelector::raw_available() const noexcept
{
    // This private predicate is also needed during an authorized owner
    // mutation, when external raw_source_snapshot() must remain blocked.
    return QThread::currentThread()==thread()&&source_&&prepared_&&rawSource_&&
        rawSource_->pcm&&rawSource_->selector_source_epoch==sourceEpoch_&&
        rawSource_->resource.same_resource_identity(*source_);
}

std::optional<AuditionSourceSelector::RawSourceSnapshot>
AuditionSourceSelector::raw_source_snapshot() const
{
    if(QThread::currentThread()!=thread()||m18SourceAdmissionActive_||
       m18SourcePublicationActive_||!source_||!prepared_||!rawSource_||
       rawSource_->selector_source_epoch!=sourceEpoch_||
       !rawSource_->resource.same_resource_identity(*source_))
        return std::nullopt;
    return rawSource_;
}

core::Status AuditionSourceSelector::source_committed(
    const core::ResourceReference& source,
    const dsp::RawDcObservationRequest* raw_dc_request,
    RawRetention raw_retention,
    RawAllocationAdmission raw_admission,
    RawAllocationLeaseProvider raw_lease_provider)
{
    if((raw_dc_request||raw_admission||raw_lease_provider||raw_retention==RawRetention::retain_immutable)
        &&QThread::currentThread()!=thread())
        return unavailable("RP_RAW_DC_REQUIRES_OWNER_THREAD");
    if((raw_admission||raw_lease_provider)&&raw_retention!=RawRetention::retain_immutable)
        return unavailable("RP_RAW_ALLOCATION_POLICY_REQUIRES_RETENTION");
    if((raw_admission||raw_lease_provider)&&!m18MutationAdmission_)
        return unavailable("RP_RAW_ALLOCATION_POLICY_REQUIRES_M18_OWNER");
    if(m18MutationAdmission_&&raw_retention==RawRetention::retain_immutable&&!raw_admission&&!raw_lease_provider)
        return unavailable("RP_RAW_RETENTION_REQUIRES_ALLOCATION_POLICY");
    if(const auto admission=admit_m18_source_mutation("source_committed");
       !admission)return admission;
    M18ScopedAuditionMutation lifetime{
        m18MutationAdmission_?&m18SourcePublicationActive_:nullptr};
    (void)lifetime;
    // An admitted source replacement retires the previous diagnostic even
    // if later transport/decoding work fails. Refused admission is a no-op.
    rawDcObservation_.reset();
    rawSource_.reset();
    if(const auto retired=retire_private_transfer_audition();!retired)return retired;
    offlineProcessedAuthority_.reset();
    if(sourceEpoch_==std::numeric_limits<std::uint64_t>::max())
        return unavailable("OFFLINE_MASTER_SOURCE_EPOCH_EXHAUSTED");
    auto cleared = playback_->stop_and_clear();
    if (!cleared) {
        fail_closed(*cleared.error());
        return cleared;
    }
    ++sourceEpoch_;
    source_ = source;
    sourceDerivedCue_ = core::FrameIndex{0};
    prepared_.reset();
    processed_.reset();
    processedRealizationId_.reset();
    activeTarget_.reset();

    if (gold_) {
        if (source.same_resource_identity(*gold_)) {
            gold_.reset();
            goldRate_.reset();
            goldFrames_.reset();
        } else {
            auto same = platform::windows::same_underlying_local_file(source, *gold_);
            if (!same || *same.value()) {
                gold_.reset();
                goldRate_.reset();
                goldFrames_.reset();
            }
        }
    }

    auto materialized = materialize_prepared(source,raw_dc_request,raw_retention,raw_admission,raw_lease_provider);
    if (!materialized) {
        fail_closed(*materialized.error());
        return materialized;
    }
    statusText_.clear();
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::install_inactive_rp_reopen_pair(
    const core::ResourceReference& source,std::uint64_t prospectiveEpoch,
    const std::shared_ptr<const audio::AudioBuffer>& raw,
    const std::shared_ptr<const render::RenderResult>& prepared)
{
    if(QThread::currentThread()!=thread()||!m18MutationAdmission_||
       m18SourceAdmissionActive_||m18SourcePublicationActive_||!playback_||
       privateTransferAudition_||!source.permissions().can_read()||!raw||!prepared||
       sourceEpoch_==(std::numeric_limits<std::uint64_t>::max)()||
       prospectiveEpoch!=sourceEpoch_+1U)
        return unavailable("RP_REOPEN_SELECTOR_OWNER_OR_EPOCH");
    const auto view=raw->view();
    if(view.absolute_range().begin()!=core::FrameIndex{0}||
       view.frame_count().value()<=0||
       prepared->frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       prepared->view().format()!=view.format()||
       prepared->render_window()!=view.absolute_range()||
       prepared->view().absolute_range()!=view.absolute_range()||
       !prepared->runtime_restore_candidate()||!prepared->signatures().empty())
        return unavailable("RP_REOPEN_SELECTOR_NATIVE_PAIR");
    const auto sink=playback_->playback_snapshot();
    if(!sink||sink.value()->state!=core::PlaybackState::NO_SOURCE||
       sink.value()->audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
       sink.value()->audibleRealization.realizationId)
        return unavailable("RP_REOPEN_SELECTOR_DEVICE_NOT_EMPTY");
    // Match ordinary SOURCE/REFERENCE separation, but refuse ambiguous
    // file identity rather than changing the old independent reference.
    if(gold_){
        if(source.same_resource_identity(*gold_))
            return unavailable("RP_REOPEN_SELECTOR_REFERENCE_COLLISION");
        const auto same=platform::windows::same_underlying_local_file(source,*gold_);
        if(!same||*same.value())
            return unavailable("RP_REOPEN_SELECTOR_REFERENCE_COLLISION");
    }
    // Prepare the small owner metadata before consuming the actual child
    // admission. The existing physical Project/SOURCE lease must allow
    // exactly the ordinary selector SOURCE commit operation.
    auto nextSource=source;
    RawSourceSnapshot nextRaw{source,prospectiveEpoch,raw};
    if(const auto admitted=admit_m18_source_mutation("source_committed");!admitted)return admitted;
    M18ScopedAuditionMutation lifetime{&m18SourcePublicationActive_};
    (void)lifetime;
    rawDcObservation_.reset();
    offlineProcessedAuthority_.reset();
    processed_.reset();
    processedRealizationId_.reset();
    activeTarget_.reset();
    sourceDerivedCue_=core::FrameIndex{0};
    sourceEpoch_=prospectiveEpoch;
    source_=std::move(nextSource);
    rawSource_=std::move(nextRaw);
    prepared_=prepared;
    playback_->set_source_derived_active(false);
    statusText_.clear();
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::park_stopped_restore_audition()
{
    if(QThread::currentThread()!=thread()||!m18MutationAdmission_||
       m18SourceAdmissionActive_||m18SourcePublicationActive_||!playback_||
       privateTransferAudition_||!raw_available()||!prepared_)
        return unavailable("RP_PARK_RESTORE_OWNER");
    const auto sink=playback_->playback_snapshot();
    if(!sink)return core::Status::failure(*sink.error());
    if(!activeTarget_){
        if(sink.value()->state==core::PlaybackState::NO_SOURCE&&
           !sink.value()->duration&&!sink.value()->loop&&
           !playback_->paired_audition_active()&&
           sink.value()->audibleRealization.phase==core::AudibleHandoffPhase::UNAVAILABLE&&
           !sink.value()->audibleRealization.realizationId){
            // A newly decoded, never-auditioned source can already be
            // physically empty while the view model still has its default
            // SOURCE-mode flag. Reconcile only the display route, not the
            // canonical epoch, cue, PCM, or a foreign transport owner.
            playback_->set_source_derived_active(false);
            return core::Status::success();
        }
        return unavailable("RP_PARK_RESTORE_UNKNOWN_DEVICE");
    }
    if((*activeTarget_!=AuditionTarget::RAW&&*activeTarget_!=AuditionTarget::PREPARED)||
       sink.value()->state!=core::PlaybackState::STOPPED||
       sink.value()->audibleRealization.realizationId)
        return unavailable("RP_PARK_RESTORE_REQUIRES_STOPPED_NATIVE_AUDITION");
    const auto cue=playback_->source_display_snapshot();
    const auto range=prepared_->render_window();
    if(!cue||cue.value()->position<range.begin()||cue.value()->position>range.end())
        return unavailable("RP_PARK_RESTORE_CUE");
    const auto saved=cue.value()->position;
    // Use existing audited switch admission before retiring the stopped
    // device. Capture future repair requests AFTER this epoch transition.
    if(const auto admitted=admit_m18_source_mutation("switch_target");!admitted)return admitted;
    M18ScopedAuditionMutation lifetime{&m18SourcePublicationActive_};
    (void)lifetime;
    const auto cleared=playback_->stop_and_clear();
    if(!cleared){fail_closed(*cleared.error());return cleared;}
    const auto after=playback_->playback_snapshot();
    if(!after||after.value()->state!=core::PlaybackState::NO_SOURCE||
       after.value()->audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
       after.value()->audibleRealization.realizationId){
        const core::Error error{core::ErrorCode::InvalidState,"RP_PARK_RESTORE_DEVICE_READBACK"};
        fail_closed(error);return core::Status::failure(error);
    }
    sourceDerivedCue_=saved;
    activeTarget_.reset();
    offlineProcessedAuthority_.reset();
    playback_->set_source_derived_active(false);
    statusText_.clear();
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::preflight_inactive_rp_prepared_candidate(
    const RawSourceSnapshot& expected_raw,
    const std::shared_ptr<const render::RenderResult>& predecessor,
    const std::shared_ptr<const render::RenderResult>& candidate,
    bool exactHistoryRoot) const
{
    if(QThread::currentThread()!=thread()||!m18MutationAdmission_||
       m18SourceAdmissionActive_||m18SourcePublicationActive_||!playback_||
       activeTarget_||privateTransferAudition_||!predecessor||!candidate||
       predecessor==candidate||prepared_!=predecessor)
        return unavailable("RP_PREPARED_INSTALL_OWNER_OR_TARGET");
    const auto raw=raw_source_snapshot();
    if(!raw||raw->pcm!=expected_raw.pcm||
       raw->selector_source_epoch!=expected_raw.selector_source_epoch||
       !raw->resource.same_resource_identity(expected_raw.resource)||
       candidate->view().format()!=raw->pcm->view().format()||
       candidate->render_window()!=raw->pcm->view().absolute_range()||
       candidate->frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       candidate->chain_revision()!=predecessor->chain_revision()||
       (exactHistoryRoot?candidate->runtime_restore_candidate():
          (!candidate->runtime_restore_candidate()||!candidate->signatures().empty())))
        return unavailable("RP_PREPARED_INSTALL_STALE_OR_GEOMETRY");
    const auto sink=playback_->playback_snapshot();
    if(!sink||sink.value()->state!=core::PlaybackState::NO_SOURCE||
       sink.value()->audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
       sink.value()->audibleRealization.realizationId)
        return unavailable("RP_PREPARED_INSTALL_DEVICE_NOT_EMPTY");
    return core::Status::success();
}

core::Status AuditionSourceSelector::install_inactive_rp_prepared_candidate(
    const RawSourceSnapshot& expected_raw,
    const std::shared_ptr<const render::RenderResult>& predecessor,
    const std::shared_ptr<const render::RenderResult>& candidate,
    bool exactHistoryRoot)
{
    if(const auto ready=preflight_inactive_rp_prepared_candidate(expected_raw,predecessor,candidate,exactHistoryRoot);!ready)
        return ready;
    if(const auto admitted=admit_m18_source_mutation("set_prepared");!admitted)return admitted;
    M18ScopedAuditionMutation lifetime{&m18SourcePublicationActive_};
    (void)lifetime;
    // All following owner changes are nonallocating shared-owner moves.
    // No PCM handoff, no new PROCESSED ID, no RAW/REFERENCE replacement.
    offlineProcessedAuthority_.reset();
    processed_.reset();
    processedRealizationId_.reset();
    prepared_=candidate;
    statusText_.clear();
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::set_prepared_realization(
    render::RenderResult realization)
{
    if(const auto admission=admit_m18_source_mutation("set_prepared");
       !admission)return admission;
    M18ScopedAuditionMutation lifetime{
        m18MutationAdmission_?&m18SourcePublicationActive_:nullptr};
    (void)lifetime;
    if(const auto retired=retire_private_transfer_audition();!retired)return retired;
    offlineProcessedAuthority_.reset();
    if (activeTarget_ == AuditionTarget::PREPARED) {
        auto cleared = playback_->stop_and_clear();
        if (!cleared) {
            return cleared;
        }
        activeTarget_.reset();
    }
    prepared_ = std::make_shared<const render::RenderResult>(std::move(realization));
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::set_processed_realization(
    render::RenderResult realization)
{
    // PREPARE a candidate off to the side. Invalid/exhausted realizations
    // cannot revoke M18 consent, even when the worker owns a commit.
    // Validate owner affinity before reading mutable selector identities.
    if(m18MutationAdmission_) {
        if(QThread::currentThread()!=thread())
            return unavailable("M18_PROCESSED_PREFLIGHT_REQUIRES_QT_OWNER_THREAD");
        if(m18SourceAdmissionActive_||m18SourcePublicationActive_)
            return unavailable("M18_PROCESSED_PREFLIGHT_REENTRANT_MUTATION");
    }
    if (nextRealizationIdValue_
        == std::numeric_limits<std::uint64_t>::max()) {
        return core::Status::failure(core::Error{
            core::ErrorCode::IntegerOverflow,
            "Processed realization identity sequence is exhausted."});
    }

    const core::RealizationId candidateRealizationId{
        nextRealizationIdValue_};
    auto identityBound =
        realization.bind_compressor_telemetry_realization_id(
            candidateRealizationId);
    if (!identityBound) {
        return identityBound;
    }
    // Bind stage-capture provenance to the SAME candidate before publishing
    // the Processed realization or handing PCM off to playback.
    auto msIdentityBound =
        realization.bind_stereo_ms_stage_output_realization_id(
            candidateRealizationId);
    if (!msIdentityBound) {
        return msIdentityBound;
    }
    realization.bind_linked_activity_realization_id(candidateRealizationId);
    auto candidate = std::make_shared<const render::RenderResult>(
        std::move(realization));

    // M18 real Product preflight: a stale DEVICE/SOURCE cue outside the
    // replacement PCM is a rejected request, not an export-epoch change.
    // Compute the rebased cue without touching Product/Qt state; keep M17
    // legacy UI errors when the optional epoch controller is uninstalled.
    std::optional<core::FrameIndex> m18ValidatedCue;
    if(m18MutationAdmission_&&activeTarget_==AuditionTarget::PROCESSED) {
        const auto range=candidate->render_window();
        auto snapshot=playback_->source_display_snapshot();
        auto cue=snapshot?snapshot.value()->position:sourceDerivedCue_;
        if(cue==range.end())cue=range.begin();
        if(cue<range.begin()||cue>range.end())
            return unavailable("Source cue is outside the available realization range.");
        m18ValidatedCue=cue;
    }

    // The candidate's telemetry and exact stage provenance have been
    // validated; the next action can actually replace Product state.
    if(const auto admission=admit_m18_source_mutation("set_processed");
       !admission)return admission;
    M18ScopedAuditionMutation lifetime{
        m18MutationAdmission_?&m18SourcePublicationActive_:nullptr};
    (void)lifetime;
    if(const auto retired=retire_private_transfer_audition();!retired)return retired;
    offlineProcessedAuthority_.reset();
    if (activeTarget_ == AuditionTarget::PROCESSED) {
        const auto range = candidate->render_window();
        // PROCESSED can temporarily be OUTPUT_RATE private audio. Preserve
        // the original SOURCE playhead, never store an output-rate cursor.
        if(m18ValidatedCue) {
            sourceDerivedCue_=*m18ValidatedCue;
        } else {
            auto snapshot = playback_->source_display_snapshot();
            if (snapshot) {
                sourceDerivedCue_ = snapshot.value()->position;
            }
            if (sourceDerivedCue_.value() == range.end().value()) {
                sourceDerivedCue_ = range.begin();
            }
            if (sourceDerivedCue_ < range.begin() || sourceDerivedCue_ > range.end()) {
                publish_error(QStringLiteral("Source cue is outside the available realization range."));
                return unavailable("Source cue is outside the available realization range.");
            }
        }

        playback_->set_source_derived_active(true);
        auto handedOff = playback_->handoff_pcm(
            candidate->view(), candidate, candidateRealizationId);
        if (!handedOff) {
            publish_error(QString::fromStdString(handedOff.error()->message()));
            return handedOff;
        }

        const auto loop = sourceLoopProvider_ ? sourceLoopProvider_() : std::nullopt;
        if (!loop || (loop->begin() >= range.begin() && loop->end() <= range.end())) {
            static_cast<void>(playback_->set_loop_source_range(loop));
        } else {
            static_cast<void>(playback_->set_loop_source_range(std::nullopt));
        }

        processed_ = candidate;
        processedRealizationId_ = candidateRealizationId;
        ++nextRealizationIdValue_;
        statusText_.clear();
        emit changed();
        return core::Status::success();
    }

    processed_ = candidate;
    processedRealizationId_ = candidateRealizationId;
    ++nextRealizationIdValue_;
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::set_gold(
    core::ResourceReference reference,
    core::SampleRate sampleRate,
    core::FrameCount frameCount)
{
    // An invalid alias to SOURCE is not a GOLD mutation and must not
    // withdraw a current M18 verified Master. Reject wrong-thread and
    // nested Qt writes BEFORE looking at the SOURCE path or filesystem.
    if(m18MutationAdmission_) {
        if(QThread::currentThread()!=thread())
            return unavailable("M18_GOLD_PREFLIGHT_REQUIRES_QT_OWNER_THREAD");
        if(m18SourceAdmissionActive_||m18SourcePublicationActive_)
            return unavailable("M18_GOLD_PREFLIGHT_REENTRANT_MUTATION");
    }
    if (source_) {
        if (source_->same_resource_identity(reference)) {
            return unavailable("Reference must be a file distinct from Source.");
        }
        auto same = platform::windows::same_underlying_local_file(*source_, reference);
        if (!same) {
            return core::Status::failure(*same.error());
        }
        if (*same.value()) {
            return unavailable("Reference must not be an alias of the Source file.");
        }
    }
    // Exact file-identity preflight is complete. Only now may the
    // Product revoke consent and mutate GOLD or the audio handoff.
    if(const auto admission=admit_m18_source_mutation("set_gold");
       !admission)return admission;
    M18ScopedAuditionMutation lifetime{
        m18MutationAdmission_?&m18SourcePublicationActive_:nullptr};
    (void)lifetime;
    if(const auto retired=retire_private_transfer_audition();!retired)return retired;
    offlineProcessedAuthority_.reset();
    // The file picker may already have probed a valid WAV while the
    // Windows playback endpoint refuses to install it. On that failure,
    // retain the previous REFERENCE identity, matching GoldSelection's
    // uncommitted UI state. Never publish mixed old/new GOLD owners.
    const auto previousGold=gold_;
    const auto previousRate=goldRate_;
    const auto previousFrames=goldFrames_;
    const auto previousCue=goldCue_;
    const bool wasGold=activeTarget_==AuditionTarget::GOLD;
    bool wasPlaying=false;
    if(wasGold) {
        const auto old=playback_->playback_snapshot();
        wasPlaying=old &&old.value()->state==core::PlaybackState::PLAYING;
        auto cleared = playback_->stop_and_clear();
        if (!cleared) {
            return cleared;
        }
        activeTarget_.reset();
    }
    gold_ = std::move(reference);
    goldRate_ = sampleRate;
    goldFrames_ = frameCount;
    goldCue_ = core::FrameIndex{0};
    // Replacing an actively auditioned REFERENCE must retain the selected
    // target. Install the NEW file at cue zero, never the previous loop
    // (its separate region is reset when the new selection is published).
    if(wasGold) {
        playback_->set_source_derived_active(false);
        const auto prepared=playback_->prepare_file(*gold_,goldRate_->value());
        if(!prepared) {
            gold_=previousGold;
            goldRate_=previousRate;
            goldFrames_=previousFrames;
            goldCue_=previousCue;
            // The earlier device has already been retired, so there is
            // intentionally no selected/audible target until explicit
            // recovery. Retaining an old selector target would be a lie.
            publish_error(QString::fromStdString(prepared.error()->message()));
            return prepared;
        }
        if(wasPlaying)playback_->playOrResume();
        activeTarget_=AuditionTarget::GOLD;
    }
    statusText_.clear();
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::clear_gold()
{
    if(m18MutationAdmission_ &&QThread::currentThread()!=thread())
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_GOLD_CLEAR_WRONG_OWNER_THREAD"});
    // Already-empty GOLD cannot revoke a retained M18 verified master.
    if(m18MutationAdmission_ &&!gold_
       &&activeTarget_!=AuditionTarget::GOLD)
        return core::Status::success();
    if(const auto admission=admit_m18_source_mutation("clear_gold");
       !admission)return admission;
    M18ScopedAuditionMutation lifetime{
        m18MutationAdmission_?&m18SourcePublicationActive_:nullptr};
    (void)lifetime;
    if(const auto retired=retire_private_transfer_audition();!retired)return retired;
    offlineProcessedAuthority_.reset();
    const bool wasGold = activeTarget_ == AuditionTarget::GOLD;
    if (wasGold) {
        auto stored = store_active_cue();
        if (!stored) {
            return stored;
        }
        auto cleared = playback_->stop_and_clear();
        if (!cleared) {
            return cleared;
        }
        activeTarget_.reset();
    }
    gold_.reset();
    goldRate_.reset();
    goldFrames_.reset();
    if (!wasGold) {
        emit changed();
        return core::Status::success();
    }
    if (prepared_) {
        return switch_to_after_authorized_mutation(AuditionTarget::PREPARED);
    }
    if (processed_) {
        return switch_to_after_authorized_mutation(AuditionTarget::PROCESSED);
    }
    playback_->set_source_derived_active(false);
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::switch_to(AuditionTarget target)
{
    // The optional M18 Product gate has one owner thread. No listener may
    // publish Qt errors from a worker, and a true no-op cannot burn an epoch.
    if(m18MutationAdmission_ &&QThread::currentThread()!=thread())
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_AUDITION_SWITCH_WRONG_OWNER_THREAD"});
    // RAW is only admitted for a guarded, current immutable source.
    // In particular a missing RAW is not a reason to clear PREPARED.
    if(target==AuditionTarget::RAW&&(!raw_available()||!m18MutationAdmission_))
        return unavailable("RP_RAW_AUDITION_REQUIRES_CURRENT_GUARDED_RAW");
    if(m18MutationAdmission_) {
        if(activeTarget_==target)return core::Status::success();
        if((target==AuditionTarget::PREPARED &&!prepared_)
           ||(target==AuditionTarget::PROCESSED &&!processed_)
           ||(target==AuditionTarget::GOLD &&!gold_))
            return unavailable("The requested audition target has no authoritative realization.");
    }
    // First reject an M17-ineligible switch without touching the M18
    // Product epoch. This callback is a read-only coordinator preflight,
    // not DEVICE retirement or an M17 rendering mutation.
    if(activeTarget_==AuditionTarget::PROCESSED
       &&target!=AuditionTarget::PROCESSED
       &&independentAuditionPreflight_) {
        const auto eligible=independentAuditionPreflight_(target);
        if(!eligible)return eligible;
    }
    // Admission must precede ANY physical M17 retirement. In particular
    // an active M18 export/epoch lease can deny switch_target; the rejected
    // click may not retire audible M17 while leaving PROCESSED selected.
    // Keep M18's publication RAII BELOW the parking callback because
    // M17 retirement may legally restore its exact MANUAL through the
    // selector's separate nested "restore_manual" transaction.
    if(const auto admission=admit_m18_source_mutation("switch_target");
       !admission)return admission;
    // An already verified M17 DEVICE/session must be parked using the
    // existing exact-owner comparison transaction BEFORE this transport
    // switch retires its sink. Never start a second M17 render, change
    // limiter bypass or reenter the selector from an unrelated callback.
    if(activeTarget_==AuditionTarget::PROCESSED
       &&target!=AuditionTarget::PROCESSED &&beforeIndependentAudition_) {
        const auto parked=beforeIndependentAudition_(target);
        if(!parked)return parked; // current target remains untouched
    }
    M18ScopedAuditionMutation lifetime{
        m18MutationAdmission_?&m18SourcePublicationActive_:nullptr};
    (void)lifetime;
    return switch_to_after_authorized_mutation(target);
}

core::Status AuditionSourceSelector::switch_to_after_authorized_mutation(
    AuditionTarget target)
{
    if(const auto retired=retire_private_transfer_audition();!retired)return retired;
    offlineProcessedAuthority_.reset();
    if ((target == AuditionTarget::RAW && !raw_available())
        || (target == AuditionTarget::PREPARED && !prepared_)
        || (target == AuditionTarget::PROCESSED && !processed_)
        || (target == AuditionTarget::GOLD && !gold_)) {
        return unavailable("The requested audition target has no authoritative realization.");
    }
    if (activeTarget_ == target) {
        return core::Status::success();
    }

    bool wasPlaying = false;
    if (activeTarget_) {
        auto snapshot = playback_->playback_snapshot();
        if (snapshot && snapshot.value()->state == core::PlaybackState::PLAYING) {
            wasPlaying = true;
        }
    }

    // R1d-P2 isolated research-only: the PLAYING, same-format
    // PREPARED/PROCESSED switch is an immutable PCM handoff on the existing
    // output queue. Never stop the Windows sink, clear its FIFO, manufacture
    // an M16 proof, or touch the terminal/REFERENCE route. If the new source
    // is structurally incompatible, preserve the legacy stop/reprepare path.
    if (researchP2SeamlessTargetSwitch_ && wasPlaying && activeTarget_
        && (*activeTarget_ == AuditionTarget::PREPARED || *activeTarget_ == AuditionTarget::PROCESSED)
        && (target == AuditionTarget::PREPARED || target == AuditionTarget::PROCESSED)
        && prepared_ && processed_) {
        const auto current = *activeTarget_ == AuditionTarget::PREPARED
            ? prepared_ : processed_;
        const auto incoming = target == AuditionTarget::PREPARED
            ? prepared_ : processed_;
        const auto currentView = current->view();
        const auto incomingView = incoming->view();
        const auto coherent = currentView.format() == incomingView.format()
            && currentView.absolute_range() == incomingView.absolute_range()
            && currentView.timebase().frame_domain_id()
                == audio::FrameDomainId::SOURCE_PROCESSING_RATE
            && incomingView.timebase().frame_domain_id()
                == audio::FrameDomainId::SOURCE_PROCESSING_RATE;
        if (coherent) {
            // The underlying handoff verifies the device-side cue and loop
            // before replacing any owner. Do not fall back to destructive
            // stop/reprepare if it rejects the candidate.
            auto stored = store_active_cue();
            if (!stored) return stored;
            const auto incomingId = target == AuditionTarget::PROCESSED
                ? processedRealizationId_ : std::nullopt;
            auto handedOff = playback_->handoff_pcm(
                incomingView, incoming, incomingId);
            if (!handedOff) {
                publish_error(QString::fromStdString(handedOff.error()->message()));
                return handedOff;
            }
            activeTarget_ = target;
            statusText_.clear();
            emit changed();
            return core::Status::success();
        }
    }

    auto stored = store_active_cue();
    if (!stored) {
        fail_closed(*stored.error());
        return stored;
    }
    auto cleared = playback_->stop_and_clear();
    if (!cleared) {
        fail_closed(*cleared.error());
        return cleared;
    }
    activeTarget_.reset();

    core::Status preparedStatus = core::Status::success();
    if (target == AuditionTarget::GOLD) {
        playback_->set_source_derived_active(false);
        preparedStatus = playback_->prepare_file(*gold_, goldRate_->value());
        if (preparedStatus) {
            const auto loop=referenceLoopProvider_?referenceLoopProvider_():std::nullopt;
            if(loop) {
                // set_loop_reference_range() requires a genuine GOLD file
                // owner. At this point the correct file has been installed,
                // but activeTarget_ MUST remain unpublished until seek and
                // playback resume succeed. Grant only this synchronous
                // reattachment interval, never a generic device bypass.
                referenceDeviceInstalling_=true;
                struct ReferenceInstallScope final {
                    bool& flag;
                    ~ReferenceInstallScope(){flag=false;}
                } referenceInstallScope{referenceDeviceInstalling_};
                (void)referenceInstallScope;
                preparedStatus=playback_->set_loop_reference_range(loop);
                // A previous cue may fall outside an armed REFERENCE region.
                // Reposition only this independent timeline before playback.
                if(preparedStatus && (goldCue_<loop->begin()
                    ||goldCue_>=loop->end()))
                    goldCue_=loop->begin();
            }
        }
        if (preparedStatus && goldCue_.value() > 0) {
            preparedStatus = playback_->seek_target_frame(goldCue_);
        }
    } else if(target==AuditionTarget::RAW) {
        playback_->set_source_derived_active(true);
        const auto owner=rawSource_->pcm;
        const auto view=owner->view();
        preparedStatus=prepare_source_pcm(view,view.absolute_range(),owner,std::nullopt);
    } else {
        playback_->set_source_derived_active(true);
        const auto& real =
            (target == AuditionTarget::PREPARED ? prepared_ : processed_);
        const auto realizationId =
            target == AuditionTarget::PROCESSED
            ? processedRealizationId_
            : std::nullopt;
        preparedStatus = prepare_realization(
            *real, real, realizationId);
    }
    if (!preparedStatus) {
        fail_closed(*preparedStatus.error());
        return preparedStatus;
    }

    if (wasPlaying) {
        playback_->playOrResume();
        auto newSnapshot = playback_->playback_snapshot();
        if (newSnapshot && newSnapshot.value()->state != core::PlaybackState::PLAYING) {
            fail_closed(core::Error{
                core::ErrorCode::InvalidState,
                "Failed to resume playback after audition target switch."});
            return unavailable("Failed to resume playback after audition target switch.");
        }
    }

    activeTarget_ = target;
    statusText_.clear();
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::restore_manual_processed_after_terminal(
    std::shared_ptr<const render::RenderResult> expectedManual,
    core::RealizationId expectedManualId, core::FrameIndex sourceCue)
{
    if(const auto admission=admit_m18_source_mutation("restore_manual");
       !admission)return admission;
    M18ScopedAuditionMutation lifetime{
        m18MutationAdmission_?&m18SourcePublicationActive_:nullptr};
    (void)lifetime;
    auto refuse=[](const char* message) -> core::Status {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,message});
    };
    if(!playback_ || activeTarget_!=AuditionTarget::PROCESSED
       ||!expectedManual || expectedManualId.value==0
       ||processed_!=expectedManual
       ||processedRealizationId_!=std::optional{expectedManualId})
        return refuse("M17 return-to-manual requires the current exact selected predecessor.");
    // A current terminal sink, live or stopped, may ONLY be retired via
    // TerminalPrivateProductSession::cancel(). Never clear an alien owner.
    const auto sink=playback_->playback_snapshot();
    if(!sink) return core::Status::failure(*sink.error());
    if(sink.value()->state!=core::PlaybackState::NO_SOURCE
       ||sink.value()->audibleRealization.phase
            !=core::AudibleHandoffPhase::UNAVAILABLE
       ||sink.value()->audibleRealization.realizationId)
        return refuse("M17 return-to-manual requires an already retired empty sink.");
    const auto range=processed_->render_window();
    if(range.begin().value()!=0 || sourceCue.value()<0
       ||sourceCue>range.end())
        return refuse("M17 return-to-manual cue lies outside the full SOURCE programme.");

    // EOF has the same semantics as normal selector activation: begin.
    const auto canonical=sourceCue==range.end()?range.begin():sourceCue;
    const auto previousCue=sourceDerivedCue_;
    sourceDerivedCue_=canonical;
    playback_->set_source_derived_active(true);
    auto restored=prepare_realization(
        *expectedManual,expectedManual,expectedManualId);
    if(!restored) {
        sourceDerivedCue_=previousCue;
        // prepare_realization may have installed PCM before failing seek
        // or loop setup. Retire only the MANUAL ID that we just installed;
        // never clear a successor that won the device asynchronously.
        const auto current=playback_->playback_snapshot();
        if(current && current.value()->audibleRealization.phase
               ==core::AudibleHandoffPhase::NEW
           &&current.value()->audibleRealization.realizationId
               ==std::optional{expectedManualId})
            static_cast<void>(playback_->stop_and_clear());
        return restored;
    }
    const auto after=playback_->playback_snapshot();
    if(!after || after.value()->state!=core::PlaybackState::STOPPED
       ||after.value()->audibleRealization.phase
            !=core::AudibleHandoffPhase::NEW
       ||after.value()->audibleRealization.realizationId
            !=std::optional{expectedManualId}
       ||after.value()->position!=canonical
       ||after.value()->duration
            !=std::optional{expectedManual->view().frame_count()}) {
        sourceDerivedCue_=previousCue;
        // Fail closed; do not claim restored audio without exact ownership.
        if(after && after.value()->audibleRealization.phase
                ==core::AudibleHandoffPhase::NEW
            &&after.value()->audibleRealization.realizationId
                ==std::optional{expectedManualId})
            static_cast<void>(playback_->stop_and_clear());
        return refuse("M17 manual return failed its post-install sink identity check.");
    }
    statusText_.clear();
    emit changed();
    return core::Status::success();
}

void AuditionSourceSelector::selectRaw()
{
    if(QThread::currentThread()!=thread())return;
    auto result=switch_to(AuditionTarget::RAW);
    if(!result)publish_error(QString::fromStdString(result.error()->message()));
}

void AuditionSourceSelector::selectPrepared()
{
    if(m18MutationAdmission_ &&QThread::currentThread()!=thread())return;
    auto result = switch_to(AuditionTarget::PREPARED);
    if (!result) publish_error(QString::fromStdString(result.error()->message()));
}

void AuditionSourceSelector::selectProcessed()
{
    if(m18MutationAdmission_ &&QThread::currentThread()!=thread())return;
    auto result = switch_to(AuditionTarget::PROCESSED);
    if (!result) publish_error(QString::fromStdString(result.error()->message()));
}

void AuditionSourceSelector::selectGold()
{
    if(m18MutationAdmission_ &&QThread::currentThread()!=thread())return;
    auto result = switch_to(AuditionTarget::GOLD);
    if (!result) publish_error(QString::fromStdString(result.error()->message()));
}

core::Status AuditionSourceSelector::store_active_cue()
{
    if (!activeTarget_) {
        return core::Status::success();
    }
    auto snapshot = *activeTarget_ == AuditionTarget::GOLD
        ? playback_->playback_snapshot()
        : core::Result<core::PlaybackSnapshot>::failure(core::Error{
            core::ErrorCode::InvalidState, "Source-target cursor uses mapped coordinates."});
    if (*activeTarget_ == AuditionTarget::GOLD) {
        if (!snapshot) return core::Status::failure(*snapshot.error());
        goldCue_ = snapshot.value()->position;
        return core::Status::success();
    }
    auto source=playback_->source_display_snapshot();
    if (!source) return core::Status::failure(*source.error());
    sourceDerivedCue_=source.value()->position;
    return core::Status::success();
}

core::Status AuditionSourceSelector::prepare_realization(
    const render::RenderResult& realization,
    std::shared_ptr<const void> lifetime,
    std::optional<core::RealizationId> realizationId)
{
    return prepare_source_pcm(realization.view(),realization.render_window(),
        std::move(lifetime),realizationId);
}

core::Status AuditionSourceSelector::prepare_source_pcm(
    audio::AudioBufferView view,core::FrameRange range,
    std::shared_ptr<const void> lifetime,
    std::optional<core::RealizationId> realizationId)
{
    if (sourceDerivedCue_.value() == range.end().value()) {
        sourceDerivedCue_ = range.begin();
    }
    if (sourceDerivedCue_ < range.begin() || sourceDerivedCue_ > range.end()) {
        return unavailable("Source cue is outside the available realization range.");
    }
    auto prepared = playback_->prepare_pcm(
        view, std::move(lifetime), realizationId);
    if (!prepared) {
        return prepared;
    }
    if (sourceDerivedCue_.value() != range.begin().value()) {
        auto sought = playback_->seek_target_frame(sourceDerivedCue_);
        if (!sought) {
            return sought;
        }
    }
    const auto loop = sourceLoopProvider_ ? sourceLoopProvider_() : std::nullopt;
    if (loop && loop->begin() >= range.begin() && loop->end() <= range.end()) {
        return playback_->set_loop_source_range(loop);
    }
    return playback_->set_loop_source_range(std::nullopt);
}

core::Status AuditionSourceSelector::materialize_prepared(
    const core::ResourceReference& source,
    const dsp::RawDcObservationRequest* raw_dc_request,
    RawRetention raw_retention,
    const RawAllocationAdmission& raw_admission,
    const RawAllocationLeaseProvider& raw_lease_provider)
{
    auto resource = platform::windows::WindowsResourceReader::open_read_only(source);
    if (!resource) return core::Status::failure(*resource.error());
    auto reader = audio::WavReader::open(std::move(*resource.value()));
    if (!reader) return core::Status::failure(*reader.error());
    const auto info = (*reader.value())->info();
    const auto block=core::FrameCount::create(kRealizationBlockFrames);
    if(!block)return core::Status::failure(*block.error());
    const auto knownDecodeScratch=(*reader.value())->read_payload_scratch_upper_bound(*block.value());
    const auto admit_raw_phase=[&](internal::RpPcmPhase phase,
        internal::RpPcmLease& lease)->core::Status {
        if(!raw_admission&&!raw_lease_provider)return core::Status::success();
        if(!knownDecodeScratch)return unavailable("RP_RAW_DECODE_SCRATCH_UNAVAILABLE");
        const auto scratch=phase==internal::RpPcmPhase::before_source_decode?*knownDecodeScratch:0U;
        const RawAllocationRequest allocation{source,sourceEpoch_,
            info.audio_format(),info.frame_count(),phase,scratch};
        try{
            if(raw_admission){
                const auto admitted=raw_admission(allocation);
                if(!admitted)return admitted;
            }
            if(raw_lease_provider){
                lease=raw_lease_provider(allocation);
                if(!lease)return unavailable("RP_RAW_ALLOCATION_LEASE_REFUSED");
            }
            return core::Status::success();
        }catch(...){return unavailable("RP_RAW_ALLOCATION_POLICY_THROWN");}
    };
    // Lease declarations precede their allocations so early returns destroy
    // payloads before releasing the corresponding allocation marker.
    internal::RpPcmLease rawLease;
    if(const auto allowed=admit_raw_phase(internal::RpPcmPhase::before_source_decode,rawLease);!allowed)
        return allowed;
    auto decoded=internal::rp_decode_native_wav(**reader.value(),*block.value());
    if(!decoded)return core::Status::failure(*decoded.error());

    // This is the actual complete decoded RAW, before RESTORE_PREP.
    // Diagnostic failure must not turn a valid source into a failed
    // restoration or enable any processing. The request's extent and
    // format must be independently captured, never inferred from this view.
    std::optional<dsp::RawDcObservation> diagnostic;
    if(raw_dc_request&&source.same_resource_identity(raw_dc_request->resource)){
        auto observed=dsp::observe_raw_dc_mean(decoded.value()->view(),*raw_dc_request);
        if(observed)diagnostic=std::move(*observed.value());
    }

    auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
    if (!registry) return core::Status::failure(*registry.error());
    auto chain = dsp::ProcessingChain::create(
        *registry.value(),
        dsp::ProcessingChainContext{
            dsp::ProcessingStage::RESTORE_PREP, dsp::ChainSegment::REPAIR});
    if (!chain) return core::Status::failure(*chain.error());
    auto request = render::RenderRequest::create(
        decoded.value()->view(), decoded.value()->view().absolute_range(),
        *chain.value(), std::vector<dsp::ModuleExecutionBinding>{},
        *core::FrameCount::create(kRealizationBlockFrames).value());
    if (!request) return core::Status::failure(*request.error());
    internal::RpPcmLease preparedLease;
    if(const auto allowed=admit_raw_phase(internal::RpPcmPhase::decoded_raw_resident,preparedLease);!allowed)
        return allowed;
    auto rendered = render::render_preview(*request.value(), *registry.value());
    if (!rendered) return core::Status::failure(*rendered.error());
    // Move the existing decoded buffer only after successful native render.
    // No second decode or PCM copy. Additional resident RAW memory is
    // deliberately opt-in until the Product memory admission is designed.
    std::optional<RawSourceSnapshot> retained;
    std::shared_ptr<const render::RenderResult> preparedOwner;
    try {
        if(raw_retention==RawRetention::retain_immutable)
            retained=RawSourceSnapshot{source,sourceEpoch_,rawLease?
                internal::attach_rp_pcm_lease(std::move(*decoded.value()),rawLease):
                std::make_shared<const audio::AudioBuffer>(std::move(*decoded.value()))};
        preparedOwner=preparedLease?
            internal::attach_rp_pcm_lease(std::move(*rendered.value()),preparedLease):
            std::make_shared<const render::RenderResult>(std::move(*rendered.value()));
    }catch(...){return unavailable("RP_RAW_PREPARED_OWNER_ALLOCATION_FAILED");}
    prepared_=std::move(preparedOwner);
    rawSource_=std::move(retained);
    rawDcObservation_=std::move(diagnostic);
    emit changed();
    return core::Status::success();
}

core::Status AuditionSourceSelector::retire_private_transfer_audition()
{
    if(!privateTransferAudition_)return core::Status::success();
    const auto cleared=playback_->stop_and_clear();
    if(!cleared)return cleared;
    privateTransferAudition_.reset();
    statusText_.clear();
    return core::Status::success();
}

core::Status AuditionSourceSelector::begin_private_transfer_audition(
    std::shared_ptr<const render::RenderResult> candidate,
    std::shared_ptr<const render::RenderResult> expectedPrepared)
{
    if(QThread::currentThread()!=thread()||!playback_||!candidate||!expectedPrepared||
       prepared_!=expectedPrepared||privateTransferAudition_||
       activeTarget_!=AuditionTarget::PREPARED||
       candidate->view().format()!=prepared_->view().format()||
       candidate->render_window()!=prepared_->render_window()||
       candidate->frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)
        return unavailable("MANUAL_TRANSFER_AUDITION_INVALID_OWNER_OR_TARGET");
    if(const auto admission=admit_m18_source_mutation("switch_target");!admission)return admission;
    M18ScopedAuditionMutation lifetime{m18MutationAdmission_?&m18SourcePublicationActive_:nullptr};
    (void)lifetime;
    const auto stored=store_active_cue();
    if(!stored)return stored;
    const auto cleared=playback_->stop_and_clear();
    if(!cleared)return cleared;
    activeTarget_.reset();
    offlineProcessedAuthority_.reset();
    playback_->set_source_derived_active(false);
    // No public or accepted realization ID is assigned to this PCM.
    const auto prepared=playback_->prepare_pcm(candidate->view(),candidate,std::nullopt);
    if(!prepared){fail_closed(*prepared.error());return prepared;}
    privateTransferAudition_=std::move(candidate);
    const auto range=privateTransferAudition_->render_window();
    const auto cue=sourceDerivedCue_>=range.begin()&&sourceDerivedCue_<range.end()
        ?sourceDerivedCue_:range.begin();
    const auto sought=playback_->seek_target_frame(cue);
    if(!sought){fail_closed(*sought.error());return sought;}
    playback_->playOrResume();
    const auto snapshot=playback_->playback_snapshot();
    if(!snapshot||snapshot.value()->state!=core::PlaybackState::PLAYING) {
        const core::Error error{core::ErrorCode::InvalidState,"MANUAL_TRANSFER_AUDITION_PLAY_FAILED"};
        fail_closed(error);return core::Status::failure(error);
    }
    statusText_=QStringLiteral("TRANSFER CANDIDATE / NOT VERIFIED");
    emit changed();
    return core::Status::success();
}
core::Status AuditionSourceSelector::end_private_transfer_audition()
{
    if(QThread::currentThread()!=thread())return unavailable("MANUAL_TRANSFER_AUDITION_WRONG_THREAD");
    if(!privateTransferAudition_)return core::Status::success();
    // Use ordinary authorized switching to restore the existing PREPARED
    // owner at its saved SOURCE cue, not the candidate playback cursor.
    return switch_to(AuditionTarget::PREPARED);
}

void AuditionSourceSelector::fail_closed(const core::Error& error)
{
    static_cast<void>(playback_->stop_and_clear());
    activeTarget_.reset();
    privateTransferAudition_.reset();
    publish_error(QString::fromStdString(error.message()));
}

void AuditionSourceSelector::publish_error(QString message)
{
    statusText_ = std::move(message);
    emit changed();
}

void AuditionSourceSelector::clear_completed_m17_render_switch_refusal()
{
    // The denied switch was safe and did not change target/device/epochs.
    // Its M17-render-in-progress explanation is no longer current after
    // the worker finishes; do not clear any other, possibly live error.
    if(statusText_!=QStringLiteral(
        "M17_RENDER_IN_PROGRESS_FINISH_OR_CANCEL_BEFORE_AUDITION_SWITCH"))
        return;
    statusText_.clear();
    emit changed();
}

}  // namespace rgsml::app
