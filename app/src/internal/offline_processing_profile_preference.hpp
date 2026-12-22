#pragma once
#include "offline_processing_profile_request.hpp"
#include <QSettings>
#include <QString>
#include <memory>

namespace rgsml::app::offline {
// Application composition owns this preference, never a project or a DSP.
// Owner-thread persistence; workers receive only the atomic request.
class ProcessingProfilePreference final {
public:
    ProcessingProfilePreference() : request_(std::make_shared<ProcessingProfileRequest>()) {
        auto settings=application_settings();
        restore_from(settings);
    }
    explicit ProcessingProfilePreference(QSettings& settings)
        : request_(std::make_shared<ProcessingProfileRequest>()) { restore_from(settings); }
    ProcessingProfilePreference(const ProcessingProfilePreference&)=delete;
    ProcessingProfilePreference& operator=(const ProcessingProfilePreference&)=delete;
    [[nodiscard]] std::shared_ptr<ProcessingProfileRequest> request() const noexcept { return request_; }
    [[nodiscard]] QString key() const {
        const auto value=profile_storage_key(request_->requested());
        return QString::fromLatin1(value.data(),static_cast<qsizetype>(value.size()));
    }
    [[nodiscard]] bool toggle(const QString& pressed,QSettings& settings) {
        const auto parsed=profile_from_storage(pressed.toStdString());
        if(!parsed||!request_->toggle(*parsed))return false;
        settings.setValue(global_key(),key());
        return true;
    }
    [[nodiscard]] bool toggle(const QString& pressed) {
        auto settings=application_settings();
        return toggle(pressed,settings);
    }
private:
    static QString global_key() { return QStringLiteral("Offline/ProcessingProfile"); }
    static QSettings application_settings() {
        return QSettings(QStringLiteral("RGS MasterLab"),QStringLiteral("RGS MasterLab"));
    }
    void restore_from(QSettings& settings) {
        // New key wins; installations with only the old AM key keep their
        // preference. No project mutation or implicit write during startup.
        const auto value=settings.value(global_key(),
            settings.value(QStringLiteral("AutoMatch/ProcessingProfile"),QStringLiteral("auto"))).toString();
        if(const auto parsed=profile_from_storage(value.toStdString()))
            (void)request_->restore(*parsed);
    }
    const std::shared_ptr<ProcessingProfileRequest> request_;
};
} // namespace rgsml::app::offline
