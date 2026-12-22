#pragma once
#include "ah_insight_projection.hpp"
#include <rgsml/core/alternating_loop_clock.hpp>
#include <rgsml/core/audio_playback_service.hpp>
#include <QString>
#include <QVariantMap>

namespace rgsml::app::ah_insight {

// Opaque strings cross the QML boundary without numeric coercion. Epoch
// identifies the exact native Product owner, installation identifies the
// exact worker sink. These are command correlation, NOT an admission token.
struct AuditionSelectorIdentity final {
    RunKey run;
    Id instance{};
    Id epoch{};
    Id installation{};
    [[nodiscard]] bool valid()const noexcept{
        return run.generation&&run.run&&instance&&epoch&&installation;
    }
    [[nodiscard]] QString owner_key()const{
        if(!valid())return {};
        const auto key=[](Id value){return QString::number(static_cast<qulonglong>(value));};
        return key(run.generation)+QStringLiteral("/")+key(run.run)+QStringLiteral("/")+
            key(instance)+QStringLiteral("/")+key(epoch);
    }
    [[nodiscard]] QString session_key()const{
        return valid()?QString::number(static_cast<qulonglong>(installation)):QString{};
    }
    [[nodiscard]] bool matches(const QString& owner,const QString& session)const{
        return valid()&&owner==owner_key()&&session==session_key();
    }
};

[[nodiscard]] inline QVariantMap project_audition_selector(
    const AuditionSelectorIdentity& identity,core::PlaybackState state,
    std::optional<core::AlternatingLoopClock::Arm> consumed,bool automatic,
    bool pending,bool ownerAllows)
{
    using Arm=core::AlternatingLoopClock::Arm;
    if(!identity.valid()||state==core::PlaybackState::NO_SOURCE)return {};
    const bool audibleState=state==core::PlaybackState::PLAYING||
        state==core::PlaybackState::PAUSED;
    const auto arm=audibleState&&consumed==Arm::with_intervention?QStringLiteral("with"):
        audibleState&&consumed==Arm::without_intervention?QStringLiteral("without"):
        QStringLiteral("unknown");
    const bool canPolicy=ownerAllows&&audibleState&&arm!=QStringLiteral("unknown")&&!pending;
    return {
        {QStringLiteral("ownerKey"),identity.owner_key()},
        {QStringLiteral("sessionKey"),identity.session_key()},
        {QStringLiteral("arm"),arm},
        {QStringLiteral("automatic"),automatic},
        {QStringLiteral("pending"),pending},
        {QStringLiteral("canToggle"),canPolicy&&!automatic},
        {QStringLiteral("canMode"),canPolicy},
        {QStringLiteral("canPlay"),ownerAllows&&(state==core::PlaybackState::STOPPED||
            state==core::PlaybackState::PAUSED)},
        {QStringLiteral("canPause"),ownerAllows&&state==core::PlaybackState::PLAYING},
        {QStringLiteral("canStop"),true}
    };
}

} // namespace rgsml::app::ah_insight
