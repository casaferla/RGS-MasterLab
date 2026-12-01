#pragma once
#include "l3_m08_native_gold_proximity.hpp"
#include <QVariant>
#include <QVariantMap>
#include <QVariantList>

namespace rgsml::app::l3_automatch {
// Independently measured native evidence only. Preserve the five fixed
// UI positions and accepted Amounts even when a domain is not requested.
// A missing measurement is never represented by a numerical zero.
template<class Measured>
[[nodiscard]] inline QVariantList measured_ui_reporting(
    const m08_frozen::AmountConfig& amount,const Measured& measured) {
    using C=m08_frozen::GlobalCompleteness;
    if(!measured.canonical_population_current)return {};
    const auto total=m08_frozen::report_requested_domains(measured.domains);
    if(total.completeness==C::invalid_evidence||total.completeness==C::no_requested_domains)return {};
    double sum=0.0;
    unsigned requestedCount=0U;
    QVariantList result;
    for(std::size_t d=0;d<4;++d) {
        const auto& report=measured.domains[d];
        const double target=m08_frozen::effective_amount(amount,d).rounded;
        if(report.requested){sum+=target;++requestedCount;}
        const bool available=report.requested&&report.proximity.comparable();
        QVariantMap row{
            {QStringLiteral("requested"),100.0*amount.domains[d]},
            {QStringLiteral("target"),100.0*target},
            {QStringLiteral("available"),available}};
        if(available)row.insert(QStringLiteral("achieved"),100.0*(*report.proximity.raw));
        result.append(row);
    }
    const bool totalAvailable=total.completeness==C::complete&&total.conditional_comparable_proximity.has_value();
    QVariantMap global{
        {QStringLiteral("requested"),100.0*amount.global},
        {QStringLiteral("target"),requestedCount?100.0*sum/static_cast<double>(requestedCount):0.0},
        {QStringLiteral("available"),totalAvailable},
        {QStringLiteral("requestedDomainCount"),requestedCount}};
    if(totalAvailable)global.insert(QStringLiteral("achieved"),100.0*(*total.conditional_comparable_proximity));
    result.prepend(global);
    return result;
}
} // namespace rgsml::app::l3_automatch
