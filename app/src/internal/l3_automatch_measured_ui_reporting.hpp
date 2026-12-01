#pragma once
#include "l3_m08_native_gold_proximity.hpp"
#include <QVariant>
#include <QVariantMap>
#include <QVariantList>

namespace rgsml::app::l3_automatch {
// Shared presentation of independently measured native evidence. The caller
// must establish owner/currentness and numerical PASS before admitting it.
// Keep the existing five-field all-comparable UI contract: an absent or
// unrequested domain is not a measured zero, nor a fabricated global score.
template<class Measured>
[[nodiscard]] inline QVariantList measured_ui_reporting(
    const m08_frozen::AmountConfig& amount,const Measured& measured) {
    if(!measured.canonical_population_current)return {};
    const auto total=m08_frozen::report_requested_domains(measured.domains);
    if(total.completeness!=m08_frozen::GlobalCompleteness::complete||
       !total.conditional_comparable_proximity)return {};
    double sum=0.0;
    QVariantList result;
    for(std::size_t d=0;d<4;++d) {
        const auto& report=measured.domains[d];
        if(!report.requested||!report.proximity.comparable())return {};
        const double target=m08_frozen::effective_amount(amount,d).rounded;
        sum+=target;
        result.append(QVariantMap{
            {QStringLiteral("requested"),100.0*amount.domains[d]},
            {QStringLiteral("target"),100.0*target},
            {QStringLiteral("achieved"),100.0*(*report.proximity.raw)}});
    }
    result.prepend(QVariantMap{
        {QStringLiteral("requested"),100.0*amount.global},
        {QStringLiteral("target"),100.0*sum/4.0},
        {QStringLiteral("achieved"),100.0*(*total.conditional_comparable_proximity)}});
    return result;
}
} // namespace rgsml::app::l3_automatch
