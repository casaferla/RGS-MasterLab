#pragma once
#include <QObject>
#include <QString>
#include <memory>

namespace rgsml::app::internal {
class RpPrivateWindowsStoppedReview;
// Private Qt adapter only. No Main registration, QML singleton, repair
// consent or authority issuer. All operations run on the review owner.
class RpPrivateReviewGuiBinding final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool attached READ attached NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(qulonglong bindingId READ binding_id NOTIFY changed)
    Q_PROPERTY(qulonglong revision READ revision NOTIFY changed)
    Q_PROPERTY(QString bindingKey READ binding_key NOTIFY changed)
    Q_PROPERTY(QString revisionKey READ revision_key NOTIFY changed)
    Q_PROPERTY(QString familyText READ family_text NOTIFY changed)
    Q_PROPERTY(QString stateText READ state_text NOTIFY changed)
    Q_PROPERTY(qlonglong sampleRate READ sample_rate NOTIFY changed)
    Q_PROPERTY(qulonglong ordinal READ ordinal NOTIFY changed)
    Q_PROPERTY(qlonglong sourceFrames READ source_frames NOTIFY changed)
    Q_PROPERTY(qlonglong cropBegin READ crop_begin NOTIFY changed)
    Q_PROPERTY(qlonglong cropEnd READ crop_end NOTIFY changed)
    Q_PROPERTY(qlonglong cursorFrame READ cursor_frame NOTIFY changed)
    Q_PROPERTY(QString selectedArm READ selected_arm NOTIFY changed)
    Q_PROPERTY(QString consumedArm READ consumed_arm NOTIFY changed)
    Q_PROPERTY(bool protectedLoop READ protected_loop NOTIFY changed)
    Q_PROPERTY(bool automatic READ automatic NOTIFY changed)
    Q_PROPERTY(bool policyPending READ policy_pending NOTIFY changed)
    Q_PROPERTY(bool qualificationOnly READ qualification_only NOTIFY changed)
    Q_PROPERTY(bool aConsumed READ a_consumed NOTIFY changed)
    Q_PROPERTY(bool bConsumed READ b_consumed NOTIFY changed)
    Q_PROPERTY(bool canPlay READ can_play NOTIFY changed)
    Q_PROPERTY(bool canPause READ can_pause NOTIFY changed)
    Q_PROPERTY(bool canStop READ can_stop NOTIFY changed)
    Q_PROPERTY(bool canSeek READ can_seek NOTIFY changed)
    Q_PROPERTY(bool canSelectA READ can_select_a NOTIFY changed)
    Q_PROPERTY(bool canSelectB READ can_select_b NOTIFY changed)
    Q_PROPERTY(bool canChangeAutomatic READ can_change_automatic NOTIFY changed)
public:
    enum Intent { Play,Pause,Stop,SeekSource,SetAutomatic,SelectA,SelectB };
    Q_ENUM(Intent)
    explicit RpPrivateReviewGuiBinding(QObject* parent=nullptr);
    ~RpPrivateReviewGuiBinding() override;
    bool attach(RpPrivateWindowsStoppedReview& review,bool explicitChoice);
    // Compose an already admitted STOPPED owner with its observer.
    // False means no usable observed view; attached() may still retain
    // an exact unavailable lease if retirement failed. Explicit close
    // remains required. This is not an installation or permission API.
    bool attach_observed(RpPrivateWindowsStoppedReview& review,bool explicitChoice);
    Q_INVOKABLE bool refresh();
    // Private owner-side observation only. Never a QML command or permit.
    // Explicit opt-in; the existing synchronous path remains the default.
    bool start_observation();
    bool stop_observation();
    [[nodiscard]] bool observation_active()const noexcept;
    Q_INVOKABLE bool submit(int intent,qulonglong revision,qlonglong sourceFrame,bool automatic,bool explicitChoice);
    Q_INVOKABLE bool closeReview(qulonglong bindingId,bool explicitChoice);
    // Lossless string keys at the JavaScript boundary; never round a
    // 64-bit epoch through a QML real/Number.
    Q_INVOKABLE bool submitKey(const QString& intent,const QString& revisionKey,
        const QString& sourceFrame,bool automatic,bool explicitChoice);
    Q_INVOKABLE bool closeKey(const QString& bindingKey,bool explicitChoice);
    [[nodiscard]] QString binding_key()const;
    [[nodiscard]] QString revision_key()const;
    [[nodiscard]] bool attached()const noexcept;
    [[nodiscard]] bool bound_to(const RpPrivateWindowsStoppedReview& review)const noexcept;
    [[nodiscard]] bool available()const noexcept;
    [[nodiscard]] qulonglong binding_id()const noexcept;
    [[nodiscard]] qulonglong revision()const noexcept;
    [[nodiscard]] QString family_text()const;
    [[nodiscard]] QString state_text()const;
    [[nodiscard]] qlonglong sample_rate()const noexcept;
    [[nodiscard]] qulonglong ordinal()const noexcept;
    [[nodiscard]] qlonglong source_frames()const noexcept;
    [[nodiscard]] qlonglong crop_begin()const noexcept;
    [[nodiscard]] qlonglong crop_end()const noexcept;
    [[nodiscard]] qlonglong cursor_frame()const noexcept;
    [[nodiscard]] QString selected_arm()const;
    [[nodiscard]] QString consumed_arm()const;
    [[nodiscard]] bool protected_loop()const noexcept;
    [[nodiscard]] bool automatic()const noexcept;
    [[nodiscard]] bool policy_pending()const noexcept;
    [[nodiscard]] bool qualification_only()const noexcept;
    [[nodiscard]] bool a_consumed()const noexcept;
    [[nodiscard]] bool b_consumed()const noexcept;
    [[nodiscard]] bool can_play()const noexcept;
    [[nodiscard]] bool can_pause()const noexcept;
    [[nodiscard]] bool can_stop()const noexcept;
    [[nodiscard]] bool can_seek()const noexcept;
    [[nodiscard]] bool can_select_a()const noexcept;
    [[nodiscard]] bool can_select_b()const noexcept;
    [[nodiscard]] bool can_change_automatic()const noexcept;
signals:
    void changed();
private:
    struct State;
    std::unique_ptr<State> state_;
    [[nodiscard]] bool owner()const noexcept;
    [[nodiscard]] bool refresh_locked();
    [[nodiscard]] bool attach_impl(RpPrivateWindowsStoppedReview& review,bool explicitChoice,bool observe);
    [[nodiscard]] bool observation_dispatcher()const noexcept;
    void clear_locked()noexcept;
};
}
