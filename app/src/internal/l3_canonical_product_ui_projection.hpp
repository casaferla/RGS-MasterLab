#pragma once
#include "l3_canonical_clean_product_action.hpp"
#include "l3_automatch_measured_ui_reporting.hpp"
#include "l3_canonical_endpoint_observations.hpp"
#include <QStringList>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// Private view-model adapter. It grants no dispatch or publication authority.
// The owner action remains the sole source of review and current evidence.
// Keep clipboard reports and failure summaries on one measured ledger.
[[nodiscard]] inline QString search_ledger_text(const QtDiagnosticResult& diagnostic) {
    QString phase;
    switch(diagnostic.phase){
    case QtDiagnosticPhase::invalid_capture:phase=QStringLiteral("invalid owner capture");break;
    case QtDiagnosticPhase::originals_unavailable:phase=QStringLiteral("original pair evidence unavailable");break;
    case QtDiagnosticPhase::fixed_unavailable:phase=QStringLiteral("Fixed evidence unavailable");break;
    case QtDiagnosticPhase::search_unavailable:phase=QStringLiteral("search or Apply staging evidence unavailable");break;
    case QtDiagnosticPhase::completed:phase=QStringLiteral("completed");break;
    case QtDiagnosticPhase::cancelled:phase=QStringLiteral("cancelled");break;
    }
    QString text=QStringLiteral("Diagnostic: %1\nMeasured phases: originals %2 s / fixed %3 s / search %4 s").arg(phase)
        .arg(static_cast<double>(diagnostic.originals_ms)/1000.0,0,'f',1)
        .arg(static_cast<double>(diagnostic.fixed_ms)/1000.0,0,'f',1)
        .arg(static_cast<double>(diagnostic.search_ms)/1000.0,0,'f',1);
    text+=QStringLiteral("\nOriginal PREPARED/REFERENCE analysis: %1; overlap %2 ms")
        .arg(diagnostic.original_pair_dedicated?QStringLiteral("companion used"):QStringLiteral("serial"))
        .arg(static_cast<double>(diagnostic.original_pair_overlap_us)/1000.0,0,'f',1);
    if(diagnostic.mixed_ordinary_search)
        text+=QStringLiteral("\nEngine route: shared ordinary search; existing seeds=%1; additive seeds=%2")
            .arg(static_cast<qulonglong>(diagnostic.existing_seed_count))
            .arg(static_cast<qulonglong>(diagnostic.additive_seed_count));
    else if(diagnostic.existing_instance_search)
        text+=QStringLiteral("\nEngine route: existing ordinary instances; no additions");
    if(!diagnostic.legacy_recovery_diagnostic.empty())
        text+=QStringLiteral("\nLegacy ordinary recovery: ")+QString::fromStdString(diagnostic.legacy_recovery_diagnostic);
    if(diagnostic.recovered){
        text+=QStringLiteral("\nLegacy optimization reused; %1 new ordinary DSP instances; translated and fresh independent replay passed.")
            .arg(static_cast<qulonglong>(diagnostic.recovered->preview.additions().size()));
        return text;
    }
    if(diagnostic.fixed_objective_unavailable){
        const std::array<QString,4> names{QStringLiteral("Tonal"),QStringLiteral("Dynamics"),
            QStringLiteral("Stereo"),QStringLiteral("Loudness")};
        text+=QStringLiteral("\nObjective unavailable: no measurable correction on supported features; missing source evidence. No candidate or Apply.");
        for(std::size_t d=0;d<4U;++d){
            const auto& e=(*diagnostic.fixed_objective_unavailable)[d];
            if(!e.missing)continue;
            text+=QStringLiteral("\n%1: coverage %2%; %3 satisfied, %4 unavailable")
                .arg(names[d]).arg(100.0*e.coverage,0,'f',1)
                .arg(static_cast<qulonglong>(e.met)).arg(static_cast<qulonglong>(e.missing));
        }
    }
    if(diagnostic.independently_measured_fixed_peak){
        const auto peak=*diagnostic.independently_measured_fixed_peak;
        if(std::isfinite(peak)&&peak>=0.0)
            text+=QStringLiteral("\nFixed M16 linear peak: %1").arg(peak,0,'g',17);
    }
    if(diagnostic.mbeq_seed_audit){
        const auto& audit=*diagnostic.mbeq_seed_audit;
        const char* state="unknown";
        switch(audit.state){
        case MbeqSeedState::not_requested:state="not requested";break;
        case MbeqSeedState::unavailable_factory:state="factory unavailable";break;
        case MbeqSeedState::no_budget_slot:state="no budget slot";break;
        case MbeqSeedState::allocation_refused:state="allocation refused";break;
        case MbeqSeedState::no_prediction:state="no admissible prediction";break;
        case MbeqSeedState::invalid_graph:state="invalid graph";break;
        case MbeqSeedState::inserted:state="scheduled";break;
        }
        text+=QStringLiteral("\nMBEQ proposal: %1").arg(QString::fromLatin1(state));
        if(audit.state==MbeqSeedState::inserted)
            text+=QStringLiteral("; capacity=%1; active=%2; strength=%3; predictive cost=%4 -> %5")
                .arg(static_cast<qulonglong>(audit.capacity)).arg(static_cast<qulonglong>(audit.active_bands))
                .arg(audit.strength,0,'f',2).arg(audit.zero_loss,0,'g',8).arg(audit.proxy_cost,0,'g',8);
        if(audit.state==MbeqSeedState::inserted)
            text+=QStringLiteral("; placement=%1; prior free capacity=%2")
                .arg(audit.reused_existing?QStringLiteral("reused"):QStringLiteral("new module"))
                .arg(static_cast<qulonglong>(audit.reuse_capacity));
    }
    if(diagnostic.experimental_fallback) {
        const auto& previous=*diagnostic.experimental_fallback;
        const auto descriptor=registered_engine(previous.engine);
        if(descriptor)text+=QStringLiteral("\nExperimental %1 rejected (%2); explicit V2 fallback, attempts %3/%4")
            .arg(QString::fromLatin1(descriptor->name.data()))
            .arg(QString::fromLatin1(engine_terminal_name(previous.terminal)))
            .arg(static_cast<qulonglong>(previous.evaluations+previous.fresh_attempts))
            .arg(static_cast<qulonglong>(previous.evaluation_cap));
        if(diagnostic.experimental_fallback_budget) {
            const auto& b=*diagnostic.experimental_fallback_budget;
            text+=QStringLiteral("\nExperimental budget: probes=%1, nomination=%2, V2.1=%3, projections=%4/%5")
                .arg(static_cast<qulonglong>(b.v3_probes)).arg(static_cast<qulonglong>(b.v3_nomination))
                .arg(static_cast<qulonglong>(b.v21_attempts)).arg(static_cast<qulonglong>(b.nomination_projections))
                .arg(static_cast<qulonglong>(b.nomination_projection_cap));
        }
    }
    if(!diagnostic.search)return text;
    const auto& run=diagnostic.search->experiment;
    if(const auto actual=registered_engine(run.engine))
        text+=QStringLiteral("\nActual engine: ")+QString::fromLatin1(actual->name.data());
    text+=QStringLiteral("\nHost terminal: ")+QString::fromLatin1(engine_terminal_name(run.host_summary().terminal));
    if(run.search.experimental_budget) {
        const auto& b=*run.search.experimental_budget;
        text+=QStringLiteral("\nExperimental native cap=%1; V3=%2+%3/%4; V2.1=%5/%6; projections=%7/%8")
            .arg(static_cast<qulonglong>(b.refinement_cap))
            .arg(static_cast<qulonglong>(b.v3_probes)).arg(static_cast<qulonglong>(b.v3_nomination))
            .arg(static_cast<qulonglong>(b.v3_cap)).arg(static_cast<qulonglong>(b.v21_attempts))
            .arg(static_cast<qulonglong>(b.v21_cap)).arg(static_cast<qulonglong>(b.nomination_projections))
            .arg(static_cast<qulonglong>(b.nomination_projection_cap));
    }
    std::size_t measured=0U,admissible=0U,seedCount=0U,complementCount=0U,repairCount=0U,tonalGainCount=0U,refinementCount=0U;
    // Counts overlap: one rejected seed can violate several independent
    // gates. An absent observation is not evidence that a gate passed.
    std::size_t seedObserved=0U,seedPeakRejected=0U,seedProtectedRejected=0U,seedStereoRejected=0U;
    for(const auto& trial:run.search.screen.trials){
        ++seedCount;measured+=trial.measured?1U:0U;admissible+=trial.admissible?1U:0U;
        if(!trial.observation)continue;
        ++seedObserved;
        if(!trial.admissible){
            const auto& o=*trial.observation;
            seedPeakRejected+=o.peak_pass?0U:1U;
            seedProtectedRejected+=o.protected_pass?0U:1U;
            seedStereoRejected+=o.stereo_pass?0U:1U;
        }
    }
    text+=QStringLiteral("\nSeed safety: observed=%1 peak_rejected=%2 protected_rejected=%3 stereo_rejected=%4")
        .arg(static_cast<qulonglong>(seedObserved)).arg(static_cast<qulonglong>(seedPeakRejected))
        .arg(static_cast<qulonglong>(seedProtectedRejected)).arg(static_cast<qulonglong>(seedStereoRejected));
    if(run.search.complements)for(const auto& item:run.search.complements->attempts){
        ++complementCount;measured+=item.trial.measured?1U:0U;admissible+=item.trial.admissible?1U:0U;
    }
    if(run.search.peak_repairs)for(const auto& item:run.search.peak_repairs->attempts){
        ++repairCount;measured+=item.trial.measured?1U:0U;admissible+=item.trial.admissible?1U:0U;
    }
    std::size_t mbeqRepairCount=0U;
    if(run.search.mbeq_repairs)for(const auto& item:run.search.mbeq_repairs->attempts){
        ++mbeqRepairCount;measured+=item.trial.measured?1U:0U;admissible+=item.trial.admissible?1U:0U;
    }
    if(run.search.tonal_gain)for(const auto& item:run.search.tonal_gain->attempts){
        ++tonalGainCount;measured+=item.trial.measured?1U:0U;admissible+=item.trial.admissible?1U:0U;
    }
    if(run.search.refinement)for(const auto& item:run.search.refinement->ledger.attempts){
        ++refinementCount;measured+=item.measured?1U:0U;admissible+=item.admissible?1U:0U;
    }
    const auto q=[](std::size_t n){return static_cast<qulonglong>(n);};
    text+=QStringLiteral("\nTrials: %1 total calls incl. fresh; ledger: %2 seed / %3 complement / %4 IDIR")
        .arg(q(run.total_attempts())).arg(q(seedCount)).arg(q(complementCount)).arg(q(refinementCount));
    text+=QStringLiteral("\nAdditional phases: %1 peak repair / %2 tonal gain").arg(q(repairCount)).arg(q(tonalGainCount));
    if(run.search.mbeq_repairs)
        text+=QStringLiteral("\nMBEQ measured repair: %1 trials; winner=%2")
            .arg(q(mbeqRepairCount)).arg(run.search.mbeq_repairs->winner?QStringLiteral("yes"):QStringLiteral("no"));
    text+=QStringLiteral("\nLedger outcomes: %1 measured, %2 admissible; fresh replay calls: %3")
        .arg(q(measured)).arg(q(admissible)).arg(q(run.fresh_attempts));
    text+=QStringLiteral("\nParallel seed companions: %1; serial fallbacks: %2")
        .arg(q(run.search.companion_seed_completions)).arg(q(run.search.serial_seed_fallbacks));
    const auto seconds=[](std::int64_t us){return QString::number(static_cast<double>(us)/1000000.0,'f',3);};
    if(run.search.screen.wall_elapsed_us){
        std::int64_t seedWork=0;
        for(const auto& trial:run.search.screen.trials)seedWork+=trial.elapsed_us;
        text+=QStringLiteral("\nSeed wall: %1 s; summed lane work: %2 s")
            .arg(seconds(*run.search.screen.wall_elapsed_us),seconds(seedWork));
    }
    if(run.search.screen.first_admissible_us)
        text+=QStringLiteral("\nFirst admissible seed: %1 s after screening began").arg(seconds(*run.search.screen.first_admissible_us));
    if(run.search.idir_wall_us)
        text+=QStringLiteral("\nIDIR wall: %1 s").arg(seconds(*run.search.idir_wall_us));
    if(run.fresh_attempts)
        text+=QStringLiteral("\nFresh replay wall: %1 s").arg(seconds(run.fresh_elapsed_us));
    const auto endpoint=observed_endpoint(run.search);
    const auto pct=[](const std::optional<double>& v){return v?QString::number(100.0*(*v),'f',2):QStringLiteral("unavailable");};
    QStringList separate,joint;
    for(std::size_t d=0;d<4U;++d){
        separate.append(pct(endpoint.independent_max[d]));
        joint.append(pct(endpoint.simultaneous_scores[d]));
    }
    text+=QStringLiteral("\nMeasured admissible trials: %1; all four comparable: %2")
        .arg(q(endpoint.admissible_observations)).arg(q(endpoint.complete_observations));
    text+=QStringLiteral("\nObserved independent maxima (T/D/S/L, not one candidate): %1").arg(separate.join(QStringLiteral(", ")));
    text+=QStringLiteral("\nObserved best simultaneous minimum: %1; one trial (T/D/S/L): %2")
        .arg(pct(endpoint.simultaneous_min),joint.join(QStringLiteral(", ")));
    if(run.search.refinement){
        const auto& ledger=run.search.refinement->ledger;
        text+=QStringLiteral("\nIDIR: %1 passes, %2 accepted changes, stop code %3")
            .arg(ledger.passes).arg(q(ledger.accepted_count())).arg(static_cast<int>(ledger.stop));
        std::size_t coupled=0U,coupledMeasured=0U,coupledAccepted=0U;
        for(const auto& item:ledger.attempts)if(item.gain_coupled){
            ++coupled;coupledMeasured+=item.measured?1U:0U;coupledAccepted+=item.accepted?1U:0U;
        }
        text+=QStringLiteral("\nIDIR coupled gain: %1 proposed blocks, %2 dispatched blocks, %3 trials, %4 measured, %5 accepted")
            .arg(q(ledger.coupled_blocks_proposed)).arg(q(ledger.coupled_blocks_dispatched))
            .arg(q(coupled)).arg(q(coupledMeasured)).arg(q(coupledAccepted));
        if(ledger.eligible_slot_mask)
            text+=QStringLiteral("\nIDIR eligible slot mask: %1").arg(*ledger.eligible_slot_mask);
    }
    return text;
}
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
        case Phase::no_candidate:{
            const auto* d=action_.diagnostic_for_qualification();
            if(d&&d->search){
                const auto outcome=d->search->experiment.host_summary().terminal;
                if(outcome==EngineTerminal::verified_candidate)return QStringLiteral("CANDIDATE NOT STAGED");
                if(outcome==EngineTerminal::no_improvement)return QStringLiteral("NO IMPROVING CANDIDATE");
                if(outcome==EngineTerminal::no_proposal||outcome==EngineTerminal::fresh_rejected)
                    return QStringLiteral("NO FINAL CANDIDATE");
            }
            return QStringLiteral("NO ADMISSIBLE CANDIDATE");
        }
        case Phase::cancelled:return QStringLiteral("CANCELLED");
        case Phase::stale:{
            const auto label=stale_status_label(action_.error());
            return QString::fromLatin1(label.data(),static_cast<qsizetype>(label.size()));
        }
        case Phase::failed:
            return action_.error()=="L3_CANONICAL_OBJECTIVE_UNAVAILABLE"
                ?QStringLiteral("OBJECTIVE UNAVAILABLE"):QStringLiteral("SEARCH FAILED");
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
        bool hasMbeq=false;
        const auto appendMbeq=[&rows,&hasMbeq](const dsp::ModuleParameterPayload& payload){
            const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&payload);
            if(!eq)return;
            hasMbeq=true;
            for(const auto& band:eq->bands()){
                const auto* bell=std::get_if<dsp::BellPayload>(&band.payload());
                if(!band.enabled()||!bell||bell->gain_db==0.0)continue;
                rows.append(QStringLiteral("  %1 Hz | %2 dB | Q %3")
                    .arg(bell->frequency_hz,0,'f',1)
                    .arg(bell->gain_db,0,'f',2).arg(bell->q,0,'f',3));
            }
        };
        for(const auto& change:review->result().apply_preview->changes()){
            const auto index=slot_index(change.slot);
            if(!index)return {};
            const auto type=std::holds_alternative<dsp::MultiBandEqParameters>(change.after)
                ?multiband_eq_type:slot_types[*index];
            auto name=QString::fromLatin1(type.data(),static_cast<qsizetype>(type.size()));
            if(name.startsWith(QStringLiteral("rgsml.dsp.")))name.remove(0,10);
            name.replace(QLatin1Char('-'),QLatin1Char(' '));
            QString operation=QStringLiteral("Update");
            if(change.prior_bypass&&!change.next_bypass)operation=QStringLiteral("Activate");
            else if(!change.prior_bypass&&change.next_bypass)operation=QStringLiteral("Bypass");
            const auto nodes=review->result().apply_preview->ordinary().chain.instances();
            if(std::count_if(nodes.begin(),nodes.end(),[&](const auto& node){
                return node.module_type_id()==type;
            })>1)name+=QStringLiteral(" [")+QString::fromStdString(change.instance.to_string()).right(8)+QLatin1Char(']');
            rows.append(operation+QStringLiteral(": ")+name);
            appendMbeq(change.after);
        }
        for(const auto& add:review->result().apply_preview->additions()){
            auto name=QString::fromStdString(add.type);
            if(name.startsWith(QStringLiteral("rgsml.dsp.")))name.remove(0,10);
            name.replace(QLatin1Char('-'),QLatin1Char(' '));
            rows.append(QStringLiteral("Add: ")+name);
            appendMbeq(add.parameters);
        }
        if(const auto& audit=review->result().mbeq_seed_audit;
           hasMbeq&&audit&&audit->state==MbeqSeedState::inserted)
            rows.append(QStringLiteral("MBEQ initial proposal strength: %1 (final band gains above)")
                .arg(audit->strength,0,'f',2));
        return rows.join(QLatin1Char('\n'));
    }
    [[nodiscard]] QString review_metrics_text()const {
        const auto* review=action_.review();
        if(!review||!review->result().candidate_evidence())return {};
        const auto& diagnostic=review->result();
        const auto& evidence=*diagnostic.candidate_evidence();
        if(!evidence.full_m16_peak||!evidence.independent_ceiling)return {};
        const auto peak=*evidence.full_m16_peak==0.0?QStringLiteral("-inf"):
            QString::number(20.0*std::log10(*evidence.full_m16_peak),'f',2);
        if(diagnostic.recovered)return QStringLiteral("Full-output TP: %1 dBTP / limit %2\nLegacy winner | %3 new DSPs\nIndependent ordinary replay passed")
            .arg(peak).arg(*evidence.independent_ceiling,0,'f',2)
            .arg(static_cast<qulonglong>(diagnostic.recovered->preview.additions().size()));
        if(!diagnostic.search)return {};
        const auto& experiment=diagnostic.search->experiment;
        return QStringLiteral("Full-output TP: %1 dBTP / limit %2\nTrials: %3 | %4 s\nCanonical ordinary chain")
            .arg(peak).arg(*evidence.independent_ceiling,0,'f',2)
            .arg(static_cast<qulonglong>(experiment.total_attempts()))
            .arg(static_cast<double>(diagnostic.originals_ms+diagnostic.fixed_ms+diagnostic.search_ms)/1000.0,0,'f',1);
    }
    [[nodiscard]] QString failure_diagnostics_text()const {
        if(action_.phase()!=Phase::failed&&action_.phase()!=Phase::stale&&action_.phase()!=Phase::no_candidate&&
            action_.phase()!=Phase::no_correction&&action_.phase()!=Phase::verification_incomplete)return {};
        auto text=QString::fromStdString(action_.error());
        const auto* diagnostic=action_.diagnostic_for_qualification();
        if(diagnostic) {
            if(!text.isEmpty())text+=QLatin1Char('\n');
            text+=search_ledger_text(*diagnostic);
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
