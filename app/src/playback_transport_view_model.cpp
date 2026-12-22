#include "playback_transport_view_model.hpp"

#include <QThread>

#include <algorithm>
#include <utility>

namespace rgsml::app {
namespace {

[[nodiscard]] QString user_message(core::ErrorCode code)
{
    switch (code) {
    case core::ErrorCode::ResourceNotFound:
        return QStringLiteral("Playback Source is no longer available. Select it again.");
    case core::ErrorCode::AccessDenied:
        return QStringLiteral("Audio output or Source access was denied. Check availability and retry.");
    case core::ErrorCode::UnsupportedAudioEncoding:
    case core::ErrorCode::UnsupportedAudioLayout:
    case core::ErrorCode::UnsupportedOperation:
        return QStringLiteral("The default output cannot play this Source format exactly.");
    case core::ErrorCode::InvalidAudioSample:
    case core::ErrorCode::MalformedAudioContainer:
    case core::ErrorCode::TruncatedAudioData:
        return QStringLiteral("Playback stopped because the Source audio is invalid or incomplete.");
    case core::ErrorCode::InvalidState:
        return QStringLiteral("Playback command is unavailable in the current state.");
    default:
        return QStringLiteral("Playback stopped. Check the audio output and retry.");
    }
}

}  // namespace

PlaybackTransportViewModel::PlaybackTransportViewModel(
    std::unique_ptr<core::IAudioPlaybackService> service,
    QObject* parent)
    : QObject(parent)
    , service_(std::move(service))
{
    refreshTimer_.setInterval(50);
    refreshTimer_.setTimerType(Qt::CoarseTimer);
    connect(&refreshTimer_, &QTimer::timeout, this, &PlaybackTransportViewModel::refresh);
    refreshTimer_.start();
    refresh();
}

bool PlaybackTransportViewModel::playback_available() const noexcept
{
    return playbackAvailable_;
}

QString PlaybackTransportViewModel::state_label() const
{
    if (!errorMessage_.isEmpty()) {
        return QStringLiteral("Unavailable");
    }
    switch (state_) {
    case core::PlaybackState::NO_SOURCE:
        return QStringLiteral("No Source");
    case core::PlaybackState::STOPPED:
        return QStringLiteral("Stopped");
    case core::PlaybackState::PLAYING:
        return QStringLiteral("Playing");
    case core::PlaybackState::PAUSED:
        return QStringLiteral("Paused");
    }
    return QStringLiteral("Unavailable");
}

bool PlaybackTransportViewModel::is_playing() const noexcept
{
    return state_ == core::PlaybackState::PLAYING;
}

bool PlaybackTransportViewModel::is_paused() const noexcept
{
    return state_ == core::PlaybackState::PAUSED;
}

bool PlaybackTransportViewModel::can_play() const noexcept
{
    return playbackAvailable_ && (!pairGate_||pairNavigation_)
        && (state_ == core::PlaybackState::STOPPED
            || state_ == core::PlaybackState::PAUSED);
}

bool PlaybackTransportViewModel::can_pause() const noexcept
{
    return playbackAvailable_ && (!pairGate_||pairNavigation_) && state_ == core::PlaybackState::PLAYING;
}

bool PlaybackTransportViewModel::can_stop() const noexcept
{
    return pairGate_ || (playbackAvailable_ && state_ != core::PlaybackState::NO_SOURCE);
}

qint64 PlaybackTransportViewModel::position_frames() const noexcept
{
    return positionFrames_;
}

qint64 PlaybackTransportViewModel::duration_frames() const noexcept
{
    return durationFrames_;
}

QString PlaybackTransportViewModel::position_label() const
{
    return format_frames(positionFrames_);
}

QString PlaybackTransportViewModel::duration_label() const
{
    return format_frames(durationFrames_);
}

QString PlaybackTransportViewModel::error_message() const
{
    return errorMessage_;
}

void PlaybackTransportViewModel::prepare_source(
    const core::ResourceReference& source,
    qint64 sampleRateHz)
{
    static_cast<void>(prepare_file(source, sampleRateHz));
}

void PlaybackTransportViewModel::set_pcm_prepare_handler(
    PcmPrepareHandler handler)
{
    pcmPrepareHandler_ = std::move(handler);
}

void PlaybackTransportViewModel::set_pcm_handoff_handler(
    PcmHandoffHandler handler)
{
    pcmHandoffHandler_ = std::move(handler);
}

core::Status PlaybackTransportViewModel::stop_and_clear()
{
    if(pairGate_)return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,"AH_PAIR_REQUIRES_EXACT_STOP"});
    // Source switches must not erase a successor after M17 ownership or
    // liveness has expired. Only an exact live gate can authorize clearing.
    if (terminalGate_ && (terminalLease_.expired()
        || !terminalGate_->source_display_snapshot())) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "Stale terminal playback cannot be cleared by a SOURCE command."});
    }
    if (!service_) {
        playbackAvailable_ = false;
        errorMessage_ = QStringLiteral("Playback service is unavailable.");
        emit playbackChanged();
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState, "Playback service is unavailable."});
    }

    auto current = service_->snapshot();
    if (current && current.value()->state != core::PlaybackState::NO_SOURCE) {
        const auto stopped = service_->stop();
        if (!stopped) {
            publish_failure(*stopped.error());
            return stopped;
        }
    }
    const auto cleared = service_->clear();
    if (!cleared) {
        publish_failure(*cleared.error());
        return cleared;
    }
    terminalLease_.reset();
    terminalGate_ = nullptr;
    linkedPcmDomain_.reset();
    sampleRateHz_ = 0;
    errorMessage_.clear();
    refresh();
    return core::Status::success();
}

core::Status PlaybackTransportViewModel::prepare_file(
    const core::ResourceReference& source,
    qint64 sampleRateHz)
{
    auto cleared = stop_and_clear();
    if (!cleared) {
        return cleared;
    }

    const auto prepared = service_->prepare(source);
    if (!prepared) {
        playbackAvailable_ = false;
        state_ = core::PlaybackState::NO_SOURCE;
        positionFrames_ = 0;
        durationFrames_ = 0;
        sampleRateHz_ = 0;
        publish_failure(*prepared.error());
        return prepared;
    }
    sampleRateHz_ = sampleRateHz;
    playbackAvailable_ = true;
    errorMessage_.clear();
    refresh();
    return core::Status::success();
}

core::Status PlaybackTransportViewModel::prepare_pcm(
    audio::AudioBufferView source,
    std::shared_ptr<const void> lifetime,
    std::optional<core::RealizationId> realizationId)
{
    if (!pcmPrepareHandler_) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "The Windows PCM audition seam is unavailable."});
    }
    auto cleared = stop_and_clear();
    if (!cleared) {
        return cleared;
    }
    auto prepared = pcmPrepareHandler_(
        source, std::move(lifetime), realizationId);
    if (!prepared) {
        publish_failure(*prepared.error());
        return prepared;
    }
    linkedPcmDomain_=source.timebase().frame_domain_id();
    sampleRateHz_ = source.format().sample_rate().value();
    errorMessage_.clear();
    refresh();
    return core::Status::success();
}

core::Status PlaybackTransportViewModel::handoff_pcm(
    audio::AudioBufferView source,
    std::shared_ptr<const void> lifetime,
    std::optional<core::RealizationId> realizationId)
{
    if (terminalGate_||pairGate_) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "SOURCE PCM handoff requires retiring the private session."});
    }
    if (!pcmHandoffHandler_) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "The Windows PCM handoff seam is unavailable."});
    }
    auto handedOff = pcmHandoffHandler_(
        source, std::move(lifetime), realizationId);
    if (!handedOff) {
        publish_failure(*handedOff.error());
        return handedOff;
    }
    linkedPcmDomain_=source.timebase().frame_domain_id();
    sampleRateHz_ = source.format().sample_rate().value();
    errorMessage_.clear();
    refresh();
    return core::Status::success();
}

void PlaybackTransportViewModel::set_source_derived_active(bool active) noexcept
{
    if(!pairGate_)sourceDerivedActive_ = active;
}

core::Status PlaybackTransportViewModel::bind_private_terminal_source_controls(
    TerminalSourceTransportPort& gate)
{
    if (!service_ || terminalGate_ || pairGate_ || !sourceDerivedActive_
        || !gate.has_session() || !gate.owns_playback(*service_)) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "No uniquely owned terminal OUTPUT_RATE session for SOURCE binding."});
    }
    auto display=gate.source_display_snapshot();
    auto rate=gate.source_rate();
    auto lease=gate.session_liveness();
    if (!display || !rate || lease.expired()) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "Invalid or stale terminal SOURCE mapping."});
    }
    terminalGate_=&gate;
    terminalLease_=std::move(lease);
    sampleRateHz_=rate.value()->value();
    errorMessage_.clear();
    refresh();
    return core::Status::success();
}

core::Status PlaybackTransportViewModel::detach_private_terminal_source_controls(
    const TerminalSourceTransportPort& expected)
{
    // Ordinary manual-source invalidations have no terminal to release.
    if (!terminalGate_) return core::Status::success();
    if (terminalGate_ != &expected || !terminalLease_.expired() || !service_) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "Terminal transport may detach only its expired exact owner."});
    }
    auto snap=service_->snapshot();
    if (!snap) return core::Status::failure(*snap.error());
    if (snap.value()->state!=core::PlaybackState::NO_SOURCE
        ||snap.value()->audibleRealization.realizationId) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "Terminal output must be retired before manual transport reuse."});
    }
    terminalGate_=nullptr;
    terminalLease_.reset();
    sampleRateHz_=0;
    errorMessage_.clear();
    refresh();
    return core::Status::success();
}

core::Status PlaybackTransportViewModel::bind_private_paired_controls(PairedAuditionTransportPort& gate)
{
    const auto fail=[] {return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,"AH_PAIR_TRANSPORT_BIND_REFUSED"});};
    if(QThread::currentThread()!=thread()||!service_||terminalGate_||pairGate_||
       pairCommandActive_||pairRefreshActive_||!gate.owns_playback(*service_))return fail();
    auto lease=gate.session_liveness();
    if(lease.expired())return fail();
    const auto rate=gate.source_rate();
    const auto snap=gate.installation_snapshot();
    const auto device=service_->snapshot();
    if(!rate||!snap||!device||snap.value()->state!=core::PlaybackState::STOPPED||
       !snap.value()->duration||!snap.value()->loop||
       snap.value()->audibleRealization.realizationId||
       snap.value()->audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
       *snap.value()!=*device.value())return fail();
    pairGate_=&gate;pairLease_=std::move(lease);
    sampleRateHz_=rate.value()->value();
    linkedPcmDomain_.reset();
    errorMessage_.clear();
    refresh();
    // Attachment itself is a presentation change, even if an unusual
    // service reports the same stopped labels as the preceding snapshot.
    emit playbackChanged();
    return core::Status::success();
}

core::Status PlaybackTransportViewModel::detach_private_paired_controls(const PairedAuditionTransportPort& expected)
{
    if(QThread::currentThread()!=thread()||pairRefreshActive_||pairGate_!=&expected||!service_||
       !expected.owns_playback(*service_))
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"AH_PAIR_TRANSPORT_DETACH_OWNER"});
    const auto sink=service_->snapshot();
    if(!sink||sink.value()->state!=core::PlaybackState::NO_SOURCE||
       sink.value()->audibleRealization.realizationId||
       sink.value()->audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE)
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"AH_PAIR_TRANSPORT_DEVICE_NOT_RETIRED"});
    pairGate_=nullptr;pairLease_.reset();pairDisplayLoop_.reset();pairNavigation_=false;pairSelector_.clear();
    sampleRateHz_=0;linkedPcmDomain_.reset();errorMessage_.clear();
    refresh();
    emit playbackChanged();
    return core::Status::success();
}

core::Status PlaybackTransportViewModel::paired_command(PairedAuditionTransportPort::Request request)
{
    using Action=PairedAuditionTransportPort::Action;
    if(QThread::currentThread()!=thread()||!pairGate_||pairLease_.expired()||
       pairCommandActive_||pairRefreshActive_||!service_||!pairGate_->owns_playback(*service_))
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"AH_PAIR_TRANSPORT_COMMAND_REFUSED"});
    // Navigation revalidation itself can revoke a port or emit Qt signals.
    // Guard before that callback; never issue a command to a successor.
    pairCommandActive_=true;
    struct Reset final {bool& flag;~Reset(){flag=false;}} reset{pairCommandActive_};
    auto* const expected=pairGate_;
    const auto lifetime=pairLease_;
    if((request.action!=Action::stop&&!expected->navigation_allowed())||
       lifetime.expired()||pairGate_!=expected||pairLease_.expired()||
       !service_||!expected->owns_playback(*service_))
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"AH_PAIR_TRANSPORT_COMMAND_STALE"});
    const auto result=expected->command(request);
    if(!result)publish_failure(*result.error());
    else if(!errorMessage_.isEmpty()){errorMessage_.clear();emit playbackChanged();}
    refresh();
    return result;
}

bool PlaybackTransportViewModel::paired_selector_command(const QString& owner,const QString& session,
    const QString& arm,std::optional<bool> automatic)
{
    if(QThread::currentThread()!=thread()||!pairGate_||pairLease_.expired()||
       pairCommandActive_||pairRefreshActive_||!service_||!pairGate_->owns_playback(*service_))return false;
    pairCommandActive_=true;
    struct Reset final {bool& flag;~Reset(){flag=false;}} reset{pairCommandActive_};
    auto* const expected=pairGate_;
    const auto lifetime=pairLease_;
    if(!expected->navigation_allowed()||lifetime.expired()||pairGate_!=expected||
       pairLease_.expired()||!service_||!expected->owns_playback(*service_))return false;
    const auto result=automatic?expected->request_automatic(owner,session,*automatic):
        expected->request_toggle(owner,session,arm);
    if(!result)publish_failure(*result.error());
    else if(!errorMessage_.isEmpty()){errorMessage_.clear();emit playbackChanged();}
    refresh();
    return bool(result);
}

bool PlaybackTransportViewModel::requestPairedAuditionToggle(const QString& owner,const QString& session,const QString& arm)
{
    return paired_selector_command(owner,session,arm,std::nullopt);
}

bool PlaybackTransportViewModel::requestPairedAuditionAutomatic(const QString& owner,const QString& session,bool automatic)
{
    return paired_selector_command(owner,session,QString{},automatic);
}

core::Status PlaybackTransportViewModel::set_paired_audition_loop(core::FrameRange loop)
{
    PairedAuditionTransportPort::Request request;
    request.action=PairedAuditionTransportPort::Action::set_loop;
    request.loop=loop;
    return paired_command(request);
}

core::Result<PlaybackTransportViewModel::SourceDisplaySnapshot>
PlaybackTransportViewModel::source_display_snapshot() const
{
    using S=SourceDisplaySnapshot;
    if (terminalGate_) {
        if (terminalLease_.expired())
            return core::Result<S>::failure(core::Error{
                core::ErrorCode::InvalidState,
                "Stale M17 SOURCE adapter: expired terminal lease."});
        auto mapped=terminalGate_->source_display_snapshot();
        if (!mapped) return core::Result<S>::failure(*mapped.error());
        return core::Result<S>::success(S{
            mapped.value()->state,mapped.value()->position,
            mapped.value()->duration,mapped.value()->loop});
    }
    auto raw=playback_snapshot();
    if (!raw) return core::Result<S>::failure(*raw.error());
    if (!raw.value()->duration)
        return core::Result<S>::failure(core::Error{
            core::ErrorCode::InvalidState,"No SOURCE duration available."});
    return core::Result<S>::success(S{
        raw.value()->state,raw.value()->position,*raw.value()->duration,
        raw.value()->loop});
}

core::Status PlaybackTransportViewModel::seek_target_frame(
    core::FrameIndex position)
{
    if (!service_ || terminalGate_ || pairGate_) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "Raw target seek forbidden during a private playback session."});
    }
    auto result = service_->seek(position);
    if (!result) {
        publish_failure(*result.error());
        return result;
    }
    errorMessage_.clear();
    refresh();
    return core::Status::success();
}

core::Status PlaybackTransportViewModel::seek_source_frame(
    core::FrameIndex position)
{
    if(pairGate_){
        PairedAuditionTransportPort::Request request;
        request.action=PairedAuditionTransportPort::Action::seek;
        request.frame=position;
        return paired_command(request);
    }
    if (terminalGate_) {
        if (!sourceDerivedActive_ || terminalLease_.expired())
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"Terminal SOURCE seek owner stale."});
        auto result=terminalGate_->seek_source(position);
        if (!result) publish_failure(*result.error());
        else { errorMessage_.clear(); refresh(); }
        return result;
    }
    if (!sourceDerivedActive_) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "Source waveform seek is unavailable during Reference audition."});
    }
    return seek_target_frame(position);
}

core::Status PlaybackTransportViewModel::set_loop_source_range(
    std::optional<core::FrameRange> loop)
{
    if(pairGate_)return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,"AH_PAIR_CANONICAL_LOOP_LOCKED"});
    if (terminalGate_) {
        if (!sourceDerivedActive_ || terminalLease_.expired())
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"Terminal SOURCE loop owner stale."});
        auto result=terminalGate_->set_source_loop(std::move(loop));
        if (!result) publish_failure(*result.error());
        else { errorMessage_.clear(); refresh(); }
        return result;
    }
    if (!sourceDerivedActive_) {
        return core::Status::success();
    }
    if (!service_) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "Playback service is unavailable."});
    }
    const auto result = service_->set_loop(std::move(loop));
    if (!result) {
        publish_failure(*result.error());
        refresh();
        return result;
    }
    errorMessage_.clear();
    refresh();
    return core::Status::success();
}

core::Status PlaybackTransportViewModel::set_loop_reference_range(
    std::optional<core::FrameRange> loop)
{
    // Owner predicates capture Qt source selector and monitor objects.
    // Never read those from a worker or issue a foreign-thread loop write.
    if(QThread::currentThread()!=thread())
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "REFERENCE_LOOP_REQUIRES_QT_OWNER_THREAD"});
    // No SOURCE loop may be redirected to an independent REFERENCE file.
    // In particular, a terminal M17 OUTPUT_RATE owner must not be touched.
    if(!service_ ||terminalGate_ ||pairGate_ ||sourceDerivedActive_
       ||(referenceAuditionChecker_ &&!referenceAuditionChecker_()))
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "REFERENCE_LOOP_REQUIRES_REFERENCE_DEVICE_OWNER"});
    const auto before=service_->snapshot();
    if(!before ||before.value()->state==core::PlaybackState::NO_SOURCE
       ||!before.value()->duration
       ||(loop &&(loop->begin().value()<0
           ||loop->end().value()>before.value()->duration->value())))
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "REFERENCE_LOOP_REQUIRES_READY_FILE_AND_VALID_TIMEBASE"});
    const auto result=service_->set_loop(std::move(loop));
    if(!result){publish_failure(*result.error());refresh();return result;}
    errorMessage_.clear();
    refresh();
    return core::Status::success();
}

core::Result<core::PlaybackSnapshot>
PlaybackTransportViewModel::playback_snapshot() const
{
    if(pairGate_){
        if(QThread::currentThread()!=thread()||pairLease_.expired()||
           !service_||!pairGate_->owns_playback(*service_))
            return core::Result<core::PlaybackSnapshot>::failure(core::Error{
                core::ErrorCode::InvalidState,"AH_PAIR_TRANSPORT_OWNER_STALE"});
        return pairGate_->snapshot();
    }
    if (!service_) {
        return core::Result<core::PlaybackSnapshot>::failure(core::Error{
            core::ErrorCode::InvalidState,
            "Playback service is unavailable."});
    }
    return service_->snapshot();
}

std::optional<std::uint32_t> PlaybackTransportViewModel::linked_activity_source_rate() const noexcept
{
    if(terminalGate_||pairGate_||!sourceDerivedActive_||
       linkedPcmDomain_!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       sampleRateHz_<=0||sampleRateHz_>192000)return {};
    return static_cast<std::uint32_t>(sampleRateHz_);
}

void PlaybackTransportViewModel::playOrResume()
{
    if(pairGate_){
        PairedAuditionTransportPort::Request request;
        request.action=PairedAuditionTransportPort::Action::play;
        const auto result=paired_command(request);
        if(!result)publish_failure(*result.error());
        return;
    }
    if (!service_) {
        return;
    }
    if (terminalGate_ && (terminalLease_.expired()
        || !terminalGate_->source_display_snapshot())) {
        publish_failure(core::Error{
            core::ErrorCode::InvalidState,"Expired terminal owner: Play refused."});
        refresh();
        return;
    }
    const auto result = service_->play();
    if (!result) {
        publish_failure(*result.error());
        return;
    }
    errorMessage_.clear();
    refresh();
}

void PlaybackTransportViewModel::pause()
{
    if(pairGate_){
        PairedAuditionTransportPort::Request request;
        request.action=PairedAuditionTransportPort::Action::pause;
        const auto result=paired_command(request);
        if(!result)publish_failure(*result.error());
        return;
    }
    if (!service_) {
        return;
    }
    if (terminalGate_ && (terminalLease_.expired()
        || !terminalGate_->source_display_snapshot())) {
        publish_failure(core::Error{
            core::ErrorCode::InvalidState,
            "Stale terminal session: Pause refused."});
        refresh();
        return;
    }
    const auto result = service_->pause();
    if (!result) {
        publish_failure(*result.error());
        return;
    }
    errorMessage_.clear();
    refresh();
}

void PlaybackTransportViewModel::stop()
{
    if(pairGate_){
        PairedAuditionTransportPort::Request request;
        request.action=PairedAuditionTransportPort::Action::stop;
        const auto result=paired_command(request);
        if(!result)publish_failure(*result.error());
        return;
    }
    if (!service_) {
        return;
    }
    if (terminalGate_ && (terminalLease_.expired()
        || !terminalGate_->source_display_snapshot())) {
        publish_failure(core::Error{
            core::ErrorCode::InvalidState,
            "Stale terminal session: Stop refused."});
        refresh();
        return;
    }
    const auto result = service_->stop();
    if (!result) {
        publish_failure(*result.error());
        return;
    }
    errorMessage_.clear();
    refresh();
}

void PlaybackTransportViewModel::refresh_paired()
{
    if(pairRefreshActive_)return;
    pairRefreshActive_=true;
    struct Reset final {bool& flag;~Reset(){flag=false;}} reset{pairRefreshActive_};
    using Presentation=PairedAuditionTransportPort::Presentation;
    const auto readback=(!pairGate_||pairLease_.expired()||!service_||
        !pairGate_->owns_playback(*service_))
        ? core::Result<Presentation>::failure(core::Error{
            core::ErrorCode::InvalidState,"AH_PAIR_TRANSPORT_OWNER_STALE"})
        : pairGate_->presentation_snapshot();
    const auto* snap=readback?&readback.value()->transport:nullptr;
    const bool live=snap&&snap->duration&&snap->loop&&snap->state!=core::PlaybackState::NO_SOURCE;
    const auto oldState=state_;
    const auto oldPosition=positionFrames_;
    const auto oldDuration=durationFrames_;
    const auto oldAvailable=playbackAvailable_;
    const auto oldLoop=pairDisplayLoop_;
    const auto oldNavigation=pairNavigation_;
    const auto oldSelector=pairSelector_;
    state_=live?snap->state:core::PlaybackState::NO_SOURCE;
    positionFrames_=live?snap->position.value():0;
    durationFrames_=live?snap->duration->value():0;
    playbackAvailable_=live;
    pairDisplayLoop_=live?snap->loop:std::nullopt;
    pairNavigation_=live&&readback.value()->navigationAllowed;
    pairSelector_=live?readback.value()->selector:QVariantMap{};
    if(lastLinkedClock_||lastLinkedRate_){
        lastLinkedClock_.reset();lastLinkedRate_.reset();
        emit linkedActivityClockChanged();
    }
    if(!readback)publish_failure(*readback.error());
    if(oldState!=state_||oldPosition!=positionFrames_||oldDuration!=durationFrames_||
       oldAvailable!=playbackAvailable_||oldLoop!=pairDisplayLoop_||oldNavigation!=pairNavigation_||oldSelector!=pairSelector_)
        emit playbackChanged();
}

void PlaybackTransportViewModel::refresh()
{
    if(pairGate_){refresh_paired();return;}
    if (!service_) {
        return;
    }
    auto snapshot = service_->snapshot();
    if (!snapshot) {
        if(lastLinkedClock_||lastLinkedRate_) {
            lastLinkedClock_.reset();lastLinkedRate_.reset();
            emit linkedActivityClockChanged();
        }
        publish_failure(*snapshot.error());
        return;
    }

    // Identity/seek/loop/handoff transitions may happen without a position
    // change. Notify Activity separately even when the transport labels match.
    const auto rate=linked_activity_source_rate();
    const bool linkedClockChanged=lastLinkedClock_!=*snapshot.value()||lastLinkedRate_!=rate;
    lastLinkedClock_=*snapshot.value();
    lastLinkedRate_=rate;
    if(linkedClockChanged)emit linkedActivityClockChanged();

    // Never present OUTPUT_RATE positions or duration as SOURCE frames.
    auto mapped=source_display_snapshot();
    const bool stale=terminalGate_ && !mapped;
    const auto newState=stale
        ? core::PlaybackState::NO_SOURCE : snapshot.value()->state;
    const auto newPosition=stale ? 0
        : (terminalGate_ ? mapped.value()->position.value()
                         : snapshot.value()->position.value());
    const auto newDuration=stale ? 0
        : (terminalGate_ ? mapped.value()->duration.value()
                         : (snapshot.value()->duration
                             ? snapshot.value()->duration->value() : 0));
    const bool newAvailable=!stale
        && newState != core::PlaybackState::NO_SOURCE;
    if (state_ == newState
        && positionFrames_ == newPosition
        && durationFrames_ == newDuration
        && playbackAvailable_ == newAvailable) {
        return;
    }
    state_ = newState;
    positionFrames_ = newPosition;
    durationFrames_ = newDuration;
    playbackAvailable_ = newAvailable;
    emit playbackChanged();
}

void PlaybackTransportViewModel::publish_failure(const core::Error& error)
{
    const auto message = user_message(error.code());
    if (errorMessage_ != message) {
        errorMessage_ = message;
        emit playbackChanged();
    }
}

QString PlaybackTransportViewModel::format_frames(qint64 frames) const
{
    if (sampleRateHz_ <= 0 || frames < 0) {
        return QStringLiteral("0:00.000");
    }
    qint64 seconds = frames / sampleRateHz_;
    const auto remainder = frames % sampleRateHz_;
    qint64 milliseconds = (remainder * 1000 + sampleRateHz_ / 2) / sampleRateHz_;
    if (milliseconds == 1000) {
        ++seconds;
        milliseconds = 0;
    }
    const auto minutes = seconds / 60;
    const auto trailingSeconds = seconds % 60;
    return QStringLiteral("%1:%2.%3")
        .arg(minutes)
        .arg(trailingSeconds, 2, 10, QLatin1Char('0'))
        .arg(milliseconds, 3, 10, QLatin1Char('0'));
}

}  // namespace rgsml::app
