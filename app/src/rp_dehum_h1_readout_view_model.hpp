#pragma once
#include "internal/rp_dehum_h1_projection.hpp"
#include "internal/ah_math_insight_qml.hpp"
#include <QObject>
#include <QThread>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <algorithm>

namespace rgsml::app {

// Readout only for the explicit development RAW preview. This adapter
// cannot launch a worker, choose a frequency or authorize a repair.
class RpDehumH1ReadoutViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(int insightState READ insight_state NOTIFY changed)
    Q_PROPERTY(QVariantMap insightSnapshot READ insight_snapshot NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)
    Q_PROPERTY(QString measurementText READ measurement_text NOTIFY changed)
public:
    using Coordinator=internal::RpDehumH1Coordinator;
    explicit RpDehumH1ReadoutViewModel(const Coordinator& coordinator,QObject* parent=nullptr)
        :QObject(parent),coordinator_(coordinator){}
    // Same presentation vocabulary as DC; never a health verdict.
    [[nodiscard]] int insight_state()const {
        if(QThread::currentThread()!=thread())return 0;
        if(coordinator_.current_analysis_pending())return 1;
        return coordinator_.current()?2:0;
    }
    [[nodiscard]] QString status_text()const {
        using State=Coordinator::State;
        if(QThread::currentThread()!=thread())return {};
        switch(coordinator_.state()){
        case State::idle:return QStringLiteral("Dehum H1: no observation");
        case State::running:return QStringLiteral("Dehum H1: measuring PREPARED");
        case State::measured:return coordinator_.current()?
            QStringLiteral("Dehum H1: observation only"):QStringLiteral("Dehum H1: stale observation");
        case State::stale:return QStringLiteral("Dehum H1: source or owner changed");
        case State::refused:return QStringLiteral("Dehum H1: request not admitted");
        case State::failed:return QStringLiteral("Dehum H1: measurement failed");
        case State::discarding:return QStringLiteral("Dehum H1: cancelling");
        }
        return {};
    }
    // Structured read-only H1 observation. Pending carries real owner
    // identity without measured bins or invented PSD values.
    [[nodiscard]] QVariantMap insight_snapshot()const {
        if(QThread::currentThread()!=thread())return {};
        const auto request=coordinator_.current_request();
        if(coordinator_.current_analysis_pending()&&request){
            ah_insight::DehumH1ObservationInput input{};
            input.owner={request->source_generation,request->owner_epoch};
            input.instance=request->request_revision;
            input.revision=request->request_revision;
            input.pending=true;
            const auto snapshot=ah_insight::make_dehum_h1_observation(input);
            return snapshot?ah_insight::insight_snapshot_to_qml(*snapshot):QVariantMap{};
        }
        const auto projection=internal::RpDehumH1Projection::from_current(coordinator_);
        const auto* current=coordinator_.current();
        if(!projection||!current)return {};
        const auto& scope=projection->scope();
        const auto length=scope.region.length();
        const auto* frames=length.value();
        if(!frames||frames->value()<=0||scope.region.begin().value()<0)return {};
        const auto& rows=current->channels();
        if(rows.empty()||rows.size()>2)return {};
        ah_insight::DehumH1ObservationInput input{};
        input.owner={scope.source_generation,scope.owner_epoch};
        input.instance=scope.request_revision;
        input.revision=scope.request_revision;
        input.absolute_begin=static_cast<std::size_t>(scope.region.begin().value());
        input.frame_count=static_cast<std::size_t>(frames->value());
        input.sample_rate_hz=static_cast<double>(scope.native_format.sample_rate().value());
        input.bin_spacing_hz=projection->bin_spacing_hz();
        input.channels.reserve(rows.size());
        for(const auto& row:rows){
            ah_insight::DehumH1ChannelInput channel;
            channel.bins.reserve(row.bins.size());
            for(const auto& bin:row.bins)
                channel.bins.push_back({bin.requested_hz,bin.measured_bin_hz,bin.one_sided_psd});
            input.channels.push_back(std::move(channel));
        }
        const auto snapshot=ah_insight::make_dehum_h1_observation(input);
        return snapshot?ah_insight::insight_snapshot_to_qml(*snapshot):QVariantMap{};
    }
    [[nodiscard]] QString measurement_text()const {
        if(QThread::currentThread()!=thread())return {};
        const auto projection=internal::RpDehumH1Projection::from_current(coordinator_);
        const auto* current=coordinator_.current();
        if(!projection||!current)return {};
        const auto& region=projection->scope().region;
        QStringList lines;
        lines.push_back(QStringLiteral("PREPARED frames [%1, %2) | grid %3 Hz")
            .arg(static_cast<qlonglong>(region.begin().value()))
            .arg(static_cast<qlonglong>(region.end().value()))
            .arg(projection->bin_spacing_hz(),0,'g',6));
        const auto& channels=current->channels();
        // Keep this compact summary bounded; never imply it is a complete
        // carrier display when more than two requested bins are present.
        for(std::size_t channel=0;channel<channels.size();++channel){
            const auto name=channels.size()==1?QStringLiteral("C"):
                channel==0?QStringLiteral("L"):QStringLiteral("R");
            const auto& bins=channels[channel].bins;
            const auto count=std::min<std::size_t>(bins.size(),2);
            for(std::size_t i=0;i<count;++i){
                const auto& bin=bins[i];
                lines.push_back(QStringLiteral("%1: %2 → %3 Hz | %4 FS²/Hz")
                    .arg(name).arg(bin.requested_hz,0,'g',6)
                    .arg(bin.measured_bin_hz,0,'g',6).arg(bin.one_sided_psd,0,'g',5));
            }
        }
        if(projection->frequency_count()>2)
            lines.push_back(QStringLiteral("Showing 2 of %1 requests per channel")
                .arg(static_cast<qulonglong>(projection->frequency_count())));
        return lines.join(QLatin1Char('\n'));
    }
    void refresh(){
        if(QThread::currentThread()!=thread())return;
        const auto status=status_text();
        const auto measurement=measurement_text();
        const auto snapshot=insight_snapshot();
        const auto insight=insight_state();
        if(status==lastStatus_&&measurement==lastMeasurement_&&insight==lastInsight_&&
           snapshot==lastSnapshot_)return;
        lastStatus_=status;lastMeasurement_=measurement;lastInsight_=insight;
        lastSnapshot_=snapshot;emit changed();
    }
signals:
    void changed();
private:
    const Coordinator& coordinator_;
    QString lastStatus_,lastMeasurement_;
    QVariantMap lastSnapshot_;
    int lastInsight_{};
};
} // namespace rgsml::app
