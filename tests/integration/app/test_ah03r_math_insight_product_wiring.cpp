// AH-03R Qt/Windows real application-path wiring test for CI714.
// Instantiates RpMathInsightDiagnosticViewModel with real audio::AudioBuffer
// captures and exercises catalog selection, explicit worker run, real DC-04/
// contextual/CL-16 results, cancellation, stale/owner change and refusal of
// fabricated premises. No repair/PCM/project mutation.
#include "../../../app/src/rp_math_insight_diagnostic_view_model.hpp"

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/core/resource_reference.hpp>

#include <QSet>
#include <QSignalSpy>
#include <QtTest/QtTest>
#include <atomic>
#include <cmath>
#include <memory>

using rgsml::app::RpMathInsightDiagnosticViewModel;
using rgsml::app::ah_insight::diagnostic::ProductDiagnosticCapture;

namespace {
std::shared_ptr<rgsml::audio::AudioBuffer> make_buffer(std::size_t frames,
    double fill) {
    auto rate = rgsml::core::SampleRate::create(48000);
    Q_ASSERT(rate.has_value());
    auto format = rgsml::audio::AudioFormat::create(*rate.value(),
        rgsml::audio::ChannelLayout::MONO_C);
    Q_ASSERT(format.has_value());
    auto count = rgsml::core::FrameCount::create(static_cast<std::int64_t>(frames));
    Q_ASSERT(count.has_value());
    auto buffer = rgsml::audio::AudioBuffer::create(*format.value(),
        rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        rgsml::core::FrameIndex{0}, *count.value());
    Q_ASSERT(buffer.has_value());
    auto owned = std::make_shared<rgsml::audio::AudioBuffer>(std::move(*buffer.value()));
    auto view = owned->mutable_view();
    auto channel = view.channel(0);
    Q_ASSERT(channel.has_value());
    for (auto& sample : *channel.value()) sample = fill;
    return owned;
}
ProductDiagnosticCapture capture_from(const std::shared_ptr<rgsml::audio::AudioBuffer>& buffer,
    std::uint64_t revision, std::uint64_t generation = 3, std::uint64_t epoch = 7) {
    auto reference = rgsml::core::ResourceReference::create(
        "rgsml.test.source", "/private/ah03r-fixture.wav", true, false);
    Q_ASSERT(reference.has_value());
    auto view = buffer->view();
    const auto range = view.absolute_range();
    return ProductDiagnosticCapture{buffer, view, *reference.value(), 11, epoch,
        generation, revision, range, range};
}
} // namespace

class Ah03rMathInsightProductTests final : public QObject {
    Q_OBJECT
private slots:
    void catalogAndRealProductResults() {
        auto buffer = make_buffer(128, 0.125);
        auto reference = rgsml::core::ResourceReference::create(
            "rgsml.test.source", "/private/ah03r-fixture.wav", true, false);
        QVERIFY(reference.has_value());
        std::atomic<bool> current{true};
        RpMathInsightDiagnosticViewModel model;
        model.set_product_source(
            [&](const QString&, rgsml::app::ah_insight::Id revision, QString&) {
                return std::optional<ProductDiagnosticCapture>{
                    capture_from(buffer, revision)};
            },
            [&](const ProductDiagnosticCapture&) { return current.load(); });
        const auto catalog = model.diagnostic_catalog();
        QCOMPARE(catalog.size(), 75);
        QSet<QString> ids;
        for (const auto& row : catalog)
            ids.insert(row.toMap().value(QStringLiteral("schemaId")).toString());
        QCOMPARE(ids.size(), 75);
        QVERIFY(ids.contains(QStringLiteral("DC-04")));
        QVERIFY(ids.contains(QStringLiteral("DC-10")));
        QVERIFY(ids.contains(QStringLiteral("CL-16")));
        QVERIFY(ids.contains(QStringLiteral("CA-10")));
        QVERIFY(!model.selectSchema(QStringLiteral("UNKNOWN-99")));
        QVERIFY(model.selectSchema(QStringLiteral("DC-04")));
        QVERIFY(model.runSelected());
        QTRY_VERIFY_WITH_TIMEOUT(!model.busy(), 5000);
        const auto dc = model.diagnostic_snapshot();
        QCOMPARE(dc.value(QStringLiteral("schemaId")).toString(), QStringLiteral("DC-04"));
        QCOMPARE(dc.value(QStringLiteral("state")).toString(),
            QStringLiteral("observation_ready"));
        QVERIFY(dc.value(QStringLiteral("diagnosticOnly")).toBool());
        const auto params = dc.value(QStringLiteral("parameters")).toList();
        QVERIFY(!params.isEmpty());
        bool meanFound = false;
        for (const auto& p : params) {
            const auto row = p.toMap();
            if (row.value(QStringLiteral("name")).toString() == QStringLiteral("mean_fs")) {
                QVERIFY(std::abs(row.value(QStringLiteral("value")).toDouble() - 0.125) < 1e-12);
                meanFound = true;
            }
        }
        QVERIFY(meanFound);
        // The existing typed reducer receives real observation worker events.
        const auto projection = model.diagnostic_projection();
        QCOMPARE(projection.value(QStringLiteral("schemaId")).toString(),
            QStringLiteral("DC-04"));
        QVERIFY(!projection.value(QStringLiteral("live")).toBool());
        const auto entries = projection.value(QStringLiteral("entries")).toList();
        QCOMPARE(entries.size(), 1);
        const auto entry = entries.front().toMap();
        QCOMPARE(entry.value(QStringLiteral("schemaId")).toString(),
            QStringLiteral("DC-04"));
        QCOMPARE(entry.value(QStringLiteral("stage")).toString(),
            QStringLiteral("observation_significant"));
        QVERIFY(entry.value(QStringLiteral("interventionCode")).toString().isEmpty());
        QVERIFY(!entry.value(QStringLiteral("active")).toBool());
        QVERIFY(!projection.value(QStringLiteral("trace")).toList().isEmpty());
        QCOMPARE(projection.value(QStringLiteral("trace")).toList().size(), 2);
        QCOMPARE(projection.value(QStringLiteral("trace")).toList().front()
                .toMap().value(QStringLiteral("stage")).toString(),
            QStringLiteral("observation_started"));

        // Contextual carrier uses the real source owner/interval, zero fake values.
        QVERIFY(model.selectSchema(QStringLiteral("CA-03")));
        QVERIFY(model.runSelected());
        QTRY_VERIFY_WITH_TIMEOUT(!model.busy(), 5000);
        const auto ca = model.diagnostic_snapshot();
        QCOMPARE(ca.value(QStringLiteral("schemaId")).toString(), QStringLiteral("CA-03"));
        QCOMPARE(ca.value(QStringLiteral("state")).toString(), QStringLiteral("contextual"));
        QCOMPARE(ca.value(QStringLiteral("parameters")).toList().size(), 0);
        QCOMPARE(model.diagnostic_catalog().size(), 75);

        // A reference carrier requiring explicit study premises withholds, never
        // fabricates parameters or a snapshot.
        QVERIFY(model.selectSchema(QStringLiteral("DC-10")));
        QVERIFY(model.runSelected());
        QTRY_VERIFY_WITH_TIMEOUT(!model.busy(), 5000);
        QVERIFY(model.diagnostic_snapshot().isEmpty());
        QVERIFY(model.status_text().contains(QStringLiteral("explicit study premises")));

        // CL-16 materialized source geometry carries the real frame count.
        QVERIFY(model.selectSchema(QStringLiteral("CL-16")));
        QVERIFY(model.runSelected());
        QTRY_VERIFY_WITH_TIMEOUT(!model.busy(), 5000);
        const auto cl16 = model.diagnostic_snapshot();
        QCOMPARE(cl16.value(QStringLiteral("schemaId")).toString(), QStringLiteral("CL-16"));
        bool framesFound = false;
        for (const auto& p : cl16.value(QStringLiteral("parameters")).toList()) {
            const auto row = p.toMap();
            if (row.value(QStringLiteral("name")).toString() == QStringLiteral("effective_frames")) {
                QVERIFY(row.value(QStringLiteral("value")).toDouble() == 128.0);
                framesFound = true;
            }
        }
        QVERIFY(framesFound);
    }

    void ownerChangeInvalidatesAndDiscardsLateResult() {
        auto buffer = make_buffer(4096, 0.25);
        std::atomic<bool> current{true};
        RpMathInsightDiagnosticViewModel model;
        model.set_product_source(
            [&](const QString&, rgsml::app::ah_insight::Id revision, QString&) {
                return std::optional<ProductDiagnosticCapture>{
                    capture_from(buffer, revision)};
            },
            [&](const ProductDiagnosticCapture&) { return current.load(); });
        QVERIFY(model.selectSchema(QStringLiteral("DC-04")));
        QVERIFY(model.runSelected());
        current.store(false);
        model.refreshOwner();
        QTRY_VERIFY_WITH_TIMEOUT(!model.busy(), 5000);
        QVERIFY(model.diagnostic_snapshot().isEmpty());
        const auto discardedProjection = model.diagnostic_projection();
        QVERIFY(!discardedProjection.value(QStringLiteral("live")).toBool());
        QVERIFY(discardedProjection.value(QStringLiteral("entries")).toList().isEmpty());
        const auto discardedTrace = discardedProjection.value(QStringLiteral("trace")).toList();
        QVERIFY(!discardedTrace.isEmpty());
        QCOMPARE(discardedTrace.back().toMap().value(QStringLiteral("stage")).toString(),
            QStringLiteral("observation_discarded"));
        QVERIFY(model.status_text().contains(QStringLiteral("invalidated")) ||
            model.status_text().contains(QStringLiteral("discarded")) ||
            model.status_text().contains(QStringLiteral("stale")));
        // A subsequent selection after owner reset has no bound owner until a
        // new explicit run recaptures.
        QVERIFY(model.selectSchema(QStringLiteral("DC-04")));
        QTRY_VERIFY_WITH_TIMEOUT(model.status_text().contains(QStringLiteral("owner/project")), 2000);
        // Cancellation and revoke clear any current published snapshot.
        current.store(true);
        QVERIFY(model.runSelected());
        QTRY_VERIFY_WITH_TIMEOUT(!model.busy(), 5000);
        QVERIFY(!model.diagnostic_snapshot().isEmpty());
        model.revoke();
        QVERIFY(model.diagnostic_snapshot().isEmpty());
        model.invalidateProject();
        QVERIFY(model.diagnostic_snapshot().isEmpty());
    }

    void missingSourceAndForgedPremisesRefused() {
        RpMathInsightDiagnosticViewModel model;
        model.set_product_source(
            [](const QString&, rgsml::app::ah_insight::Id, QString& reason) {
                reason = QStringLiteral("RAW source snapshot not retained/current");
                return std::optional<ProductDiagnosticCapture>{};
            },
            [](const ProductDiagnosticCapture&) { return false; });
        QVERIFY(model.selectSchema(QStringLiteral("DC-04")));
        QVERIFY(!model.runSelected());
        QVERIFY(model.status_text().contains(QStringLiteral("RAW source")));
        QVERIFY(model.diagnostic_snapshot().isEmpty());
        // Selection and owner validation boundary.
        QVERIFY(model.selectSchema(QStringLiteral("DC-03")));
        QVERIFY(!model.bindOwner(0, 1));
        QVERIFY(!model.bindOwner(1, 0));
        QVERIFY(model.bindOwner(1, 1));
        model.cancel();
        model.revoke();
        model.invalidateProject();
        QVERIFY(model.observation_only());
    }
};

QTEST_MAIN(Ah03rMathInsightProductTests)
#include "test_ah03r_math_insight_product_wiring.moc"
