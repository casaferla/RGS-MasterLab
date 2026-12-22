#pragma once
#include "internal/rp_dc_analysis_coordinator.hpp"
#include "internal/ah_math_insight_qml.hpp"
#include <QObject>
#include <QThread>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <functional>
#include <utility>

namespace rgsml::app {
// Development diagnostic, not a health verdict or automatic repair.
class RpDcAnalysisViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(int insightState READ insight_state NOTIFY changed)
    Q_PROPERTY(QVariantMap insightSnapshot READ insight_snapshot NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canAnalyze READ can_analyze NOTIFY changed)
    Q_PROPERTY(bool canDiscard READ can_discard NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)
    Q_PROPERTY(QString measurementText READ measurement_text NOTIFY changed)
public:
    using Coordinator=internal::RpDcAnalysisCoordinator;
    explicit RpDcAnalysisViewModel(Coordinator& coordinator,std::function<bool()> mayStart,
        QObject* parent=nullptr)
        :QObject(parent),coordinator_(coordinator),mayStart_(std::move(mayStart)){}
    // Presentation only: 0 unavailable, 1 current pending analysis,
    // 2 current completed observation. Never repair/activation.
    [[nodiscard]] int insight_state()const {
        if(QThread::currentThread()!=thread())return 0;
        if(coordinator_.current_analysis_pending())return 1;
        return coordinator_.current_measurement()?2:0;
    }
    [[nodiscard]] bool busy()const {return coordinator_.busy();}
    // Structured, read-only O1 observation projection. Pending carries the
    // real captured owner/request identity but no fabricated measurement.
    [[nodiscard]] QVariantMap insight_snapshot()const {
        if(QThread::currentThread()!=thread())return {};
        const auto request=coordinator_.current_request();
        if(coordinator_.current_analysis_pending()&&request){
            ah_insight::DcObservationInput input{};
            input.owner={request->source_generation,request->owner_epoch};
            input.instance=request->request_revision;
            input.revision=request->request_revision;
            input.pending=true;
            const auto snapshot=ah_insight::make_dc_observation(input);
            return snapshot?ah_insight::insight_snapshot_to_qml(*snapshot):QVariantMap{};
        }
        const auto record=coordinator_.current_record();
        if(!record)return {};
        const auto& scope=record->scope();
        const auto channelCount=scope.native_format.channel_count();
        if(!request||(channelCount!=1&&channelCount!=2))return {};
        ah_insight::DcObservationInput input{};
        input.owner={scope.source_generation,scope.owner_epoch};
        input.instance=scope.request_revision;
        input.revision=scope.request_revision;
        input.channel_count=static_cast<std::size_t>(channelCount);
        input.means_fs=record->dc_mean_fs();
        input.first=static_cast<ah_insight::Id>(scope.region.begin().value());
        input.end=static_cast<ah_insight::Id>(scope.region.end().value());
        const auto snapshot=ah_insight::make_dc_observation(input);
        return snapshot?ah_insight::insight_snapshot_to_qml(*snapshot):QVariantMap{};
    }
    void set_offline_scan_lock(std::function<bool()> locked){scanLocked_=std::move(locked);}
    [[nodiscard]] bool can_discard()const {
        return QThread::currentThread()==thread()&&(!scanLocked_||!scanLocked_());
    }
    [[nodiscard]] bool can_analyze()const {
        return can_discard()&&!busy()&&coordinator_.available()&&mayStart_&&mayStart_();
    }
    [[nodiscard]] QString status_text()const {
        using State=Coordinator::State;
        switch(coordinator_.state()){
        case State::idle:return coordinator_.available()?QStringLiteral("DC: ready for analysis"):
            QStringLiteral("DC: retained RAW required");
        case State::running:return QStringLiteral("DC: analyzing full RAW");
        case State::measured:return coordinator_.current_measurement()?
            QStringLiteral("DC: measured · no correction"):QStringLiteral("DC: stale result");
        case State::stale:return QStringLiteral("DC: source/owner changed · analyze again");
        case State::refused:return QStringLiteral("DC: analysis not admitted");
        case State::failed:return QStringLiteral("DC: measurement failed");
        case State::discarding:return QStringLiteral("DC: cancelling analysis");
        }
        return {};
    }
    [[nodiscard]] QString measurement_text()const {
        const auto record=coordinator_.current_record();
        if(!record)return {};
        QStringList lines;
        const auto& means=record->dc_mean_fs();
        for(std::size_t channel=0;channel<means.size();++channel){
            if(!means[channel])continue;
            const auto label=record->scope().native_format.channel_count()==1?
                QStringLiteral("C"):channel==0?QStringLiteral("L"):QStringLiteral("R");
            lines.push_back(label+QStringLiteral(": ")+
                QString::number(*means[channel],'g',7)+QStringLiteral(" FS"));
        }
        return lines.join(QStringLiteral("   "));
    }
    Q_INVOKABLE void analyze(){
        if(QThread::currentThread()!=thread()||!can_analyze())return;
        (void)coordinator_.start(true);refresh();
    }
    Q_INVOKABLE void discard(){
        if(QThread::currentThread()!=thread()||!can_discard())return;
        coordinator_.discard();refresh();
    }
    void refresh(){
        if(QThread::currentThread()!=thread())return;
        (void)coordinator_.poll();
        const auto s=status_text();
        const auto m=measurement_text();
        const auto snapshot=insight_snapshot();
        const auto can=can_analyze(),b=busy(),discardable=can_discard();
        const auto insight=insight_state();
        if(s==lastStatus_&&m==lastMeasurement_&&can==lastCan_&&b==lastBusy_&&
           insight==lastInsight_&&discardable==lastDiscard_&&snapshot==lastSnapshot_)return;
        lastStatus_=s;lastMeasurement_=m;lastCan_=can;lastBusy_=b;lastInsight_=insight;
        lastDiscard_=discardable;lastSnapshot_=snapshot;emit changed();
    }
signals:
    void changed();
private:
    Coordinator& coordinator_;
    std::function<bool()> mayStart_,scanLocked_;
    QString lastStatus_,lastMeasurement_;
    QVariantMap lastSnapshot_;
    bool lastCan_{},lastBusy_{},lastDiscard_{};
    int lastInsight_{};
};
} // namespace rgsml::app
