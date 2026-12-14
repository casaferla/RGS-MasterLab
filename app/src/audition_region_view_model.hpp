#pragma once

#include <rgsml/core/frame_time.hpp>
#include <rgsml/core/result.hpp>

#include <QObject>
#include <QThread>
#include <QString>

#include <optional>
#include <functional>
#include <utility>

namespace rgsml::app {

class PlaybackTransportViewModel;
class ProjectSessionViewModel;

class AuditionRegionViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool hasRegion READ display_has_region NOTIFY presentationChanged)
    Q_PROPERTY(bool loopEnabled READ display_loop_enabled NOTIFY presentationChanged)
    Q_PROPERTY(bool controlsEnabled READ controls_enabled NOTIFY presentationChanged)
    Q_PROPERTY(bool canLoop READ can_loop NOTIFY presentationChanged)
    Q_PROPERTY(QString startHours READ start_hours NOTIFY presentationChanged)
    Q_PROPERTY(QString startMinutes READ start_minutes NOTIFY presentationChanged)
    Q_PROPERTY(QString startSeconds READ start_seconds NOTIFY presentationChanged)
    Q_PROPERTY(QString startFraction READ start_fraction NOTIFY presentationChanged)
    Q_PROPERTY(QString endHours READ end_hours NOTIFY presentationChanged)
    Q_PROPERTY(QString endMinutes READ end_minutes NOTIFY presentationChanged)
    Q_PROPERTY(QString endSeconds READ end_seconds NOTIFY presentationChanged)
    Q_PROPERTY(QString endFraction READ end_fraction NOTIFY presentationChanged)
    Q_PROPERTY(QString durationText READ duration_text NOTIFY presentationChanged)
    Q_PROPERTY(QString startFrameText READ start_frame_text NOTIFY presentationChanged)
    Q_PROPERTY(QString endFrameText READ end_frame_text NOTIFY presentationChanged)
    Q_PROPERTY(QString errorMessage READ error_message NOTIFY presentationChanged)

public:
    explicit AuditionRegionViewModel(
        PlaybackTransportViewModel* playback,
        QObject* parent = nullptr,
        bool referenceMode = false);

    [[nodiscard]] bool has_region() const noexcept;
    // Canonical getters stay unchanged for ProjectSession and DSP.
    // QML sees the temporary paired loop only while its port is bound.
    [[nodiscard]] bool paired_presentation()const noexcept;
    [[nodiscard]] std::optional<core::FrameRange> display_region()const noexcept;
    [[nodiscard]] bool display_has_region()const noexcept;
    [[nodiscard]] bool display_loop_enabled()const noexcept;
    [[nodiscard]] std::optional<core::FrameRange> region() const noexcept;
    [[nodiscard]] bool loop_enabled() const noexcept;
    [[nodiscard]] bool controls_enabled() const noexcept;
    [[nodiscard]] bool can_loop() const noexcept;
    [[nodiscard]] QString start_hours() const;
    [[nodiscard]] QString start_minutes() const;
    [[nodiscard]] QString start_seconds() const;
    [[nodiscard]] QString start_fraction() const;
    [[nodiscard]] QString end_hours() const;
    [[nodiscard]] QString end_minutes() const;
    [[nodiscard]] QString end_seconds() const;
    [[nodiscard]] QString end_fraction() const;
    [[nodiscard]] QString duration_text() const;
    [[nodiscard]] QString start_frame_text() const;
    [[nodiscard]] QString end_frame_text() const;
    [[nodiscard]] QString error_message() const;

    // M18 PREPRODUCTION: SOURCE and Project changes must own one
    // Product epoch across all Region/Loop mutations. Do not install
    // this callback until the common cross-controller authority is wired.
    using M18RegionMutationAdmission=std::function<core::Status(const char*)>;
    void set_private_m18_region_mutation_admission(
        M18RegionMutationAdmission gate)
    {
        // The current callback and synchronous Qt publication own this
        // Region/Loop epoch. Worker or listener disarm is refused.
        if(QThread::currentThread()!=thread())return;
        if(m18RegionAdmitting_||m18RegionOperationActive_)return;
        m18RegionMutationAdmission_=std::move(gate);
    }
    [[nodiscard]] bool m18_region_admission_installed() const noexcept
    {return static_cast<bool>(m18RegionMutationAdmission_);}
    [[nodiscard]] core::Status set_region(core::FrameRange candidate);
    [[nodiscard]] core::Status set_start(core::FrameIndex start);
    [[nodiscard]] core::Status set_end_exclusive(core::FrameIndex end);
    [[nodiscard]] core::Status clear_region();
    [[nodiscard]] core::Status set_loop_enabled(bool enabled);
    [[nodiscard]] core::Status seek(core::FrameIndex position);

    void source_committed(core::FrameCount frameCount, core::SampleRate sampleRate);
    void set_waveform_ready(bool ready);
    // Called only for the independent REFERENCE object upon Clear.
    void clear_independent_reference();
    void synchronize_playback();

    Q_INVOKABLE void commitStartSegments(
        const QString& hours,
        const QString& minutes,
        const QString& seconds,
        const QString& fraction);
    Q_INVOKABLE void commitEndSegments(
        const QString& hours,
        const QString& minutes,
        const QString& seconds,
        const QString& fraction);
    Q_INVOKABLE void requestLoopEnabled(bool enabled);
    Q_INVOKABLE void requestClearRegion();
    Q_INVOKABLE void nudgeStartBackward();
    Q_INVOKABLE void nudgeStartForward();
    Q_INVOKABLE void nudgeEndBackward();
    Q_INVOKABLE void nudgeEndForward();
    Q_INVOKABLE void clearError();

signals:
    void changed(); // canonical region / project observers
    void presentationChanged();

private:
    friend class ProjectSessionViewModel;
    // Project Open owns the exclusive Source/Reference mutation transaction.
    // Restore only the saved preference; never start playback. SOURCE can
    // install the loop on its STOPPED owner; REFERENCE is rearmed by the
    // existing selector only when that audio owner is selected.
    [[nodiscard]] core::Status restore_project_loop_preference(bool enabled);
    struct TimeSegments final {
        QString hours;
        QString minutes;
        QString seconds;
        QString fraction;
    };

    [[nodiscard]] core::Status admit_m18_region_mutation(
        const char* operation) const;
    [[nodiscard]] bool m18_foreign_owner_thread() const noexcept;
    [[nodiscard]] core::Status validate(core::FrameRange candidate) const;
    [[nodiscard]] core::Status reposition_if_outside(
        core::FrameRange activeLoop,
        core::FrameIndex positionBeforeLoopUpdate);
    [[nodiscard]] core::Result<core::FrameIndex> parse_segmented_time(
        const QString& hours,
        const QString& minutes,
        const QString& seconds,
        const QString& fraction) const;
    [[nodiscard]] std::optional<TimeSegments> format_segments(
        std::int64_t frame) const;
    [[nodiscard]] QString format_frame(std::int64_t frame) const;
    void publish_region(std::optional<core::FrameRange> region);
    void publish_error(const core::Error& error, bool partial = false);
    void publish_error(QString message);

    PlaybackTransportViewModel* playback_{nullptr};
    // Separate non-DSP timeline. Never registers the SOURCE/M18 region admission.
    bool referenceMode_{false};
    M18RegionMutationAdmission m18RegionMutationAdmission_;
    mutable bool m18RegionAdmitting_{false};
    // Scoped across playback I/O and synchronous changed() notifications.
    // A callback may not recursively commit a second Region/Loop edit
    // while the first Product-authorized edit is still publishing.
    bool m18RegionOperationActive_{false};
    std::optional<core::FrameRange> region_;
    std::int64_t sourceFrames_{0};
    std::int64_t sampleRate_{0};
    bool waveformReady_{false};
    bool loopEnabled_{false};
    bool lastCanLoop_{false};
    bool lastPairedPresentation_{false};
    QString pairedErrorMessage_;
    QString errorMessage_;
};

}  // namespace rgsml::app
