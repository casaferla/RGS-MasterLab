#pragma once

// Qt value conversion for the presentation-only AH-02 Math Insight snapshot.
// No adjacent object is mutable here; no DSP, transport or project authority.
#include "ah_math_insight_presentation.hpp"

#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace rgsml::app::ah_insight {

[[nodiscard]] inline QVariantMap insight_snapshot_to_qml(const InsightSnapshot& snapshot) {
    QVariantMap map;
    map.insert(QStringLiteral("schemaId"), QString::fromStdString(snapshot.schema_id));
    map.insert(QStringLiteral("diagramId"), QString::fromStdString(snapshot.mapping.diagram));
    map.insert(QStringLiteral("interventionCode"),
        QString::fromStdString(snapshot.mapping.intervention));
    map.insert(QStringLiteral("ownerKey"),
        QString::number(static_cast<qulonglong>(snapshot.owner.generation)) + QStringLiteral(":") +
        QString::number(static_cast<qulonglong>(snapshot.owner.run)));
    map.insert(QStringLiteral("instanceKey"),
        QString::number(static_cast<qulonglong>(snapshot.instance)));
    map.insert(QStringLiteral("revisionKey"),
        QString::number(static_cast<qulonglong>(snapshot.revision)));
    map.insert(QStringLiteral("state"), QString::fromLatin1(insight_state_name(snapshot.state)));
    map.insert(QStringLiteral("repairApplied"), snapshot.repair_applied);
    map.insert(QStringLiteral("committedRepair"),
        snapshot.state == InsightState::applied && snapshot.repair_applied);
    map.insert(QStringLiteral("observationOnly"), snapshot.state != InsightState::applied);
    map.insert(QStringLiteral("stale"), snapshot.stale);
    map.insert(QStringLiteral("sourceSymbol"), QString::fromStdString(snapshot.source_symbol));
    map.insert(QStringLiteral("status"), QString::fromStdString(snapshot.status));
    if (snapshot.interval) {
        QVariantMap interval;
        interval.insert(QStringLiteral("first"),
            static_cast<qulonglong>(snapshot.interval->first));
        interval.insert(QStringLiteral("end"),
            static_cast<qulonglong>(snapshot.interval->end));
        interval.insert(QStringLiteral("channelMask"),
            static_cast<qulonglong>(snapshot.interval->channel_mask));
        map.insert(QStringLiteral("interval"), interval);
    }
    QVariantList parameters;
    parameters.reserve(static_cast<int>(snapshot.parameters.size()));
    for (const auto& parameter : snapshot.parameters) {
        QVariantMap row;
        row.insert(QStringLiteral("name"), QString::fromStdString(parameter.name));
        row.insert(QStringLiteral("channel"), QString::fromStdString(parameter.channel));
        row.insert(QStringLiteral("value"), parameter.value);
        row.insert(QStringLiteral("unit"),
            QString::fromLatin1(parameter_unit_name(parameter.unit)));
        row.insert(QStringLiteral("finite"), parameter.finite);
        parameters.push_back(row);
    }
    map.insert(QStringLiteral("parameters"), parameters);
    const auto summary = summarize_snapshot(snapshot);
    map.insert(QStringLiteral("diagramAsset"), QString::fromStdString(summary.diagram_asset));
    map.insert(QStringLiteral("headline"), QString::fromStdString(summary.headline));
    map.insert(QStringLiteral("parametersText"), QString::fromStdString(summary.parameters_text));
    map.insert(QStringLiteral("diagramAvailable"), summary.diagram_available);
    const bool diagnostic = diagnostic_binding(snapshot.schema_id) != nullptr;
    map.insert(QStringLiteral("diagnosticOnly"), diagnostic && snapshot.state != InsightState::applied);
    const char* origin = "observation";
    if (snapshot.state == InsightState::diagnostic_hypothesis) origin = "diagnostic_hypothesis";
    else if (snapshot.state == InsightState::diagnostic_simulation) origin = "diagnostic_simulation";
    else if (snapshot.state == InsightState::proposed) origin = "proposal";
    else if (snapshot.state == InsightState::review_only) origin = "review";
    else if (snapshot.state == InsightState::applied) origin = "committed_intervention";
    map.insert(QStringLiteral("originKind"), QString::fromLatin1(origin));
    if (verified_binding(snapshot.schema_id) || diagnostic_binding(snapshot.schema_id)) {
        const auto id = QString::fromStdString(snapshot.schema_id);
        map.insert(QStringLiteral("assetCompact"),
            QStringLiteral("qrc:/rgsml/autoheal/v2/") + id + QStringLiteral("_413x168.svg"));
        map.insert(QStringLiteral("assetExtended"),
            QStringLiteral("qrc:/rgsml/autoheal/v2/") + id + QStringLiteral("_511x326.svg"));
    }
    return map;
}

} // namespace rgsml::app::ah_insight
