#pragma once

#include <rgsml/audio/audio_buffer_view.hpp>
#include <rgsml/core/audio_playback_service.hpp>
#include <rgsml/core/resource_reference.hpp>
#include "terminal_source_transport_port.hpp"
#include "paired_audition_transport_port.hpp"

#include <QObject>
#include <QString>
#include <QTimer>

#include <memory>
#include <functional>
#include <optional>
#include <utility>

namespace rgsml::app {
namespace internal { class RpDcReviewCoordinator; template<class Service> class RpDehumFiniteTransport; class RpPrivateWindowsReviewPreflight; class RpDehumReviewDecision; }

class PlaybackTransportViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool playbackAvailable READ playback_available NOTIFY playbackChanged)
    Q_PROPERTY(bool pairedAuditionActive READ paired_audition_active NOTIFY playbackChanged)
    Q_PROPERTY(QVariantMap pairedAuditionSelector READ paired_audition_selector NOTIFY playbackChanged)
    Q_PROPERTY(QString stateLabel READ state_label NOTIFY playbackChanged)
    Q_PROPERTY(bool isPlaying READ is_playing NOTIFY playbackChanged)
    Q_PROPERTY(bool isPaused READ is_paused NOTIFY playbackChanged)
    Q_PROPERTY(bool canPlay READ can_play NOTIFY playbackChanged)
    Q_PROPERTY(bool canPause READ can_pause NOTIFY playbackChanged)
    Q_PROPERTY(bool canStop READ can_stop NOTIFY playbackChanged)
    Q_PROPERTY(qint64 positionFrames READ position_frames NOTIFY playbackChanged)
    Q_PROPERTY(qint64 durationFrames READ duration_frames NOTIFY playbackChanged)
    Q_PROPERTY(QString positionLabel READ position_label NOTIFY playbackChanged)
    Q_PROPERTY(QString durationLabel READ duration_label NOTIFY playbackChanged)
    Q_PROPERTY(QString errorMessage READ error_message NOTIFY playbackChanged)

public:
    using PcmPrepareHandler = std::function<core::Status(
        audio::AudioBufferView,
        std::shared_ptr<const void>,
        std::optional<core::RealizationId>)>;
    using PcmHandoffHandler = std::function<core::Status(
        audio::AudioBufferView,
        std::shared_ptr<const void>,
        std::optional<core::RealizationId>)>;

    explicit PlaybackTransportViewModel(
        std::unique_ptr<core::IAudioPlaybackService> service,
        QObject* parent = nullptr);

    [[nodiscard]] bool playback_available() const noexcept;
    [[nodiscard]] QString state_label() const;
    [[nodiscard]] bool is_playing() const noexcept;
    [[nodiscard]] bool is_paused() const noexcept;
    [[nodiscard]] bool can_play() const noexcept;
    [[nodiscard]] bool can_pause() const noexcept;
    [[nodiscard]] bool can_stop() const noexcept;
    [[nodiscard]] qint64 position_frames() const noexcept;
    [[nodiscard]] qint64 duration_frames() const noexcept;
    [[nodiscard]] QString position_label() const;
    [[nodiscard]] QString duration_label() const;
    [[nodiscard]] QString error_message() const;

    void prepare_source(
        const core::ResourceReference& source,
        qint64 sampleRateHz);
    void set_pcm_prepare_handler(PcmPrepareHandler handler);
    void set_pcm_handoff_handler(PcmHandoffHandler handler);
    [[nodiscard]] core::Status prepare_file(
        const core::ResourceReference& source,
        qint64 sampleRateHz);
    [[nodiscard]] core::Status prepare_pcm(
        audio::AudioBufferView source,
        std::shared_ptr<const void> lifetime = nullptr,
        std::optional<core::RealizationId> realizationId = std::nullopt);
    [[nodiscard]] core::Status handoff_pcm(
        audio::AudioBufferView source,
        std::shared_ptr<const void> lifetime = nullptr,
        std::optional<core::RealizationId> realizationId = std::nullopt);
    [[nodiscard]] core::Status stop_and_clear();
    [[nodiscard]] core::Status seek_target_frame(core::FrameIndex position);
    void set_source_derived_active(bool active) noexcept;
    // Private M17 exact-output source-control binding; no product UI activation.
    [[nodiscard]] core::Status bind_private_terminal_source_controls(
        TerminalSourceTransportPort& gate);
    // Remove an EXPIRED gate only when the old terminal sink is already
    // NO_SOURCE. An alien audible successor must never be silently converted
    // into a manual SOURCE session, or cleared by a later handoff.
    [[nodiscard]] core::Status detach_private_terminal_source_controls(
        const TerminalSourceTransportPort& expected);
    // Private paired route: mutually exclusive with M17 and ordinary
    // PCM; exact owner may detach only after confirmed sink retirement.
    [[nodiscard]] core::Status bind_private_paired_controls(PairedAuditionTransportPort& gate);
    [[nodiscard]] core::Status detach_private_paired_controls(const PairedAuditionTransportPort& expected);
    [[nodiscard]] bool paired_audition_active()const noexcept{return pairGate_!=nullptr;}
    [[nodiscard]] QVariantMap paired_audition_selector()const{return pairSelector_;}
    [[nodiscard]] std::optional<core::FrameRange> paired_audition_loop()const noexcept{return pairDisplayLoop_;}
    [[nodiscard]] bool paired_navigation_available()const noexcept{return pairNavigation_;}
    [[nodiscard]] core::Status set_paired_audition_loop(core::FrameRange loop);
    using SourceDisplaySnapshot = TerminalSourceTransportPort::DisplaySnapshot;
    // UI-only: NOT an M16 sink-consumption or RealizationId certificate.
    [[nodiscard]] core::Result<SourceDisplaySnapshot>
    source_display_snapshot() const;
    [[nodiscard]] core::Status seek_source_frame(core::FrameIndex position);
    [[nodiscard]] core::Status set_loop_source_range(
        std::optional<core::FrameRange> loop);
    // REFERENCE loop belongs to the current GOLD device file only; it
    // never changes Source Region, M16 measurements or M18 identity.
    [[nodiscard]] core::Status set_loop_reference_range(
        std::optional<core::FrameRange> loop);
    // An anonymous M17 monitor is not a REFERENCE owner even when the
    // generic SOURCE/DEVICE Boolean happens to be false.
    void set_reference_audition_checker(std::function<bool()> checker)
    {referenceAuditionChecker_=std::move(checker);}
    [[nodiscard]] core::Result<core::PlaybackSnapshot> playback_snapshot() const;
    // Only an actual ordinary PCM transport can supply the SOURCE clock.
    [[nodiscard]] std::optional<std::uint32_t> linked_activity_source_rate() const noexcept;

    Q_INVOKABLE bool requestPairedAuditionToggle(const QString& owner,const QString& session,const QString& arm);
    Q_INVOKABLE bool requestPairedAuditionAutomatic(const QString& owner,const QString& session,bool automatic);
    Q_INVOKABLE void playOrResume();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();

signals:
    void playbackChanged();
    void linkedActivityClockChanged();

private:
    friend class internal::RpDcReviewCoordinator;
    template<class Service> friend class internal::RpDehumFiniteTransport;
    friend class internal::RpPrivateWindowsReviewPreflight;
    friend class internal::RpDehumReviewDecision;
    void refresh();
    void refresh_paired();
    [[nodiscard]] core::Status paired_command(PairedAuditionTransportPort::Request request);
    [[nodiscard]] bool paired_selector_command(const QString& owner,const QString& session,const QString& arm,std::optional<bool> automatic);
    void publish_failure(const core::Error& error);
    [[nodiscard]] QString format_frames(qint64 frames) const;

    std::unique_ptr<core::IAudioPlaybackService> service_;
    PcmPrepareHandler pcmPrepareHandler_;
    PcmHandoffHandler pcmHandoffHandler_;
    std::function<bool()> referenceAuditionChecker_;
    bool sourceDerivedActive_{true};
    TerminalSourceTransportPort* terminalGate_{nullptr};
    std::weak_ptr<const void> terminalLease_;
    PairedAuditionTransportPort* pairGate_{nullptr};
    std::weak_ptr<const void> pairLease_;
    // Private upstream liveness bridge, not a GUI paired port. Only the
    // stopped-owner adapter binds it to the exact downstream exclusion.
    std::weak_ptr<const void> downstreamStoppedExclusion_;
    std::uint64_t downstreamStoppedToken_{0};
    std::function<bool()> downstreamStoppedReadback_;
    std::optional<core::FrameRange> pairDisplayLoop_;
    QVariantMap pairSelector_;
    bool pairNavigation_{false};
    bool pairCommandActive_{false};
    bool pairRefreshActive_{false};
    QTimer refreshTimer_;
    core::PlaybackState state_{core::PlaybackState::NO_SOURCE};
    qint64 positionFrames_{0};
    qint64 durationFrames_{0};
    qint64 sampleRateHz_{0};
    std::optional<audio::FrameDomainId> linkedPcmDomain_;
    std::optional<core::PlaybackSnapshot> lastLinkedClock_;
    std::optional<std::uint32_t> lastLinkedRate_;
    bool playbackAvailable_{false};
    QString errorMessage_;
};

}  // namespace rgsml::app
