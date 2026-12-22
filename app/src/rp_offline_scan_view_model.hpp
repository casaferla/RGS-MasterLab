#pragma once
#include "internal/rp_offline_diagnostic_scan.hpp"
#include "internal/rp_offline_observation_report.hpp"
#include "internal/ah_math_insight_qml.hpp"
#include <QObject>
#include <QGuiApplication>
#include <QClipboard>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <algorithm>
#include <string_view>

namespace rgsml::app {
// Explicit user launch of a descriptive two-stage scan only.
class RpOfflineScanViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool rawStageActive READ raw_stage_active NOTIFY changed)
    Q_PROPERTY(bool humStageActive READ hum_stage_active NOTIFY changed)
    Q_PROPERTY(bool canStart READ can_start NOTIFY changed)
    Q_PROPERTY(bool canCancel READ can_cancel NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)
    Q_PROPERTY(QString shapeText READ shape_text NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool presentationAvailable READ presentation_available NOTIFY changed)
    Q_PROPERTY(QString revisionKey READ revision_key NOTIFY changed)
    Q_PROPERTY(QString scopeSummary READ scope_summary NOTIFY changed)
    Q_PROPERTY(QString rawDigest READ raw_digest NOTIFY changed)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(QVariantList rejectedRows READ rejected_rows NOTIFY changed)
    Q_PROPERTY(QVariantList families READ families NOTIFY changed)
    Q_PROPERTY(bool canUndo READ can_undo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ can_redo NOTIFY changed)
    Q_PROPERTY(bool observationOnly READ observation_only CONSTANT)
public:
    using Scan=internal::RpOfflineDiagnosticScan;
    using Review=internal::RpOfflineObservationReview;
    using Group=Review::Group;
    using Choice=Review::Choice;
    explicit RpOfflineScanViewModel(Scan& scan,QObject* parent=nullptr)
        :QObject(parent),scan_(scan){}
    [[nodiscard]] const Review* review()const {
        return QThread::currentThread()==thread()?scan_.current_review():nullptr;
    }
    [[nodiscard]] bool available()const{return review()!=nullptr;}
    [[nodiscard]] const Review* presentation()const {
        return QThread::currentThread()==thread()?scan_.presentation_review():nullptr;
    }
    [[nodiscard]] bool presentation_available()const{return presentation()!=nullptr;}
    [[nodiscard]] bool observation_only()const noexcept{return true;}
    [[nodiscard]] QString revision_key()const{
        return available()?decimal(scan_.review_revision()):QString{};
    }
    [[nodiscard]] QString raw_digest()const{
        return available()?scan_.current_digest():QString{};
    }
    // Only the current owner/revision can produce a fresh report snapshot.
    [[nodiscard]] QString diagnostic_report(const QString& revision)const{
        const auto* r=review();
        if(!r||revision.isEmpty()||revision!=revision_key())return {};
        const auto digest=raw_digest();
        const auto report=internal::rp_offline_observation_report(*r,digest,revision);
        return revision==revision_key()&&digest==raw_digest()?report:QString{};
    }
    [[nodiscard]] QString scope_summary()const{
        const auto* r=presentation();
        if(!r)return {};
        if(!available())return r->hum_windows().empty()?
            QStringLiteral("RAW observations; H1 scan in progress; review not yet available"):
            QStringLiteral("RAW + first measured PREPARED H1 window; scan in progress; review not yet available");
        return QStringLiteral("RAW + %8 PREPARED H1 windows; %1 retained, %2 reviewed, %3 deferred, %4 dismissed; omitted plateau %5, curvature %6; Noise/Hiss: bounded spectral observations")
            .arg(decimal(r->rows().size())).arg(decimal(r->count_choice(Choice::reviewed)))
            .arg(decimal(r->count_choice(Choice::deferred))).arg(decimal(r->count_choice(Choice::dismissed)))
            .arg(decimal(r->omitted_plateaus())).arg(decimal(r->omitted_impulses())).arg(decimal(r->hum_windows().size()));
    }
    [[nodiscard]] bool can_undo()const{const auto* r=review();return r&&r->can_undo();}
    [[nodiscard]] bool can_redo()const{const auto* r=review();return r&&r->can_redo();}
    [[nodiscard]] QVariantList rows()const{return observation_rows(false);}
    [[nodiscard]] QVariantList rejected_rows()const{return available()?observation_rows(true):QVariantList{};}
    // Read-only presentation projection for actual preserved RAW shape
    // observations. CL-01 is an observed equal-run plateau only and IM-01
    // is a normalized chord-residual curvature observation only; neither
    // executes the private CE1/CE2 or IO1/IO2 reference mathematics, and
    // neither claims strict clipping, a compatibility bound, defect mask,
    // decision or repair. Other observed groups have no exact schema row.
    [[nodiscard]] QVariantMap row_insight_projection(
        const Review& review,const Review::Row& row)const{
        if(!available())return {};
        const auto request=scan_.observation_request();
        if(!request)return {};
        const ah_insight::RunKey owner{request->source_generation,request->owner_epoch};
        const ah_insight::Id instance=request->request_revision;
        const auto revision=request->request_revision;
        if(row.group==Group::plateau){
            ah_insight::ShapePlateauObservationInput input;
            input.owner=owner;input.instance=instance;input.revision=revision;
            input.channel_count=review.channels();input.channel=row.channel;
            input.first=static_cast<ah_insight::Id>(row.begin);
            input.end=static_cast<ah_insight::Id>(row.begin+row.length);
            input.plateau_value_fs=row.value;
            const auto snapshot=ah_insight::make_declip_plateau_observation(input);
            return snapshot?ah_insight::insight_snapshot_to_qml(*snapshot):QVariantMap{};
        }
        if(row.group==Group::impulse){
            ah_insight::ShapeCurvatureObservationInput input;
            input.owner=owner;input.instance=instance;input.revision=revision;
            input.channel_count=review.channels();input.channel=row.channel;
            input.frame=static_cast<ah_insight::Id>(row.begin);
            input.curvature_peak=row.value;
            const auto snapshot=ah_insight::make_impulse_curvature_observation(input);
            return snapshot?ah_insight::insight_snapshot_to_qml(*snapshot):QVariantMap{};
        }
        return {};
    }
    [[nodiscard]] static QString insight_asset(std::string_view schema){
        if(schema=="CL-01")return QStringLiteral("qrc:/rgsml/autoheal/v2/CL-01_413x168.svg");
        if(schema=="IM-01")return QStringLiteral("qrc:/rgsml/autoheal/v2/IM-01_413x168.svg");
        return {};
    }
    [[nodiscard]] static QString insight_asset_extended(std::string_view schema){
        if(schema=="CL-01")return QStringLiteral("qrc:/rgsml/autoheal/v2/CL-01_511x326.svg");
        if(schema=="IM-01")return QStringLiteral("qrc:/rgsml/autoheal/v2/IM-01_511x326.svg");
        return {};
    }
    [[nodiscard]] QVariantList observation_rows(bool rejected)const{
        QVariantList result;
        const auto* r=presentation();
        if(!r)return result;
        const auto& all=r->rows();
        for(std::size_t i=0;i<all.size();++i){
            const auto& row=all[i];
            if((row.choice==Choice::dismissed)!=rejected)continue;
            const auto label=r->channels()==1U?QStringLiteral("C"):row.channel==0U?QStringLiteral("L"):QStringLiteral("R");
            const auto scope=QStringLiteral("%1 [%2, %3)").arg(label,decimal(row.begin),decimal(row.begin+row.length));
            QString detail;
            switch(row.group){
                case Group::dc:detail=QStringLiteral("RAW DC mean %1 FS").arg(row.value,0,'g',7);break;
                case Group::hum:detail=QStringLiteral("PREPARED H1 %1 -> %2 Hz; PSD %3 FS²/Hz")
                    .arg(row.requested_hz,0,'g',6).arg(row.measured_hz,0,'g',6).arg(row.value,0,'g',7);break;
                case Group::plateau:detail=QStringLiteral("RAW equal run %1 FS; %2 frames").arg(row.value,0,'g',7).arg(decimal(row.length));break;
                case Group::impulse:detail=QStringLiteral("RAW curvature %1 normalized; not a repair mask").arg(row.value,0,'g',7);break;
                case Group::noise:detail=QStringLiteral("RAW spectral flatness %1; not noise classification").arg(row.value,0,'g',7);break;
                case Group::hiss:detail=QStringLiteral("RAW energy fraction above 8 kHz %1; not hiss classification").arg(row.value,0,'g',7);break;
                case Group::crackle:detail=QStringLiteral("RAW curvature outlier density %1; not crackle classification").arg(row.value,0,'g',7);break;
                default:break;
            }
            const auto insight=row_insight_projection(*r,row);
            const auto schema=insight.value(QStringLiteral("schemaId")).toString();
            result.push_back(QVariantMap{
                {QStringLiteral("key"),decimal(i+1U)},{QStringLiteral("family"),group_text(row.group)},
                {QStringLiteral("beginFraction"),static_cast<double>(row.begin)/static_cast<double>(r->frames())},
                {QStringLiteral("endFraction"),static_cast<double>(row.begin+row.length)/static_cast<double>(r->frames())},
                {QStringLiteral("channel"),static_cast<int>(row.channel)},
                {QStringLiteral("channels"),static_cast<int>(r->channels())},
                {QStringLiteral("draft"),choice_text(row.choice)},{QStringLiteral("detail"),scope+QStringLiteral(" · ")+detail},
                {QStringLiteral("canAccept"),available()&&row.choice!=Choice::reviewed},
                {QStringLiteral("canDefer"),available()&&row.choice!=Choice::deferred},
                {QStringLiteral("insightSchemaId"),schema},
                {QStringLiteral("insightProjection"),insight},
                {QStringLiteral("insightAsset"),insight_asset(schema.toStdString())},
                {QStringLiteral("insightAssetExtended"),insight_asset_extended(schema.toStdString())}});
        }
        return result;
    }
    [[nodiscard]] QVariantList families()const{
        QVariantList result;
        const auto* r=presentation();
        if(!r)return result;
        for(const auto group:groups_){
            std::size_t visible=0,dismissed=0;
            for(const auto& row:r->rows())if(row.group==group){
                if(row.choice==Choice::dismissed)++dismissed;else ++visible;
            }
            const bool unmeasured=((group==Group::noise||group==Group::hiss||group==Group::crackle)&&visible+dismissed==0U)||(group==Group::hum&&r->hum_windows().empty());
            result.push_back(QVariantMap{{QStringLiteral("key"),group_text(group)},
                {QStringLiteral("visibleCount"),decimal(visible)},{QStringLiteral("rejectedCount"),decimal(dismissed)},
                {QStringLiteral("canReject"),available()&&visible>0U},{QStringLiteral("unmeasured"),unmeasured}});
        }
        return result;
    }
    [[nodiscard]] bool raw_stage_active()const {
        return QThread::currentThread()==thread()&&scan_.state()==Scan::State::dc_running;
    }
    [[nodiscard]] bool hum_stage_active()const {
        return QThread::currentThread()==thread()&&scan_.state()==Scan::State::hum_running;
    }
    [[nodiscard]] bool busy()const {
        return QThread::currentThread()==thread()&&scan_.busy();
    }
    [[nodiscard]] bool can_start()const {
        return QThread::currentThread()==thread()&&scan_.can_start();
    }
    [[nodiscard]] bool can_cancel()const {
        return QThread::currentThread()==thread()&&scan_.holds_diagnostics()&&
            scan_.state()!=Scan::State::cancelling;
    }
    [[nodiscard]] QString status_text()const {
        if(QThread::currentThread()!=thread())return {};
        using S=Scan::State;
        switch(scan_.state()){
        case S::idle:return QStringLiteral("Offline scan: RAW shape, DC, spectral observations + bounded hum windows");
        case S::dc_running:return QStringLiteral("Offline scan: measuring full RAW DC and shape");
        case S::hum_running:return QStringLiteral("Offline scan: measuring PREPARED windows");
        case S::observed:return QStringLiteral("Observations only - no correction");
        case S::cancelling:return QStringLiteral("Offline scan: draining workers");
        case S::cancelled:return QStringLiteral("Offline scan: cleared");
        case S::stale:return QStringLiteral("Offline scan: source or admission changed");
        case S::refused:return QStringLiteral("Offline scan: support or resources refused");
        case S::failed:return QStringLiteral("Offline scan: observation failed");
        }
        return {};
    }
    [[nodiscard]] QString shape_text()const {
        if(QThread::currentThread()!=thread())return {};
        const auto* shape=scan_.current_shape();
        if(!shape)return {};
        QStringList lines;
        lines.push_back(QStringLiteral("Full RAW shape, %1 frames/channel - observation only")
            .arg(static_cast<qulonglong>(shape->frames)));
        for(std::size_t ch=0;ch<shape->channels;++ch){
            const auto& v=shape->channel[ch];
            const auto label=shape->channels==1?QStringLiteral("C"):
                ch==0?QStringLiteral("L"):QStringLiteral("R");
            lines.push_back(QStringLiteral("%1: peak %2 FS @ %3; equal peak run %4 frames @ %5; zeros %6, longest %7 @ %8")
                .arg(label).arg(v.peak_fs,0,'g',7)
                .arg(static_cast<qulonglong>(v.peak_frame))
                .arg(static_cast<qulonglong>(v.peak_run_length))
                .arg(static_cast<qulonglong>(v.peak_run_begin))
                .arg(static_cast<qulonglong>(v.zero_frames))
                .arg(static_cast<qulonglong>(v.zero_run_length))
                .arg(static_cast<qulonglong>(v.zero_run_begin)));
            if(v.max_normalized_curvature)lines.push_back(
                QStringLiteral("%1: max normalized curvature %2 @ %3")
                    .arg(label).arg(*v.max_normalized_curvature,0,'g',7)
                    .arg(static_cast<qulonglong>(v.curvature_frame)));
            // Keep the existing status tooltip compact. The complete bounded
            // shortlist remains native metadata; distinguish UI omission
            // from capacity omission, and never label a defect.
            lines.push_back(QStringLiteral("%1: equal runs %2 total, %3 retained, %4 omitted")
                .arg(label).arg(static_cast<qulonglong>(v.equal_runs.total))
                .arg(static_cast<qulonglong>(v.equal_runs.count))
                .arg(static_cast<qulonglong>(v.equal_runs.omitted())));
            for(std::size_t i=0;i<std::min<std::size_t>(v.equal_runs.count,2U);++i){
                const auto& item=v.equal_runs.entries[i];
                lines.push_back(QStringLiteral("  Run @ %1, %2 frames, %3 FS")
                    .arg(static_cast<qulonglong>(item.begin))
                    .arg(static_cast<qulonglong>(item.length)).arg(item.value,0,'g',7));
            }
            if(v.equal_runs.count>2U)lines.push_back(QStringLiteral("  %1 more retained runs not shown")
                .arg(static_cast<qulonglong>(v.equal_runs.count-2U)));
            lines.push_back(QStringLiteral("%1: curvature maxima %2 total, %3 retained, %4 omitted")
                .arg(label).arg(static_cast<qulonglong>(v.curvature_peaks.total))
                .arg(static_cast<qulonglong>(v.curvature_peaks.count))
                .arg(static_cast<qulonglong>(v.curvature_peaks.omitted())));
            for(std::size_t i=0;i<std::min<std::size_t>(v.curvature_peaks.count,2U);++i){
                const auto& item=v.curvature_peaks.entries[i];
                lines.push_back(QStringLiteral("  Curvature @ %1, %2 normalized")
                    .arg(static_cast<qulonglong>(item.frame)).arg(item.score,0,'g',7));
            }
            if(v.curvature_peaks.count>2U)lines.push_back(QStringLiteral("  %1 more retained maxima not shown")
                .arg(static_cast<qulonglong>(v.curvature_peaks.count-2U)));
        }
        return lines.join(QLatin1Char('\n'));
    }
    Q_INVOKABLE bool submitKey(const QString& intent,const QString& revisionKey,
        const QString& target,bool explicitChoice){
        if(!explicitChoice||!available()||revisionKey!=revision_key())return false;
        // Copy is an explicit read-only action, not an observation decision.
        if(intent==QStringLiteral("copy-report")&&target.isEmpty()){
            const auto report=diagnostic_report(revisionKey);
            auto* clipboard=QGuiApplication::clipboard();
            if(report.isEmpty()||!clipboard)return false;
            clipboard->setText(report);
            return true;
        }
        const auto revision=scan_.review_revision();
        const bool ok=scan_.edit_review(revision,[&](Review& r){
            if(intent==QStringLiteral("undo")&&target.isEmpty())return r.undo();
            if(intent==QStringLiteral("redo")&&target.isEmpty())return r.redo();
            if(intent==QStringLiteral("restore-all")&&target.isEmpty())return r.restore_all();
            if(intent==QStringLiteral("family")){
                for(const auto group:groups_)if(group_text(group)==target)return r.dismiss_group(group);
                return false;
            }
            bool parsed=false;
            const auto key=target.toULongLong(&parsed);
            if(!parsed||!key||key>r.rows().size()||decimal(key)!=target)return false;
            const auto index=static_cast<std::size_t>(key-1U);
            if(intent==QStringLiteral("restore"))return r.restore(index);
            if(intent==QStringLiteral("accept"))return r.choose(index,Choice::reviewed);
            if(intent==QStringLiteral("defer"))return r.choose(index,Choice::deferred);
            if(intent==QStringLiteral("trash")||intent==QStringLiteral("swipe"))return r.choose(index,Choice::dismissed);
            return false;
        });
        refresh();return ok;
    }
    Q_INVOKABLE void start(){
        if(QThread::currentThread()!=thread())return;
        (void)scan_.start(true);refresh();
    }
    Q_INVOKABLE void cancel(){
        if(QThread::currentThread()!=thread())return;
        (void)scan_.cancel(true);refresh();
    }
    void refresh(){
        if(QThread::currentThread()!=thread())return;
        scan_.tick();
        const auto status=status_text(),shape=shape_text(),revision=revision_key(),scope=scope_summary();
        const bool b=busy(),startable=can_start(),cancellable=can_cancel();
        if(status==lastStatus_&&shape==lastShape_&&revision==lastRevision_&&scope==lastScope_&&b==lastBusy_&&startable==lastStart_&&cancellable==lastCancel_)return;
        lastStatus_=status;lastShape_=shape;lastRevision_=revision;lastScope_=scope;lastBusy_=b;lastStart_=startable;lastCancel_=cancellable;emit changed();
    }
signals:
    void changed();
private:
    static constexpr std::array<Group,7> groups_{Group::dc,Group::hum,Group::plateau,Group::impulse,Group::noise,Group::hiss,Group::crackle};
    static QString group_text(Group group){
        switch(group){
            case Group::dc:return QStringLiteral("DC");
            case Group::hum:return QStringLiteral("Hum");
            case Group::plateau:return QStringLiteral("Clip");
            case Group::impulse:return QStringLiteral("Impulse");
            case Group::noise:return QStringLiteral("Noise");
            case Group::hiss:return QStringLiteral("Hiss");
            case Group::crackle:return QStringLiteral("Crackle");
        }
        return {};
    }
    static QString choice_text(Choice choice){
        switch(choice){
            case Choice::pending:return QStringLiteral("Pending");
            case Choice::reviewed:return QStringLiteral("Reviewed");
            case Choice::deferred:return QStringLiteral("Deferred");
            case Choice::dismissed:return QStringLiteral("Dismissed");
        }
        return {};
    }
    static QString decimal(std::uint64_t n){return QString::number(static_cast<qulonglong>(n));}
    Scan& scan_;
    QString lastStatus_,lastShape_,lastRevision_,lastScope_;
    bool lastBusy_{},lastStart_{},lastCancel_{};
};
}
