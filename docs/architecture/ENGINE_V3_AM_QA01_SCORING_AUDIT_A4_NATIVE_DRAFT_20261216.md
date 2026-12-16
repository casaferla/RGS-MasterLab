# Engine V3 — AM-QA01 A4-native: native projection draft
2026-12-16 | DEVELOPMENT ONLY, NOT FQ
Continuation A4 b35008543bcf58417fde86af56e39ea36966c211. PO explicitly confirmed current preproduction method, no additional CI. Focused CI100 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f / run 49782708907 frozen. HOLD_PRIVATE_TERMINAL_PILOT unchanged. No source changes outside documentation. This draft is not compiled against RGS headers.

## Native seam verified
Read exact CI100 l3_m08_native_gold_proximity.hpp and l3_m08_frozen_proximity_reporting.hpp. Native Gold comparison uses original authenticated P/G support and configured mass; all components, including protected or not corrective, remain in Gold geometry. Positive-mass current-valid components require actual candidate coordinate even if candidate_required is false. Zero support and unsupported original rows do not create candidate obligations, but retain configured mass. Native whole-population validation precedes reporting, including unrequested domains. Native reporting has distinct already_matched, close_departure, missing candidate, unavailable and invalid-distance reasons. The canonical score and reason remain authoritative; diagnostics never replace them.
CI013 operator receipt documents already-qualified immutable host receipt projection for the M10 ledger (Windows native fixture, portable tests across OS); reuse its identity/ticket/context/graph checks, not its filtered corrective loss rows. For admitted candidates only, derive from the same immutable NativeDraftQualification.native_population and proximity. For rejected candidates, existing AttemptObservation carries native distances and reason evidence but not necessarily the complete population. If full authenticated population is not retained, mark decomposition unavailable; do not reconstruct from aggregate scores. Actual M13 readback has independently measured reporting, but its final published evidence structure does not retain complete native population. Therefore projection must be computed while the local authenticated population is still available in measure_actual_product; do not pretend to reconstruct it later or add new PCM renders. Keep M13 reporting and diagnostic output separate.

## A4-native adapter draft (C++20 pseudocode at exact type seam, NOT compiled)
Reuse the standalone A4 kernel only for ordinary comparable reasons. The following projection uses native IDs/mass and computes per-row Gold losses, not a second optimization objective. The wrapper must authenticate host receipt/population and replay identity before calling. It must compare the full independently recorded proximity snapshot with a recomputation over the exact same population; a caller-provided bool alone is not receipt authentication. The projection deliberately accepts no Fixed, Amount, protected mask, prediction or candidate-support input.
```cpp
// draft: app/src/internal/engine_v3/native_gold_ledger.hpp
// dependency: prior A4 decompose_ordinary kernel (namespace to be finalized)
#include "../l3_m08_native_gold_proximity.hpp"
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace rgsml::app::l3_automatch::engine_v3 {
enum class GoldRowStatus { unsupported, source_missing, zero_support,
    numeric_invalid, candidate_missing, measured };
struct GoldRowDraft {
    std::size_t binding{}, component{}, domain{};
    std::string binding_id, feature_id, definition_id, selector, population_id;
    double mass{}, support{}, scale{}, deadband{}, effective_weight{};
    std::optional<double> prepared_z, reference_z, candidate_z;
    std::optional<double> a, b, pp;
    GoldRowStatus status{GoldRowStatus::unsupported};
};
struct GoldDomainDraft {
    double configured{}, effective{};
    std::vector<std::size_t> measured_rows;
    bool ordinary_reconciled{};
    std::optional<double> policy_override_pp;
};
struct GoldLedgerDraft {
    std::vector<GoldRowDraft> rows;
    std::array<GoldDomainDraft,4> domain;
    m08_frozen::NativeProximityPopulationResult native;
    m08_frozen::ConditionalGlobalReport global;
    // Reporting never grants admission or Apply.
    [[nodiscard]] constexpr bool authorizes_apply() const noexcept { return false; }
};
// Full snapshot parity; no accepting a forged score that merely looks plausible.
inline bool gold_snapshot_equal(
    const m08_frozen::NativeProximityPopulationResult& a,
    const m08_frozen::NativeProximityPopulationResult& b) {
    if(a.canonical_population_current!=b.canonical_population_current)return false;
    for(std::size_t d=0;d<4;++d) {
        const auto& x=a.domains[d]; const auto& y=b.domains[d];
        const auto& u=a.distances[d]; const auto& v=b.distances[d];
        if(x.requested!=y.requested || x.effective_coverage!=y.effective_coverage ||
           x.proximity.reason!=y.proximity.reason || x.proximity.raw!=y.proximity.raw ||
           u.producer_current!=v.producer_current ||
           u.required_candidate_components_present!=v.required_candidate_components_present ||
           u.prepared_already_within_frozen_close!=v.prepared_already_within_frozen_close ||
           u.candidate_within_frozen_close!=v.candidate_within_frozen_close ||
           u.baseline_to_gold_distance!=v.baseline_to_gold_distance ||
           u.candidate_to_gold_distance!=v.candidate_to_gold_distance)return false;
    }
    return true;
}
inline std::optional<GoldLedgerDraft> project_gold_draft(
    const std::vector<m08_frozen::AuthenticatedPairSlot>& population,
    const std::array<bool,4>& requested,
    const m08_frozen::NativeProximityPopulationResult& recorded) {
    // Precondition: authenticated immutable host measurement.
    const auto measured=m08_frozen::measure_native_gold_proximity(population,requested,true);
    if(!measured.canonical_population_current || !gold_snapshot_equal(measured,recorded))return {};
    GoldLedgerDraft out;
    out.native=measured;
    out.global=m08_frozen::report_requested_domains(measured.domains);
    for(std::size_t i=0;i<population.size();++i) {
        const auto& slot=population[i]; const auto& def=m07_frozen::kBindings[i];
        const auto d=static_cast<std::size_t>(def.domain);
        const volatile double n=static_cast<double>(slot.configured.size());
        const double mass=static_cast<double>(def.domain_mass.numerator)/
            static_cast<double>(def.domain_mass.denominator)/n;
        for(std::size_t j=0;j<slot.configured.size();++j) {
            const auto& c=slot.configured[j];
            GoldRowDraft r;
            r.binding=i;r.component=j;r.domain=d;r.binding_id=slot.binding_id;
            r.feature_id=slot.source_feature_id;r.definition_id=slot.exact_feature_dependency;
            r.selector=c.candidate_native.selector;r.population_id=c.candidate_native.population_identity;
            r.mass=mass;r.support=c.paired_native_support;r.scale=def.scale;r.deadband=def.deadband;
            r.prepared_z=c.prepared.z;r.reference_z=c.reference.z;r.candidate_z=c.current_candidate_z;
            auto& dom=out.domain[d];dom.configured+=mass;
            if(c.current_valid) {
                if(!r.prepared_z||!r.reference_z||!std::isfinite(*r.prepared_z)||!std::isfinite(*r.reference_z))
                    r.status=GoldRowStatus::source_missing;
                else {
                    r.effective_weight=mass*r.support;
                    if(r.effective_weight==0)r.status=GoldRowStatus::zero_support;
                    else {
                        dom.effective+=r.effective_weight;
                        const double p=(*r.prepared_z-*r.reference_z)/r.scale;
                        const double a=r.effective_weight*robust_residual_loss(p);
                        if(!std::isfinite(p)||!std::isfinite(a))r.status=GoldRowStatus::numeric_invalid;
                        else {
                            r.a=a;
                            if(!r.candidate_z||!std::isfinite(*r.candidate_z))
                                r.status=GoldRowStatus::candidate_missing;
                            else {
                                const double c_residual=(*r.candidate_z-*r.reference_z)/r.scale;
                                const double b=r.effective_weight*robust_residual_loss(c_residual);
                                if(!std::isfinite(c_residual)||!std::isfinite(b))
                                    r.status=GoldRowStatus::numeric_invalid;
                                else {
                                    r.b=b;r.status=GoldRowStatus::measured;
                                    dom.measured_rows.push_back(out.rows.size());
                                }
                            }
                        }
                    }
                }
            }
            out.rows.push_back(std::move(r));
        }
    }
    for(std::size_t d=0;d<4;++d) {
        const auto& report=recorded.domains[d];const auto& distance=recorded.distances[d];
        auto& dom=out.domain[d];
        if(!requested[d])continue;
        if(report.effective_coverage && dom.configured>0) {
            const volatile double conf=dom.configured;
            if(dom.effective/conf!=*report.effective_coverage)return {};
        }
        if(report.proximity.reason==m08_frozen::ProximityReason::proximity_already_matched) {
            dom.policy_override_pp=100.0;continue;
        }
        if(report.proximity.reason!=m08_frozen::ProximityReason::comparable)continue;
        if(!report.proximity.raw||!distance.baseline_to_gold_distance||
           !distance.candidate_to_gold_distance)return {};
        std::vector<v3_a4_draft::LossPair> losses;
        for(auto index:dom.measured_rows) {
            const auto& row=out.rows[index];losses.push_back({*row.a,*row.b});
        }
        const auto result=v3_a4_draft::decompose_ordinary(losses,dom.effective,
            *distance.baseline_to_gold_distance,*distance.candidate_to_gold_distance,
            100.0*(*report.proximity.raw));
        if(!result||result->pp.size()!=dom.measured_rows.size())return {};
        for(std::size_t j=0;j<dom.measured_rows.size();++j)
            out.rows[dom.measured_rows[j]].pp=result->pp[j];
        dom.ordinary_reconciled=true;
    }
    return out;
}
} // namespace
```
Draft intentionally leaves final group/binding reduction and global signed pp reconciliation for the next implementation sublot. Before native use, add source endpoint/native-value fields, original support reasons if available, domain-specific refusal detail, native receipt identity wrapper and exact includes; use stable compensated aggregation. The A4 standalone namespace is a placeholder dependency. An exact parity mismatch must not invalidate an admitted candidate or canonical score; only the additional diagnostic is unavailable. Use existing original population identities, not a new identity synthesized from summary. No candidate rendering or changes to canonical calculation.

## Executed independent synthetic policy model
A separate JavaScript binary64 model was executed in the current turn. 17/17 final cases pass; maximum absolute ordinary-score contribution reconciliation error 3.552713678800501e-15 pp. Cases: unchanged, ideal, regression, already close, close departure, coverage exactly .60, just below .60, zero support, missing candidate, missing source, unsupported retains denominator, unrequested, bad support, mixed zero support with absent candidate, protected inclusion, Huber tail, signed cancellation. First execution exposed a test-harness representation mismatch: malformed status omitted raw:null; corrected the synthetic model return shape and reran all 17. This is not a native C++ test or proof of authentic 27-slot input. No claimed native qualification or new CI.

## Next B preparation
Inspect actual candidate lifecycle: proposal origin, permissions, budget, identity dedup, dispatch, render failure, measured safety failure, admissible nonwinner, selected/fresh. Reuse AttemptObservation and host receipt store; do not create synthetic native refusals from missing data. Compare isolated Loudness and retained-chain Loudness seed coverage without altering constraints. Continue documentation/preproduction only under current PO-confirmed HOLD. No main/AutoHeal/V2 changes, independent holdout sealed.
