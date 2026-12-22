#pragma once
// AH-03 read-only diagnostic ViewModel for the 60 IMPLEMENTABLE Math
// Insight schemas. It never launches a repair, preview, export, consent,
// Undo/Redo or project mutation and never performs heavy analysis on the UI
// thread: native workers publish validated snapshots through publish_snapshot.
#include "internal/ah_math_insight_presentation.hpp"
#include "internal/ah_math_insight_qml.hpp"

#include <QObject>
#include <QString>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>
#include <memory>
#include <optional>

namespace rgsml::app {

class RpMathInsightDiagnosticViewModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList diagnosticCatalog READ diagnostic_catalog CONSTANT)
    Q_PROPERTY(QVariantMap diagnosticSnapshot READ diagnostic_snapshot NOTIFY changed)
    Q_PROPERTY(QString diagnosticSchemaId READ diagnostic_schema_id NOTIFY changed)
    Q_PROPERTY(QString revisionKey READ revision_key NOTIFY changed)
    Q_PROPERTY(QString statusText READ status_text NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canCancel READ can_cancel NOTIFY changed)
    Q_PROPERTY(bool observationOnly READ observation_only CONSTANT)
public:
    explicit RpMathInsightDiagnosticViewModel(QObject* parent = nullptr)
        : QObject(parent) {}
    ~RpMathInsightDiagnosticViewModel() override { cancel(); }

    [[nodiscard]] bool observation_only() const noexcept { return true; }

    // Typed catalog of all 60 native diagnostic associations (state, exact
    // source symbol, parameter specs and immutable asset paths).
    [[nodiscard]] QVariantList diagnostic_catalog() const {
        QVariantList out;
        for (const auto& binding : ah_insight::kDiagnosticBindings) {
            QVariantMap row;
            const auto id = QString::fromLatin1(binding.schema_id);
            row.insert(QStringLiteral("schemaId"), id);
            row.insert(QStringLiteral("state"), QString::fromLatin1(
                ah_insight::insight_state_name(binding.state)));
            row.insert(QStringLiteral("sourceSymbol"),
                QString::fromLatin1(binding.source_symbol));
            row.insert(QStringLiteral("assetCompact"),
                QStringLiteral("qrc:/rgsml/autoheal/v2/") + id +
                QStringLiteral("_413x168.svg"));
            row.insert(QStringLiteral("assetExtended"),
                QStringLiteral("qrc:/rgsml/autoheal/v2/") + id +
                QStringLiteral("_511x326.svg"));
            QVariantList params;
            for (std::size_t i = 0; i < binding.parameter_count; ++i) {
                QVariantMap p;
                p.insert(QStringLiteral("name"),
                    QString::fromLatin1(binding.parameters[i].name));
                p.insert(QStringLiteral("unit"),
                    QString::fromLatin1(ah_insight::parameter_unit_name(
                        binding.parameters[i].unit)));
                params.push_back(p);
            }
            row.insert(QStringLiteral("parameters"), params);
            out.push_back(row);
        }
        return out;
    }

    [[nodiscard]] QString diagnostic_schema_id() const {
        return QThread::currentThread() == thread() ? selected_ : QString{};
    }
    [[nodiscard]] QString revision_key() const {
        if (QThread::currentThread() != thread()) return {};
        return revision_ ? QString::number(static_cast<qulonglong>(*revision_)) : QString{};
    }
    [[nodiscard]] bool busy() const {
        return QThread::currentThread() == thread() && busy_;
    }
    [[nodiscard]] bool can_cancel() const {
        return QThread::currentThread() == thread() && busy_ && token_ && !cancelled_;
    }
    [[nodiscard]] QVariantMap diagnostic_snapshot() const {
        if (QThread::currentThread() != thread()) return {};
        std::optional<ah_insight::InsightSnapshot> current;
        if (!selection_.current(current) || !current ||
            current->schema_id != selected_.toStdString()) return {};
        return ah_insight::insight_snapshot_to_qml(*current);
    }
    [[nodiscard]] QString status_text() const {
        if (QThread::currentThread() != thread()) return {};
        if (selected_.isEmpty()) return QStringLiteral("Diagnostic: no schema selected");
        if (!owner_key_) return QStringLiteral("Diagnostic: owner/project identity required");
        if (cancelled_) return QStringLiteral("Diagnostic: cancelled/stale");
        if (busy_) return QStringLiteral("Diagnostic: worker running");
        if (revision_) return QStringLiteral("Diagnostic %1: %2").arg(selected_,
            QString::fromLatin1(ah_insight::insight_state_name(state_)));
        return QStringLiteral("Diagnostic %1: no published result").arg(selected_);
    }

    // Selects only a schema already in the typed catalog; cancels any prior
    // worker token, invalidates owner/instance and clears the old projection.
    Q_INVOKABLE bool selectSchema(const QString& schemaId) {
        if (QThread::currentThread() != thread()) return false;
        bool known = false;
        for (const auto& binding : ah_insight::kDiagnosticBindings)
            if (schemaId == QString::fromLatin1(binding.schema_id)) { known = true; break; }
        if (!known) return false;
        cancel_worker();
        selected_ = schemaId;
        selection_.clear();
        revision_.reset();
        state_ = ah_insight::InsightState::unavailable;
        busy_ = false;
        cancelled_ = false;
        emit changed();
        return true;
    }

    // Binds the diagnostic request to the real project/source owner/epoch.
    // A generation or epoch change invalidates previous results and workers.
    Q_INVOKABLE bool bindOwner(quint64 generation, quint64 epoch) {
        if (QThread::currentThread() != thread() || generation == 0 || epoch == 0) return false;
        if (owner_key_ && (generation != owner_.generation || epoch != owner_.run)) {
            cancel_worker();
            selection_.clear();
            revision_.reset();
            state_ = ah_insight::InsightState::unavailable;
        }
        owner_ = ah_insight::RunKey{generation, epoch};
        owner_key_ = true;
        cancelled_ = false;
        emit changed();
        return true;
    }

    // Called by the owner before handing the request to a worker thread.
    [[nodiscard]] std::shared_ptr<std::atomic<bool>> beginWorker(
        ah_insight::Id instance, ah_insight::Id revision) {
        if (QThread::currentThread() != thread() || selected_.isEmpty() || !owner_key_ ||
            instance == 0 || revision == 0) return {};
        cancel_worker();
        token_ = std::make_shared<std::atomic<bool>>(false);
        instance_ = instance;
        revision_ = revision;
        busy_ = true;
        cancelled_ = false;
        emit changed();
        return token_;
    }

    // Worker results are published only on the owner thread and only if the
    // exact selected schema, owner, instance, revision and cancellation
    // generation are still current; stale/revoked results are discarded.
    [[nodiscard]] bool publishSnapshot(const ah_insight::InsightSnapshot& snapshot) {
        if (QThread::currentThread() != thread()) return false;
        if (!owner_key_ || snapshot.schema_id != selected_.toStdString() ||
            snapshot.owner != owner_ || snapshot.instance != instance_ ||
            !revision_ || snapshot.revision != *revision_ ||
            (token_ && token_->load(std::memory_order_acquire)) || cancelled_) {
            busy_ = false;
            cancelled_ = true;
            emit changed();
            return false;
        }
        const bool accepted = selection_.select(snapshot);
        busy_ = false;
        cancelled_ = !accepted;
        state_ = accepted ? snapshot.state : ah_insight::InsightState::unavailable;
        emit changed();
        return accepted;
    }

    Q_INVOKABLE void cancel() {
        if (QThread::currentThread() != thread()) return;
        cancel_worker();
        selection_.clear();
        revision_.reset();
        state_ = ah_insight::InsightState::unavailable;
        emit changed();
    }

    Q_INVOKABLE void revoke() {
        if (QThread::currentThread() != thread()) return;
        cancel_worker();
        if (owner_key_) selection_.revoke(owner_);
        else selection_.clear();
        revision_.reset();
        state_ = ah_insight::InsightState::unavailable;
        cancelled_ = true;
        emit changed();
    }

    // Project change / source replacement / owner reset.
    Q_INVOKABLE void invalidateProject() {
        if (QThread::currentThread() != thread()) return;
        cancel_worker();
        selection_.clear();
        owner_key_ = false;
        revision_.reset();
        state_ = ah_insight::InsightState::unavailable;
        cancelled_ = true;
        emit changed();
    }

signals:
    void changed();

private:
    void cancel_worker() {
        if (token_) token_->store(true, std::memory_order_release);
        token_.reset();
        busy_ = false;
    }
    QString selected_;
    ah_insight::RunKey owner_{};
    bool owner_key_{};
    ah_insight::Id instance_{};
    std::optional<ah_insight::Id> revision_;
    ah_insight::InsightSelection selection_;
    ah_insight::InsightState state_{ah_insight::InsightState::unavailable};
    std::shared_ptr<std::atomic<bool>> token_;
    bool busy_{};
    bool cancelled_{};
};

} // namespace rgsml::app
