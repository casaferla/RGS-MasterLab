#include "source_selection_view_model.hpp"
#include "playback_transport_view_model.hpp"

#include <rgsml/platform/windows/windows_resource_reader.hpp>

#include <QFileInfo>
#include <QThread>

#include <cstdint>
#include <string>
#include <utility>

namespace rgsml::app {
namespace {

// M18 opt-in owner-thread scope. One SOURCE adoption includes the
// committed-handler cascade, playback rebinding and synchronous Qt signals.
struct M18ScopedSourcePublication final {
    explicit M18ScopedSourcePublication(bool* flag) noexcept
        :flag_(flag) {if(flag_)*flag_=true;}
    M18ScopedSourcePublication(const M18ScopedSourcePublication&)=delete;
    M18ScopedSourcePublication&
    operator=(const M18ScopedSourcePublication&)=delete;
    ~M18ScopedSourcePublication(){if(flag_)*flag_=false;}
private:
    bool* flag_;
};

[[nodiscard]] QString container_label_for(audio::WavContainerKind kind)
{
    switch (kind) {
    case audio::WavContainerKind::RIFF:
        return QStringLiteral("RIFF/WAVE");
    case audio::WavContainerKind::RF64:
        return QStringLiteral("RF64/WAVE");
    }
    return QStringLiteral("N/A");
}

[[nodiscard]] QString sample_format_label_for(audio::WavSampleFormat format)
{
    switch (format) {
    case audio::WavSampleFormat::PCM_S16:
        return QStringLiteral("PCM 16-bit");
    case audio::WavSampleFormat::PCM_S24:
        return QStringLiteral("PCM 24-bit");
    case audio::WavSampleFormat::PCM_S32:
        return QStringLiteral("PCM 32-bit");
    case audio::WavSampleFormat::IEEE_F32:
        return QStringLiteral("IEEE float 32-bit");
    case audio::WavSampleFormat::IEEE_F64:
        return QStringLiteral("IEEE float 64-bit");
    }
    return QStringLiteral("N/A");
}

[[nodiscard]] QString channel_layout_label_for(audio::ChannelLayout layout)
{
    switch (layout) {
    case audio::ChannelLayout::MONO_C:
        return QStringLiteral("Mono (C)");
    case audio::ChannelLayout::STEREO_LR:
        return QStringLiteral("Stereo (L/R)");
    }
    return QStringLiteral("N/A");
}

[[nodiscard]] QString format_duration(std::int64_t frames, std::int64_t rate)
{
    if (frames < 0 || rate <= 0) {
        return QStringLiteral("N/A");
    }

    qint64 seconds = frames / rate;
    const qint64 remainder = frames % rate;
    qint64 milliseconds = (remainder * 1000 + rate / 2) / rate;
    if (milliseconds == 1000) {
        ++seconds;
        milliseconds = 0;
    }

    const qint64 hours = seconds / 3600;
    const qint64 minutes = (seconds / 60) % 60;
    const qint64 trailingSeconds = seconds % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3.%4")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(trailingSeconds, 2, 10, QLatin1Char('0'))
            .arg(milliseconds, 3, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2.%3")
        .arg(minutes)
        .arg(trailingSeconds, 2, 10, QLatin1Char('0'))
        .arg(milliseconds, 3, 10, QLatin1Char('0'));
}

[[nodiscard]] QString user_message(core::ErrorCode code)
{
    switch (code) {
    case core::ErrorCode::ResourceNotFound:
        return QStringLiteral("Source file not found. Choose an existing WAV file.");
    case core::ErrorCode::AccessDenied:
        return QStringLiteral("Source cannot be read. Check file access and try again.");
    case core::ErrorCode::UnsupportedAudioEncoding:
    case core::ErrorCode::UnsupportedAudioLayout:
        return QStringLiteral("Unsupported WAV format. Choose PCM or IEEE mono/stereo WAV.");
    case core::ErrorCode::MalformedAudioContainer:
    case core::ErrorCode::TruncatedAudioData:
        return QStringLiteral("Invalid or incomplete WAV file. Choose another Source.");
    case core::ErrorCode::InvalidArgument:
        return QStringLiteral("Choose one local WAV file.");
    default:
        return QStringLiteral("Source could not be opened. Choose another WAV file.");
    }
}

[[nodiscard]] QString user_message(const core::Error& error)
{
    if(error.message()=="RP_RAW_SOURCE_PREFLIGHT_REFUSED")
        return QStringLiteral("RAW memory check refused. Stop playback, free memory and retry the Source.");
    if(error.message()=="RP_RAW_ALLOCATION_LEASE_REFUSED")
        return QStringLiteral("RAW/PREPARED memory reservation refused during preparation. Free memory and reopen the Source.");
    return user_message(error.code());
}

}  // namespace

SourceSelectionViewModel::SourceSelectionViewModel(QObject* parent)
    : QObject(parent)
{
}

bool SourceSelectionViewModel::has_source() const noexcept
{
    return source_.has_value();
}

QString SourceSelectionViewModel::source_state() const
{
    if (!errorMessage_.isEmpty()) {
        return QStringLiteral("SOURCE_ERROR");
    }
    return source_ ? QStringLiteral("SOURCE_READY") : QStringLiteral("NO_SOURCE");
}

QString SourceSelectionViewModel::display_name() const
{
    return displayName_;
}

QString SourceSelectionViewModel::container_label() const
{
    return containerLabel_;
}

QString SourceSelectionViewModel::sample_format_label() const
{
    return sampleFormatLabel_;
}

qint64 SourceSelectionViewModel::sample_rate_hz() const noexcept
{
    return sampleRateHz_;
}

QString SourceSelectionViewModel::channel_layout_label() const
{
    return channelLayoutLabel_;
}

int SourceSelectionViewModel::channel_count() const noexcept
{
    return channelCount_;
}

qint64 SourceSelectionViewModel::frame_count() const noexcept
{
    return frameCount_;
}

QString SourceSelectionViewModel::duration_label() const
{
    return durationLabel_;
}

bool SourceSelectionViewModel::read_only() const noexcept
{
    return source_.has_value();
}

QString SourceSelectionViewModel::error_message() const
{
    return errorMessage_;
}

const audio::SourceResource* SourceSelectionViewModel::source_resource() const noexcept
{
    return source_ ? &*source_ : nullptr;
}

void SourceSelectionViewModel::set_playback_transport(
    PlaybackTransportViewModel* playback) noexcept
{
    // The callback publisher must not retarget its transport while
    // the preceding SOURCE's entire M18 epoch remains in publication.
    if((m18SourceMutationAdmission_||m18SourceBatchBegin_||m18SourceCandidatePreflight_)
       &&(m18SourcePublishing_||m18SourceAdmitting_
          ||QThread::currentThread()!=thread()))return;
    playbackTransport_ = playback;
}

void SourceSelectionViewModel::set_source_committed_handler(
    SourceCommittedHandler handler)
{
    // Mutating a std::function while it is being invoked would also
    // destroy the active callback closure. Keep the Product handler
    // constant from admission through all synchronous Qt observers.
    if((m18SourceMutationAdmission_||m18SourceBatchBegin_||m18SourceCandidatePreflight_)
       &&(m18SourcePublishing_||m18SourceAdmitting_
          ||QThread::currentThread()!=thread()))return;
    sourceCommittedHandler_ = std::move(handler);
}

void SourceSelectionViewModel::
set_private_m18_checked_source_committed_handler(
    M18CheckedSourceCommittedHandler handler)
{
    // The private M18 dispatcher is QObject-owned even while inert.
    // Check affinity FIRST; a worker must not race its guard flags or
    // destroy the std::function during a Product callback.
    if(QThread::currentThread()!=thread())return;
    if(m18SourcePublishing_||m18SourceAdmitting_)return;
    m18CheckedSourceCommittedHandler_=std::move(handler);
}

core::Status SourceSelectionViewModel::admit_m18_source_mutation(
    const char* operation) const
{
    if(!m18SourceMutationAdmission_)return core::Status::success();
    if(QThread::currentThread()!=thread())
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_SOURCE_ADOPTION_REQUIRES_QT_OWNER_THREAD"});
    if(m18SourceAdmitting_||m18SourcePublishing_)
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_SOURCE_ADOPTION_REENTRANT_EPOCH_DENIED"});
    m18SourceAdmitting_=true;
    struct AdmissionUnwind final {
        bool* active;
        ~AdmissionUnwind(){*active=false;}
    } unwind{&m18SourceAdmitting_};
    try{return m18SourceMutationAdmission_(operation);}
    catch(...){return core::Status::failure(core::Error{
        core::ErrorCode::InvalidState,
        "M18_SOURCE_ADOPTION_ADMISSION_THROWN"});}
}

void SourceSelectionViewModel::selectSource(const QUrl& selectedFile)
{
    // M18 opt-in gate: never let a foreign worker enter Qt path parsing
    // or publish an error before the real SOURCE admission is checked.
    // Legacy M17 behavior remains unchanged when no guard is installed.
    if((m18SourceMutationAdmission_||m18SourceBatchBegin_||m18SourceCandidatePreflight_)
       &&QThread::currentThread()!=thread())return;
    // Never start a second QFile/Qt notification path from an admission
    // callback or from the outer SOURCE commit's changed() listener.
    if((m18SourceMutationAdmission_||m18SourceBatchBegin_||m18SourceCandidatePreflight_)
       &&(m18SourceAdmitting_||m18SourcePublishing_))return;
    if (!selectedFile.isValid() || !selectedFile.isLocalFile()) {
        publish_error(QStringLiteral("Choose one local WAV file."));
        return;
    }

    const auto localPath = selectedFile.toLocalFile();
    const auto displayName = QFileInfo{localPath}.fileName();
    const auto pathUtf8 = localPath.toUtf8();
    const auto displayNameUtf8 = displayName.toUtf8();

    auto reference = platform::windows::WindowsResourceReader::make_read_reference(
        std::string_view{pathUtf8.constData(), static_cast<std::size_t>(pathUtf8.size())},
        std::string_view{
            displayNameUtf8.constData(),
            static_cast<std::size_t>(displayNameUtf8.size()),
        });
    if (!reference) {
        publish_error(*reference.error());
        return;
    }

    auto reader = platform::windows::WindowsResourceReader::open_read_only(
        std::move(*reference.value()));
    if (!reader) {
        publish_error(*reader.error());
        return;
    }

    auto candidate = audio::SourceResource::probe(std::move(*reader.value()));
    if (!candidate) {
        publish_error(*candidate.error());
        return;
    }

    auto accepted=adopt_probed_source(std::move(*candidate.value()));
    if(!accepted)publish_error(*accepted.error());
}

core::Status SourceSelectionViewModel::adopt_probed_source(
    audio::SourceResource candidate)
{
    // The direct Project-open path must not bypass owner-thread or
    // publication-level exclusion provided to the native SOURCE picker.
    const bool guarded=static_cast<bool>(
        m18SourceMutationAdmission_||m18SourceBatchBegin_||m18SourceCandidatePreflight_);
    if(guarded &&QThread::currentThread()!=thread())
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_SOURCE_ADOPTION_REQUIRES_QT_OWNER_THREAD"});
    if(m18SourceMutationAdmission_&&m18SourceBatchBegin_)
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_SOURCE_TWO_ADMISSION_MODES_AMBIGUOUS"});
    if(guarded&&(m18SourceAdmitting_||m18SourcePublishing_))
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_SOURCE_ADOPTION_REENTRANT_EPOCH_DENIED"});
    if(m18SourceBatchBegin_&&!m18CheckedSourceCommittedHandler_)
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_SOURCE_BATCH_REQUIRES_STATUS_PRODUCT_DISPATCHER"});
    if(m18SourceCandidatePreflight_) {
        if(!m18SourceBatchBegin_||!m18CheckedSourceCommittedHandler_)
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "RP_SOURCE_PREFLIGHT_REQUIRES_CHECKED_M18_BATCH"});
        // Preflight is not a batch token. Keep the prior selection intact
        // on refusal and prevent callbacks from replacing their own gate.
        M18ScopedSourcePublication checking{&m18SourceAdmitting_};
        try {
            M18ScopedSourcePublication callback{&rpCandidatePreflightActive_};
            const auto admitted=m18SourceCandidatePreflight_(candidate);
            if(!admitted)return admitted;
        }catch(...){return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,"RP_SOURCE_CANDIDATE_PREFLIGHT_THROWN"});}
    }
    std::shared_ptr<const void> heldSourceBatch;
    if(m18SourceBatchBegin_) {
        // Also guard the *begin callback*, before the exclusive physical
        // lease exists. Otherwise an injected Qt listener could recurse
        // into another selection or erase the batch while it executes.
        M18ScopedSourcePublication admitting{&m18SourceAdmitting_};
        (void)admitting;
        try {
            auto accepted=m18SourceBatchBegin_();
            if(!accepted)return core::Status::failure(*accepted.error());
            if(!*accepted.value())
                return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_SOURCE_BATCH_MISSING_EXCLUSIVE_LEASE"});
            heldSourceBatch=std::move(*accepted.value());
        }catch(...) {
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_SOURCE_BATCH_BEGIN_THROWN"});
        }
    } else {
        const auto gate=admit_m18_source_mutation("source_adopt_probed");
        if(!gate)return gate;
    }
    // Both full batch and legacy opt-in status gate hold publication
    // until all nested application callbacks and Qt observers return.
    M18ScopedSourcePublication publication{
        guarded?&m18SourcePublishing_:nullptr};
    (void)publication;
    (void)heldSourceBatch;
    const auto& info = candidate.wav_info();
    const auto sampleRate = info.audio_format().sample_rate().value();
    const auto frames = info.frame_count().value();

    displayName_ = QString::fromUtf8(
        candidate.reference().display_name().data(),
        static_cast<qsizetype>(candidate.reference().display_name().size()));
    containerLabel_ = container_label_for(info.container_kind());
    sampleFormatLabel_ = sample_format_label_for(info.encoded_sample_format());
    sampleRateHz_ = sampleRate;
    channelLayoutLabel_ = channel_layout_label_for(info.audio_format().channel_layout());
    channelCount_ = static_cast<int>(info.audio_format().channel_count());
    frameCount_ = frames;
    durationLabel_ = format_duration(frames, sampleRate);
    source_ = std::move(candidate);

    if(m18SourceBatchBegin_) {
        // The same Product lease remains alive during the entire checked
        // controller cascade. An error withdraws the selected SOURCE
        // instead of publishing a falsely READY/verified stage.
        core::Status dispatched=core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,
            "M18_SOURCE_PRODUCT_DISPATCHER_THROWN"});
        try {
            M18ScopedSourcePublication callback{&rpCheckedDispatchActive_};
            dispatched=m18CheckedSourceCommittedHandler_(
                source_->reference());
        }catch(...) {}
        if(!dispatched) {
            fail_closed_checked_source_commit(*dispatched.error());
            return dispatched;
        }
    } else if(sourceCommittedHandler_) {
        sourceCommittedHandler_(source_->reference());
    }

    if (playbackTransport_ != nullptr) {
        playbackTransport_->prepare_source(source_->reference(), sampleRate);
    }

    const bool hadError = !errorMessage_.isEmpty();
    errorMessage_.clear();
    emit sourceChanged();
    emit sourceStateChanged();
    if (hadError) {
        emit errorChanged();
    }
    return core::Status::success();
}

void SourceSelectionViewModel::cancelSourceSelection() noexcept
{
    // A native picker cancellation is intentionally a complete no-op.
}

void SourceSelectionViewModel::fail_closed_checked_source_commit(
    const core::Error& error)
{
    // A downstream Product rejection can occur after the probed SOURCE
    // has been accepted into this VM but before any READY Qt publication.
    // The prior M17 audio and Product revisions must not be presented as
    // still-current. The outer physical M18 epoch has already withdrawn
    // verified-M17 export consent; never restore it on an error.
    if(playbackTransport_!=nullptr)
        static_cast<void>(playbackTransport_->stop_and_clear());
    source_.reset();
    displayName_.clear();
    containerLabel_.clear();
    sampleFormatLabel_.clear();
    sampleRateHz_=0;
    channelLayoutLabel_.clear();
    channelCount_=0;
    frameCount_=0;
    durationLabel_.clear();
    const auto message=user_message(error);
    const bool hadDifferentError=errorMessage_!=message;
    errorMessage_=message;
    emit sourceChanged();
    emit sourceStateChanged();
    if(hadDifferentError)emit errorChanged();
}

void SourceSelectionViewModel::publish_error(const QString& message)
{
    if (errorMessage_ == message) {
        return;
    }
    errorMessage_ = message;
    emit errorChanged();
    emit sourceStateChanged();
}

void SourceSelectionViewModel::publish_error(const core::Error& error)
{
    publish_error(user_message(error));
}

}  // namespace rgsml::app
