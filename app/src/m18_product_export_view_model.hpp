#pragma once
// M18 Product UI adapter. QML can only request the Product-owned action;
// it cannot mint consent tickets, mutate verified PCM or publish a WAV.
#include "internal/m18_private_product_export_action.hpp"
#include <QObject>
#include <atomic>
#include <memory>
#include <utility>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <cstdint>

namespace rgsml::app {
class M18ProductExportViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool canExport READ can_export NOTIFY changed)
    Q_PROPERTY(QString exportReadinessReason READ export_readiness_reason NOTIFY changed)
    Q_PROPERTY(bool canCancel READ can_cancel NOTIFY changed)
    Q_PROPERTY(bool canAcknowledge READ can_acknowledge NOTIFY changed)
    Q_PROPERTY(bool exportInProgress READ export_in_progress NOTIFY changed)
    Q_PROPERTY(double encodedProgress READ encoded_progress NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)
    Q_PROPERTY(QString errorText READ error_text NOTIFY changed)
    // M23 read-only, sanitized failure code. Never authorizes export.
    Q_PROPERTY(QString diagnosticSummary READ diagnostic_summary NOTIFY changed)
    Q_PROPERTY(QString verifiedSha256 READ verified_sha256 NOTIFY changed)
    Q_PROPERTY(qulonglong verifiedBytes READ verified_bytes NOTIFY changed)
public:
    using Action=internal::M18PrivateProductExportAction;
    using Controllers=internal::M18ProductCompleteBinding::Controllers;
    explicit M18ProductExportViewModel(Action& action,Controllers controllers,
        QObject* parent=nullptr);

    [[nodiscard]] bool can_export() const;
    // Internal composition only; never supplied by QML or project data.
    void bind_rp_intervention_activity(std::shared_ptr<const std::atomic<bool>> activity) {
        if(owner_thread())rpInterventionActivity_=std::move(activity);
    }
    void bind_rp_diagnostic_activity(std::shared_ptr<const std::atomic<bool>> activity) {
        if(owner_thread())rpDiagnosticActivity_=std::move(activity);
    }
    [[nodiscard]] QString export_readiness_reason() const;
    [[nodiscard]] bool can_cancel() const;
    [[nodiscard]] bool can_acknowledge() const;
    [[nodiscard]] bool export_in_progress() const;
    [[nodiscard]] double encoded_progress() const;
    [[nodiscard]] QString status_text() const;
    [[nodiscard]] QString error_text() const;
    [[nodiscard]] QString diagnostic_summary() const;
    [[nodiscard]] QString verified_sha256() const;
    [[nodiscard]] qulonglong verified_bytes() const;

    // User must explicitly choose a destination and PCM24/Float32.
    // Format is NOT a second sonic stage: accepted M17 Ceiling is immutable.
    Q_INVOKABLE bool beginExport(const QUrl& destination,int formatIndex);
    Q_INVOKABLE void cancelExport();
    Q_INVOKABLE bool acknowledgeExport();
    // Copy only a VERIFIED_DELIVERED readback receipt; no paths/secrets.
    Q_INVOKABLE bool copyVerifiedSha256();
    Q_INVOKABLE void refresh();
signals:
    void changed();
private:
    std::shared_ptr<const std::atomic<bool>> rpDiagnosticActivity_;
    std::shared_ptr<const std::atomic<bool>> rpInterventionActivity_;
    [[nodiscard]] bool rp_diagnostic_active()const noexcept {
        return (rpDiagnosticActivity_&&rpDiagnosticActivity_->load(std::memory_order_acquire))||
            (rpInterventionActivity_&&rpInterventionActivity_->load(std::memory_order_acquire));
    }
    void poll();
    [[nodiscard]] bool owner_thread() const noexcept;
    Action* action_;
    Controllers controllers_;
    QTimer pollTimer_;
    QString lastError_;
};
} // namespace rgsml::app
