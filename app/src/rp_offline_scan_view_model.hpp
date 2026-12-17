#pragma once
#include "internal/rp_offline_diagnostic_scan.hpp"
#include <QObject>
#include <QString>

namespace rgsml::app {
// Explicit user launch of a descriptive two-stage scan only.
class RpOfflineScanViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canStart READ can_start NOTIFY changed)
    Q_PROPERTY(bool canCancel READ can_cancel NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)
public:
    using Scan=internal::RpOfflineDiagnosticScan;
    explicit RpOfflineScanViewModel(Scan& scan,QObject* parent=nullptr)
        :QObject(parent),scan_(scan){}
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
        case S::idle:return QStringLiteral("Offline scan: DC + initial hum window");
        case S::dc_running:return QStringLiteral("Offline scan: measuring full RAW DC");
        case S::hum_running:return QStringLiteral("Offline scan: measuring initial PREPARED window");
        case S::observed:return QStringLiteral("Observations only - no correction");
        case S::cancelling:return QStringLiteral("Offline scan: draining workers");
        case S::cancelled:return QStringLiteral("Offline scan: cleared");
        case S::stale:return QStringLiteral("Offline scan: source or admission changed");
        case S::refused:return QStringLiteral("Offline scan: support or resources refused");
        case S::failed:return QStringLiteral("Offline scan: observation failed");
        }
        return {};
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
        const auto status=status_text();
        const bool b=busy(),startable=can_start(),cancellable=can_cancel();
        if(status==lastStatus_&&b==lastBusy_&&startable==lastStart_&&cancellable==lastCancel_)return;
        lastStatus_=status;lastBusy_=b;lastStart_=startable;lastCancel_=cancellable;emit changed();
    }
signals:
    void changed();
private:
    Scan& scan_;
    QString lastStatus_;
    bool lastBusy_{},lastStart_{},lastCancel_{};
};
}
