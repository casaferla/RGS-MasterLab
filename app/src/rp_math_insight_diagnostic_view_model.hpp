#pragma once
// AH-03/AH-03R read-only diagnostic/contextual ViewModel for the 60
// IMPLEMENTABLE diagnostic carriers, 4 isolated recovery carriers and 11
// contextual carriers (DC-03/CA-01..CA-10). It never launches a repair,
// preview, export, consent, Undo/Redo or project mutation and never performs
// heavy analysis on the UI thread: native workers publish validated snapshots
// through publish_snapshot and product captures are immutable source snapshots.
#include "internal/ah_math_insight_presentation.hpp"
#include "internal/ah_math_insight_qml.hpp"
#include "internal/ah_math_insight_diagnostic_runner.hpp"
#include "internal/ah_math_insight_diagnostic_product.hpp"

#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>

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
    // Read-only native typed projection of real diagnostic observation work.
    // It uses the existing reducer (strict owner/sequence/transition guards)
    // and never carries repair, applied, consent or PCM authority.
    Q_PROPERTY(QVariantMap diagnosticProjection READ diagnostic_projection NOTIFY changed)
public:
    using SourceCaptureProvider = std::function<std::optional<
        ah_insight::diagnostic::ProductDiagnosticCapture>(
            const QString& schemaId, ah_insight::Id revision, QString& reason)>;
    using SourceCurrentChecker = std::function<bool(
        const ah_insight::diagnostic::ProductDiagnosticCapture&)>;

    explicit RpMathInsightDiagnosticViewModel(QObject* parent = nullptr)
        : QObject(parent) {}
    ~RpMathInsightDiagnosticViewModel() override {
        if (QThread::currentThread() == thread()) cancel_worker();
        else if (token_) token_->store(true, std::memory_order_release);
        runner_.cancel();
        runner_.cancel_and_join();
    }

    // Installs the real Product owner capture provider (main.cpp wires the
    // current M18/SOURCE owner and immutable RAW snapshot here). No provider
    // means explicit diagnostic starts are refused rather than faked.
    void set_product_source(SourceCaptureProvider provider,
        SourceCurrentChecker current) {
        if (QThread::currentThread() != thread()) return;
        captureProvider_ = std::move(provider);
        currentChecker_ = std::move(current);
    }

    [[nodiscard]] bool observation_only() const noexcept { return true; }

    // Typed catalog of 75 non-verified carriers: 60 native diagnostic, 4
    // isolated recovery and 11 explicit contextual (state, exact source
    // symbol, parameter specs and immutable asset paths).
    [[nodiscard]] QVariantList diagnostic_catalog() const {
        QVariantList out;
        const auto appendBinding = [&out](const ah_insight::DiagnosticBinding& binding,
            const char* carrierKind) {
            QVariantMap row;
            const auto id = QString::fromLatin1(binding.schema_id);
            row.insert(QStringLiteral("schemaId"), id);
            row.insert(QStringLiteral("carrierKind"), QString::fromLatin1(carrierKind));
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
        };
        for (const auto& binding : ah_insight::kDiagnosticBindings)
            appendBinding(binding, "diagnostic");
        for (const auto& binding : ah_insight::kRecoveryDiagnosticBindings)
            appendBinding(binding, "recovery_diagnostic");
        for (const char* id : ah_insight::kContextualBindingIds) {
            QVariantMap row;
            const auto schema = QString::fromLatin1(id);
            row.insert(QStringLiteral("schemaId"), schema);
            row.insert(QStringLiteral("carrierKind"), QStringLiteral("contextual"));
            row.insert(QStringLiteral("state"), QStringLiteral("contextual"));
            row.insert(QStringLiteral("sourceSymbol"),
                QStringLiteral("AH-03R explicit contextual contract (no event/detector/repair)"));
            row.insert(QStringLiteral("assetCompact"),
                QStringLiteral("qrc:/rgsml/autoheal/v2/") + schema +
                QStringLiteral("_413x168.svg"));
            row.insert(QStringLiteral("assetExtended"),
                QStringLiteral("qrc:/rgsml/autoheal/v2/") + schema +
                QStringLiteral("_511x326.svg"));
            row.insert(QStringLiteral("parameters"), QVariantList{});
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
        if (!message_.isEmpty()) return message_;
        if (!owner_key_) return QStringLiteral("Diagnostic: owner/project identity required");
        if (cancelled_) return QStringLiteral("Diagnostic: cancelled/stale");
        if (busy_) return QStringLiteral("Diagnostic: worker running");
        if (revision_) return QStringLiteral("Diagnostic %1: %2").arg(selected_,
            QString::fromLatin1(ah_insight::insight_state_name(state_)));
        return QStringLiteral("Diagnostic %1: no published result").arg(selected_);
    }
    [[nodiscard]] QVariantMap diagnostic_projection() const {
        QVariantMap out;
        if (QThread::currentThread() != thread()) return out;
        out.insert(QStringLiteral("live"), projectionLive_);
        if (!projectionOwned_) return out;
        out.insert(QStringLiteral("schemaId"),
            QString::fromStdString(projectionMapping_.diagram));
        out.insert(QStringLiteral("ownerKey"),
            QString::number(static_cast<qulonglong>(projectionOwner_.generation)) +
            QStringLiteral(":") +
            QString::number(static_cast<qulonglong>(projectionOwner_.run)));
        out.insert(QStringLiteral("revisionKey"),
            QString::number(static_cast<qulonglong>(projectionSequence_)));
        const auto appendEntry = [](const ah_insight::Entry& entry) {
            QVariantMap row;
            row.insert(QStringLiteral("instanceKey"),
                QString::number(static_cast<qulonglong>(entry.event.instance)));
            row.insert(QStringLiteral("sequenceKey"),
                QString::number(static_cast<qulonglong>(entry.event.sequence)));
            row.insert(QStringLiteral("schemaId"),
                QString::fromStdString(entry.event.mapping.diagram));
            row.insert(QStringLiteral("interventionCode"),
                QString::fromStdString(entry.event.mapping.intervention));
            row.insert(QStringLiteral("stage"),
                QString::fromLatin1(stage_name(entry.event.stage)));
            row.insert(QStringLiteral("active"),
                ah_insight::starts(entry.event.stage));
            return row;
        };
        QVariantList entries;
        for (const auto& entry : projection_.visible()) entries.push_back(appendEntry(entry));
        out.insert(QStringLiteral("entries"), entries);
        QVariantList trace;
        for (const auto& event : projection_.trace()) {
            QVariantMap row;
            row.insert(QStringLiteral("instanceKey"),
                QString::number(static_cast<qulonglong>(event.instance)));
            row.insert(QStringLiteral("sequenceKey"),
                QString::number(static_cast<qulonglong>(event.sequence)));
            row.insert(QStringLiteral("stage"), QString::fromLatin1(stage_name(event.stage)));
            trace.push_back(row);
        }
        out.insert(QStringLiteral("trace"), trace);
        return out;
    }

    // Selects only a schema already in the typed catalog; cancels any prior
    // worker token, invalidates owner/instance and clears the old projection.
    Q_INVOKABLE bool selectSchema(const QString& schemaId) {
        if (QThread::currentThread() != thread()) return false;
        const bool known = ah_insight::diagnostic_binding(schemaId.toStdString()) != nullptr ||
            ah_insight::recovery_binding(schemaId.toStdString()) != nullptr ||
            ah_insight::contextual_binding(schemaId.toStdString());
        if (!known) return false;
        cancel_worker();
        selected_ = schemaId;
        selection_.clear();
        revision_.reset();
        state_ = ah_insight::InsightState::unavailable;
        busy_ = false;
        cancelled_ = false;
        message_.clear();
        productCapture_.reset();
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
        message_.clear();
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
            discardProjectionInstance(snapshot.revision);
            busy_ = false;
            cancelled_ = true;
            emit changed();
            return false;
        }
        const bool accepted = selection_.select(snapshot);
        completeProjectionObservation(accepted);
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
        message_.clear();
        productCapture_.reset();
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
        message_.clear();
        productCapture_.reset();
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
        message_.clear();
        productCapture_.reset();
        emit changed();
    }

    // Explicit user start for the selected schema. Capture happens on the
    // owner thread; all PCM copying and analysis happen off the UI thread.
    Q_INVOKABLE bool runSelected() {
        if (QThread::currentThread() != thread()) return false;
        if (busy_) return false;
        if (selected_.isEmpty()) {
            message_ = QStringLiteral("Diagnostic: no schema selected");
            emit changed();
            return false;
        }
        if (!captureProvider_) {
            message_ = QStringLiteral("Diagnostic: Product source owner unavailable");
            emit changed();
            return false;
        }
        const ah_insight::Id requestRevision = ++productRevision_;
        QString reason;
        auto capture = captureProvider_(selected_, requestRevision, reason);
        if (!capture || !capture->valid()) {
            cancel_worker();
            selection_.clear();
            revision_.reset();
            state_ = ah_insight::InsightState::unavailable;
            cancelled_ = false;
            message_ = reason.isEmpty()
                ? QStringLiteral("Diagnostic: source capture unavailable")
                : QStringLiteral("Diagnostic: ") + reason;
            productCapture_.reset();
            emit changed();
            return false;
        }
        cancel_worker();
        selection_.clear();
        revision_.reset();
        state_ = ah_insight::InsightState::unavailable;
        owner_ = ah_insight::RunKey{capture->source_generation, capture->owner_epoch};
        owner_key_ = true;
        const ah_insight::Id instance = capture->request_revision;
        if (!beginWorker(instance, instance)) return false;
        beginProjectionObservation(ah_insight::RunKey{capture->source_generation,
            capture->request_revision}, instance, selected_);
        productCapture_ = *capture;
        message_.clear();
        cancelled_ = false;
        ah_insight::diagnostic::ProductDiagnosticJob job(
            selected_.toStdString(), owner_, instance, instance, *capture);
        auto buildStatus = std::make_shared<ah_insight::diagnostic::ProductDiagnosticBuildResult>();
        QPointer<RpMathInsightDiagnosticViewModel> guard(this);
        const auto started = runner_.start(owner_.generation, owner_.run,
            [job, buildStatus](const std::atomic<bool>* cancellation) {
                buildStatus->status = "Diagnostic cancelled";
                auto result = ah_insight::diagnostic::build_product_diagnostic(job, cancellation);
                *buildStatus = std::move(result);
                return buildStatus->snapshot;
            },
            [guard, buildStatus, instance](ah_insight::Id generation,
                ah_insight::Id run, std::optional<ah_insight::InsightSnapshot> snapshot) {
                const QString status = QString::fromStdString(buildStatus->status);
                if (!guard) return;
                QMetaObject::invokeMethod(guard.data(),
                    [guard, generation, run, instance,
                     snapshot = std::move(snapshot), status]() mutable {
                        if (!guard) return;
                        guard->completeProduct(generation, run, instance,
                            std::move(snapshot), status);
                    }, Qt::QueuedConnection);
            });
        if (!started) {
            completeProjectionObservation(false);
            cancel_worker();
            selection_.clear();
            revision_.reset();
            state_ = ah_insight::InsightState::unavailable;
            message_ = QStringLiteral("Diagnostic: worker start refused");
            productCapture_.reset();
            emit changed();
            return false;
        }
        return true;
    }

    // Owner-side check for source/owner/generation/selection changes during a
    // running job or before displaying a result. Late results are discarded.
    Q_INVOKABLE void refreshOwner() {
        if (QThread::currentThread() != thread()) return;
        if (!productCapture_ || !currentChecker_) return;
        if (!currentChecker_(*productCapture_)) {
            cancel_worker();
            runner_.cancel();
            selection_.clear();
            owner_key_ = false;
            revision_.reset();
            state_ = ah_insight::InsightState::unavailable;
            cancelled_ = true;
            message_ = QStringLiteral("Diagnostic: source/project changed - invalidated");
            productCapture_.reset();
            emit changed();
        }
    }

signals:
    void changed();

private:
    static const char* stage_name(ah_insight::Stage stage) noexcept {
        using ah_insight::Stage;
        switch (stage) {
        case Stage::observation_started: return "observation_started";
        case Stage::observation_significant: return "observation_significant";
        case Stage::observation_discarded: return "observation_discarded";
        case Stage::candidate_started: return "candidate_started";
        case Stage::candidate_rejected: return "candidate_rejected";
        case Stage::intervention_applied: return "intervention_applied";
        case Stage::verification_started: return "verification_started";
        case Stage::verification_significant: return "verification_significant";
        case Stage::verification_discarded: return "verification_discarded";
        case Stage::safety_suspended: return "safety_suspended";
        case Stage::review_veto_committed: return "review_veto_committed";
        case Stage::review_restore_committed: return "review_restore_committed";
        }
        return "unknown";
    }
    void beginProjectionObservation(ah_insight::RunKey owner,
        ah_insight::Id instance, const QString& schema) {
        projectionLive_ = false;
        projectionOwned_ = false;
        projectionMapping_ = ah_insight::Mapping{schema.toStdString(), {}};
        projectionOwner_ = owner;
        projectionInstance_ = instance;
        projectionSequence_ = 0;
        if (owner.generation == 0 || owner.run == 0 || instance == 0
                || schema.isEmpty())
            return;
        if (!projection_.begin(owner, {projectionMapping_})) return;
        const ah_insight::Event started{owner, 1, instance, projectionMapping_,
            ah_insight::Stage::observation_started, std::nullopt};
        if (!projection_.ingest(started)) return;
        projectionOwned_ = true;
        projectionLive_ = true;
        projectionSequence_ = 1;
    }
    void completeProjectionObservation(bool significant) {
        if (!projectionLive_) return;
        const ah_insight::Event finished{projectionOwner_, projectionSequence_ + 1,
            projectionInstance_, projectionMapping_,
            significant ? ah_insight::Stage::observation_significant
                        : ah_insight::Stage::observation_discarded,
            std::nullopt};
        if (projection_.ingest(finished))
            projectionSequence_ += 1;
        projectionLive_ = false;
    }
    void discardProjectionInstance(ah_insight::Id instance) {
        if (projectionLive_ && projectionInstance_ == instance)
            completeProjectionObservation(false);
    }
    void cancel_worker() {
        if (projectionLive_) completeProjectionObservation(false);
        if (token_) token_->store(true, std::memory_order_release);
        token_.reset();
        busy_ = false;
        runner_.cancel();
    }
    void completeProduct(ah_insight::Id generation, ah_insight::Id run,
        ah_insight::Id instance, std::optional<ah_insight::InsightSnapshot> snapshot,
        const QString& status) {
        if (QThread::currentThread() != thread()) return;
        const bool identityMatches = owner_key_ &&
            owner_.generation == generation && owner_.run == run &&
            instance_ == instance && revision_ && *revision_ == instance &&
            !cancelled_ && token_ && !token_->load(std::memory_order_acquire);
        if (!identityMatches) {
            // A completion from an old cancelled/superseded job must not
            // disturb a newer active owner job or its selected schema.
            if (busy_ && token_ && !cancelled_) return;
            discardProjectionInstance(instance);
            token_.reset();
            busy_ = false;
            cancelled_ = true;
            selection_.clear();
            revision_.reset();
            state_ = ah_insight::InsightState::unavailable;
            message_ = QStringLiteral("Diagnostic: stale result discarded");
            productCapture_.reset();
            emit changed();
            return;
        }
        const bool sourceCurrent = productCapture_ && currentChecker_ &&
            currentChecker_(*productCapture_);
        if (!sourceCurrent) {
            discardProjectionInstance(instance);
            token_.reset();
            busy_ = false;
            cancelled_ = true;
            selection_.clear();
            revision_.reset();
            state_ = ah_insight::InsightState::unavailable;
            message_ = QStringLiteral("Diagnostic: source/owner changed - late result discarded");
            productCapture_.reset();
            emit changed();
            return;
        }
        if (snapshot) {
            const bool accepted = publishSnapshot(*snapshot);
            if (!accepted) {
                message_ = QStringLiteral("Diagnostic: result refused by validation");
                productCapture_.reset();
                emit changed();
                return;
            }
            message_.clear();
            productCapture_.reset();
            emit changed();
            return;
        }
        discardProjectionInstance(instance);
        token_.reset();
        busy_ = false;
        cancelled_ = false;
        selection_.clear();
        revision_.reset();
        state_ = ah_insight::InsightState::unavailable;
        message_ = status.isEmpty() ? QStringLiteral("Diagnostic: no result") : status;
        productCapture_.reset();
        emit changed();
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
    QString message_;
    SourceCaptureProvider captureProvider_;
    SourceCurrentChecker currentChecker_;
    std::optional<ah_insight::diagnostic::ProductDiagnosticCapture> productCapture_;
    ah_insight::diagnostic::DiagnosticJobRunner runner_;
    ah_insight::Id productRevision_{};
    ah_insight::Projection projection_;
    ah_insight::Mapping projectionMapping_{};
    ah_insight::RunKey projectionOwner_{};
    ah_insight::Id projectionInstance_{};
    ah_insight::Id projectionSequence_{};
    bool projectionOwned_{};
    bool projectionLive_{};
};

} // namespace rgsml::app
