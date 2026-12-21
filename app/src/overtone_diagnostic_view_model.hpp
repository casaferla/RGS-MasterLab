#pragma once
#include <QObject>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QTimer>
#include <QElapsedTimer>
#include <QUrl>
#include <QUuid>
#include <functional>
#include <utility>

namespace rgsml::app {
// Local-only diagnostic launcher. Does not own RAW/PREPARED, DSP,
// project transactions, playback, Apply or any AutoHeal global action.
class OvertoneDiagnosticViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool reviewReady READ review_ready NOTIFY changed)
    Q_PROPERTY(bool resultAvailable READ result_available NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)
    Q_PROPERTY(QString elapsedText READ elapsed_text NOTIFY changed)
public:
    explicit OvertoneDiagnosticViewModel(std::function<bool()> admission,QObject* parent=nullptr)
        :QObject(parent),admission_(std::move(admission)) {
#ifdef _WIN32
        script_=QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(
            QStringLiteral("../benchmark/Run-Overtone-15F-Diagnostic.ps1"));
        const auto systemRoot=qEnvironmentVariable("SystemRoot");
        if(!systemRoot.isEmpty())powershell_=QDir(systemRoot).absoluteFilePath(
            QStringLiteral("System32/WindowsPowerShell/v1.0/powershell.exe"));
        available_=QFileInfo(script_).isFile()&&!powershell_.isEmpty()&&QFileInfo(powershell_).isFile();
#endif
        process_.setProcessChannelMode(QProcess::MergedChannels);
        connect(&process_,&QProcess::readyReadStandardOutput,this,[this]{read_progress();});
        connect(&process_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){
            if(error==QProcess::FailedToStart&&busy_)finish(false);
        });
        connect(&process_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),
            this,[this](int code,QProcess::ExitStatus result){
                read_progress();if(busy_)finish(code==0&&result==QProcess::NormalExit);
            });
        guard_.setInterval(500);
        connect(&guard_,&QTimer::timeout,this,[this] {
            if(busy_&&!cancelling_&&(!admission_||!admission_()))cancel();
            if(busy_)emit changed();
        });
    }
    ~OvertoneDiagnosticViewModel() override {
        if(busy_) {
            cancel();
            if(!process_.waitForFinished(45000)) {
                process_.kill();process_.waitForFinished(5000);
            }
        }
    }
    [[nodiscard]] bool available()const noexcept{return available_;}
    [[nodiscard]] bool busy()const noexcept{return busy_;}
    [[nodiscard]] bool review_ready()const noexcept{return review_;}
    [[nodiscard]] bool result_available()const noexcept{return !result_.isEmpty();}
    [[nodiscard]] QString status_text()const{return status_;}
    [[nodiscard]] QString elapsed_text()const {
        const auto ms=busy_&&elapsed_.isValid()?elapsed_.elapsed():finishedMs_;
        if(ms<0)return {};
        const auto seconds=ms/1000;
        return QStringLiteral("%1:%2").arg(seconds/60).arg(seconds%60,2,10,QLatin1Char('0'));
    }
    Q_INVOKABLE bool start(const QUrl& input) {
        if(busy_)return false;
        review_=false;result_.clear();
        if(!available_||!admission_||!admission_()||!input.isLocalFile()||
           !QFileInfo(input.toLocalFile()).isFile()) {
            status_=QStringLiteral("Overtone unavailable or conflicting activity. No inference started.");
            emit changed();return false;
        }
        const auto data=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if(data.isEmpty()){status_=QStringLiteral("Local data directory unavailable.");emit changed();return false;}
        const auto parent=QDir(data).absoluteFilePath(QStringLiteral("Overtone15F"));
        if(!QDir().mkpath(parent)) {
            status_=QStringLiteral("Cannot create local diagnostic output.");emit changed();return false;
        }
        const auto token=QUuid::createUuid().toString(QUuid::Id128);
        job_=QDir(parent).absoluteFilePath(QStringLiteral("Overtone15F_")+token);
        cancel_=QDir(parent).absoluteFilePath(QStringLiteral("cancel-")+token+QStringLiteral(".request"));
        if(QFileInfo::exists(job_)||QFileInfo::exists(cancel_))return false;
        pending_.clear();cancelling_=false;busy_=true;finishedMs_=-1;elapsed_.start();
        status_=QStringLiteral("Verifying local Research15F worker and input…");emit changed();
        process_.setProgram(powershell_);
        process_.setArguments({QStringLiteral("-NoProfile"),QStringLiteral("-NonInteractive"),
            QStringLiteral("-ExecutionPolicy"),QStringLiteral("Bypass"),QStringLiteral("-File"),script_,
            QStringLiteral("-InputWav"),input.toLocalFile(),QStringLiteral("-OutputParent"),parent,
            QStringLiteral("-JobToken"),token});
        guard_.start();process_.start();return true;
    }
    Q_INVOKABLE void cancel() {
        if(!busy_||cancelling_)return;
        QFile flag(cancel_);
        if(!flag.open(QIODevice::WriteOnly)) {
            status_=QStringLiteral("Cancel request could not be written. Waiting for bounded worker timeout.");
            emit changed();return;
        }
        flag.close();cancelling_=true;
        status_=QStringLiteral("Cancelling Overtone…");emit changed();
    }
    Q_INVOKABLE bool openResultFolder()const {
        return !busy_&&!result_.isEmpty()&&QFileInfo(result_).isDir()&&
            QDesktopServices::openUrl(QUrl::fromLocalFile(result_));
    }
private:
    void read_progress() {
        pending_+=process_.readAllStandardOutput();
        int eol;
        while((eol=static_cast<int>(pending_.indexOf('\n')))>=0) {
            const auto line=QString::fromUtf8(pending_.left(eol)).trimmed();
            pending_.remove(0,eol+1);
            if(!busy_||cancelling_)continue;
            if(line.startsWith(QStringLiteral("MEDIA_PHASE "))) {
                const auto phase=line.mid(12);
                QString next;
                if(phase==QStringLiteral("source-probe"))next=QStringLiteral("Overtone · checking source format");
                else if(phase==QStringLiteral("input-adaptation"))next=QStringLiteral("Overtone · preparing independent 48 kHz analysis copy");
                else if(phase==QStringLiteral("adapted-probe"))next=QStringLiteral("Overtone · verifying analysis copy");
                else if(phase==QStringLiteral("inference"))next=QStringLiteral("Overtone · neural diagnostic");
                else if(phase==QStringLiteral("candidate-probe"))next=QStringLiteral("Overtone · checking diagnostic candidate");
                else if(phase==QStringLiteral("candidate-adaptation"))next=QStringLiteral("Overtone · adapting diagnostic F to source rate");
                else if(phase==QStringLiteral("native-candidate-probe"))next=QStringLiteral("Overtone · verifying native-rate diagnostic F");
                else if(phase==QStringLiteral("native-sum"))next=QStringLiteral("Overtone · numerical dry sum (no playback)");
                if(!next.isEmpty()&&status_!=next){status_=next;emit changed();}
                continue;
            }
            static const QRegularExpression progress(QStringLiteral("^BLOCK ([0-9]+) ([0-9]+)$"));
            const auto match=progress.match(line);
            if(match.hasMatch()) {
                status_=QStringLiteral("Overtone · block %1 / %2").arg(match.captured(1),match.captured(2));
                emit changed();
            }
        }
        if(pending_.size()>8192)pending_.clear();
    }
    void finish(bool success) {
        guard_.stop();finishedMs_=elapsed_.isValid()?elapsed_.elapsed():-1;busy_=false;
        const bool cancelled=cancelling_||QFileInfo::exists(cancel_);
        QFile::remove(cancel_);
        const auto result=QDir(job_).absoluteFilePath(QStringLiteral("result"));
        QFile provenance(QDir(result).absoluteFilePath(QStringLiteral("RGS_DIAGNOSTIC_PROVENANCE.txt")));
        if(success&&!cancelled&&provenance.open(QIODevice::ReadOnly)&&provenance.size()<=4096) {
            const auto lines=QString::fromLatin1(provenance.readAll()).split(QRegularExpression(QStringLiteral("[\\r\\n]+")),Qt::SkipEmptyParts);
            QString decision;int decisions=0;
            for(const auto& line:lines)if(line.startsWith(QStringLiteral("decision="))){
                ++decisions;decision=line.mid(9);
            }
            const auto candidate=QFileInfo(QDir(result).absoluteFilePath(QStringLiteral("diagnostic_F.wav")));
            const bool approvedScope=lines.contains(QStringLiteral("scope=offline diagnostic only"))&&
                lines.contains(QStringLiteral("apply=NOT_AVAILABLE"))&&lines.contains(QStringLiteral("physical_playback=NOT_RUN"));
            static const QRegularExpression reject(QStringLiteral("^REJECT_[A-Z_]+$"));
            static const QRegularExpression digest(QStringLiteral("^candidate_sha256=[0-9a-fA-F]{64}$"));
            int candidateDigests=0;for(const auto& line:lines)if(digest.match(line).hasMatch())++candidateDigests;
            const bool validDecision=(decision==QStringLiteral("REVIEW_ONLY")&&candidate.isFile()&&candidateDigests==1&&
                lines.contains(QStringLiteral("worker_f_scope=full reconstructed waveform"))&&
                lines.contains(QStringLiteral("native_f_status=RATE_ADAPTED"))&&
                lines.contains(QStringLiteral("native_sum_status=FINITE_SAMPLE_PEAK_WITHIN_FS"))&&
                QFileInfo(QDir(result).absoluteFilePath(QStringLiteral("diagnostic_F_native.wav"))).isFile())||
                ((decision==QStringLiteral("BYPASS")||reject.match(decision).hasMatch())&&!candidate.exists());
            if(decisions==1&&approvedScope&&validDecision) {
                result_=result;review_=decision==QStringLiteral("REVIEW_ONLY");
                status_=review_?QStringLiteral("REVIEW_ONLY · local candidate available; not applied"):
                    QStringLiteral("%1 · no candidate applied").arg(decision);
                emit changed();return;
            }
        }
        status_=cancelled?QStringLiteral("Overtone cancelled; no candidate admitted"):
            QStringLiteral("Overtone refused or failed. Check pinned worker, stereo WAV and local FFmpeg for format conversion.");
        emit changed();
    }
signals:
    void changed();
private:
    std::function<bool()> admission_;
    QProcess process_;
    QTimer guard_;
    QElapsedTimer elapsed_;
    qint64 finishedMs_{-1};
    QString script_,powershell_,job_,cancel_,result_;
    QString status_{QStringLiteral("Select stereo WAV for diagnostic analysis (non-native formats require local FFmpeg).")};
    QByteArray pending_;
    bool available_{},busy_{},cancelling_{},review_{};
};
} // namespace rgsml::app
