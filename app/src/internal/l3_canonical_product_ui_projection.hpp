#pragma once
#include "l3_canonical_clean_product_action.hpp"
#include "l3_automatch_measured_ui_reporting.hpp"
#include <QStringList>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// Private view-model adapter. It grants no dispatch or publication authority.
// The owner action remains the sole source of review and current evidence.
class ProductUiProjection final {
public:
    using Phase=CleanProductAction::Phase;
    explicit ProductUiProjection(const CleanProductAction& action):action_(action){}
    [[nodiscard]] bool busy()const noexcept{return action_.busy();}
    [[nodiscard]] bool can_adopt()const noexcept{return action_.review()!=nullptr;}
    [[nodiscard]] bool can_cancel()const noexcept {
        const auto p=action_.phase();
        return p==Phase::searching||p==Phase::review_ready||
            p==Phase::awaiting_publication||p==Phase::verifying;
    }
    [[nodiscard]] bool breathing_active()const noexcept {
        return action_.phase()==Phase::searching||action_.phase()==Phase::verifying;
    }
    [[nodiscard]] QString status_text()const {
        switch(action_.phase()){
        case Phase::idle:return QStringLiteral("READY");
        case Phase::searching:return QStringLiteral("SEARCHING");
        case Phase::cancelling:return QStringLiteral("CANCELLING");
        case Phase::review_ready:return QStringLiteral("CANDIDATE READY");
        case Phase::no_correction:return QStringLiteral("NO CORRECTION REQUIRED");
        case Phase::no_candidate:return QStringLiteral("NO ADMISSIBLE CANDIDATE");
        case Phase::cancelled:return QStringLiteral("CANCELLED");
        case Phase::stale:return QStringLiteral("INPUT CHANGED");
        case Phase::failed:return QStringLiteral("SEARCH FAILED");
        case Phase::awaiting_publication:return QStringLiteral("APPLIED / RENDERING");
        case Phase::verifying:return QStringLiteral("CHECKING RESULT");
        case Phase::numerical_pass:return QStringLiteral("NUMERICAL CHECK PASSED");
        case Phase::verification_incomplete:return QStringLiteral("CHECK INCOMPLETE");
        }
        return {};
    }
    [[nodiscard]] QString review_text()const {
        const auto* review=action_.review();
        if(!review||!review->result().apply_preview)return {};
        QStringList rows;
        for(const auto& change:review->result().apply_preview->changes()){
            const auto index=slot_index(change.slot);
            if(!index)return {};
            const auto type=slot_types[*index];
            auto name=QString::fromLatin1(type.data(),static_cast<qsizetype>(type.size()));
            if(name.startsWith(QStringLiteral("rgsml.dsp.")))name.remove(0,10);
            name.replace(QLatin1Char('-'),QLatin1Char(' '));
            QString operation=QStringLiteral("Update");
            if(change.prior_bypass&&!change.next_bypass)operation=QStringLiteral("Activate");
            else if(!change.prior_bypass&&change.next_bypass)operation=QStringLiteral("Bypass");
            rows.append(operation+QStringLiteral(": ")+name);
        }
        return rows.join(QLatin1Char('\n'));
    }
    [[nodiscard]] QString review_metrics_text()const {
        const auto* review=action_.review();
        if(!review||!review->result().search)return {};
        const auto& diagnostic=review->result();
        const auto& experiment=diagnostic.search->experiment;
        if(!experiment.selected_evidence)return {};
        const auto& evidence=*experiment.selected_evidence;
        if(!evidence.full_m16_peak||!evidence.independent_ceiling)return {};
        const auto peak=*evidence.full_m16_peak==0.0?QStringLiteral("-inf"):
            QString::number(20.0*std::log10(*evidence.full_m16_peak),'f',2);
        return QStringLiteral("Full-output TP: %1 dBTP / limit %2\nTrials: %3 | %4 s\nCanonical ordinary chain")
            .arg(peak).arg(*evidence.independent_ceiling,0,'f',2)
            .arg(static_cast<qulonglong>(experiment.total_attempts()))
            .arg(static_cast<double>(diagnostic.originals_ms+diagnostic.fixed_ms+diagnostic.search_ms)/1000.0,0,'f',1);
    }
    [[nodiscard]] QString failure_diagnostics_text()const {
        if(action_.phase()!=Phase::failed&&action_.phase()!=Phase::no_candidate&&
            action_.phase()!=Phase::verification_incomplete)return {};
        auto text=QString::fromStdString(action_.error());
        const auto* diagnostic=action_.diagnostic_for_qualification();
        if(diagnostic&&diagnostic->search) {
            if(!text.isEmpty())text+=QLatin1Char('\n');
            text+=QStringLiteral("Canonical candidate attempts: %1")
                .arg(static_cast<qulonglong>(diagnostic->search->experiment.total_attempts()));
        }
        return text;
    }
    [[nodiscard]] QVariantList achieved_match()const {
        const auto* amount=action_.measured_amount();
        const auto* reporting=action_.measured_reporting();
        if(!amount||!reporting)return {};
        return measured_ui_reporting(*amount,*reporting);
    }
    [[nodiscard]] QString verification_note()const {
        if(action_.numerical_evidence())
            return QStringLiteral("Numerical evidence passed; formal qualification not granted.");
        if(action_.phase()==Phase::verification_incomplete)return QStringLiteral("Verification incomplete.");
        return {};
    }
private:
    const CleanProductAction& action_;
};
} // namespace rgsml::app::l3_automatch::canonical
