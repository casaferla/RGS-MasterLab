#pragma once
// L3-M07/M08/M10 exact authoritative measured-cost handoff.
// Consumes a FULL authenticated 27-slot paired feature population
// from an external real M05/M06 producer; never consumes the nine
// UI M21 metric probe or guesses missing canonical feature evidence.
// No render, persistence or M13 verification lives in this helper.
#include "l3_m08_frozen_targeted_population.hpp"
#include "l3_m10_frozen_total_cost.hpp"
#include "l3_m10_native_prediction_snapshot.hpp"
#include <memory>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include "l3_m11_p03_protected_no_regression.hpp"
#include "l3_m11_native_fixed_population.hpp"
#include "l3_m11_native_fixed_assessment.hpp"
#include "l3_m11_native_stereo_hard_safety.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
namespace rgsml::app::l3_automatch::m10_frozen {
enum class AuthoritativeCostReason:std::uint8_t {
    measured,proven_no_correction_required,stale_or_missing_owner,
    missing_actual_candidate_or_protection,invalid_27_slot_population,
    target_cost_rejected,invalid_reference_or_complexity
};
struct AuthoritativeCostInput final {
    m08_frozen::AmountConfig amount;
    std::vector<m08_frozen::AuthenticatedPairSlot> exact_pair_slots;
    std::array<bool,4> m08_corrective_mask{};
    // M08 current implementation supplies DesiredTarget. When later
    // M11 constraint adjustment changes any coordinate, caller MUST
    // first supply the exact frozen optimizationTarget. Never relabel
    // raw Desired as optimizationTarget without an explicit attestation.
    bool optimization_target_equals_desired_attested{};
    bool exact_m05_m06_source_and_m07_dependency_current{};
    bool m11_fixed_and_protected_snapshot_current{};
    bool fresh_candidate_render_and_analysis_current{};
    bool hard_m11_and_independent_safety_preflight_passed{};
    // When current Product scope is stereo, independent raw M20 and
    // coherent low-end M11 evidence is mandatory, NOT a fourth artistic
    // domain or a replacement for protected full K. Legacy mono inputs
    // remain unchanged unless an explicit native record is attached.
    bool native_stereo_raw_safety_required_by_current_owner{};
    std::optional<m11_frozen::NativeStereoRawSafety>
        native_stereo_raw_safety;
    bool m11_no_correction_full_evidence_attested{};
    // Ordered full M11 K, structurally matching M07 configured
    // component count. Actual transformed values must come from M11.
    std::vector<m11_frozen::ProtectedComponent> protected_full_k;
    bool m11_full_k_dependency_and_order_attested{};
    std::vector<ActiveReferenceCoordinate> active_coordinates;
    std::uint32_t active_owned_modules{};
    std::uint32_t enabled_artistic_bands{};
    std::vector<std::uint8_t> canonical_current_tuple;
    std::vector<std::uint8_t> exact_topology_evidence_identity;
    std::optional<std::array<bool,4>> m08_reporting_requested_domains{};
    std::string native_candidate_resource_identity{};
    std::uint64_t native_candidate_generation{};
    std::string native_candidate_ticket{};
    std::string native_m07_generation{};
    std::vector<std::uint8_t> native_linked_graph_content{};
    std::vector<std::uint8_t> native_execution_graph_content{};
    std::shared_ptr<const P2OriginalRealNativeTriple> native_original_definition_authority{};
    std::vector<std::uint8_t> native_definition_authority_content{};
    std::optional<m11_frozen::NativeFixedPopulation> independently_measured_fixed;
    std::optional<double> native_independent_full_m16_linear_peak{};
    std::optional<double> native_independent_m11_ceiling_db_tp{};
    bool product_balanced_target_ranking{}; // opt-in native Product policy only
};
struct AuthoritativeCostResult final {
    std::optional<MeasuredOrderKey> measured;
    std::optional<TargetCost> target_evidence;
    AuthoritativeCostReason reason{
        AuthoritativeCostReason::stale_or_missing_owner};
    std::string failure_detail{};
    [[nodiscard]] constexpr bool authorizes_product_publication()
        const noexcept{return false;}
};
// Diagnostic comparison only: evaluate the frozen target objective on
// the independently measured Fixed or winner population using exactly
// the same per-component M11 protection mask. No score key or safety
// admission is created; this cannot enter selection or publication.
[[nodiscard]] inline TargetCost diagnostic_native_target_loss(
    const m11_frozen::NativeFixedPopulation& fixed,
    const std::vector<m08_frozen::AuthenticatedPairSlot>& candidate,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& corrective,
    std::string* failure_detail=nullptr)
{
    if(failure_detail)failure_detail->clear();
    auto pop=m08_frozen::build_targeted_population(amount,candidate,corrective);
    if(!pop.value){
        if(failure_detail)*failure_detail="M08 population failure="+std::to_string(static_cast<unsigned>(pop.failure))+
            (pop.failure_detail.empty()?std::string{}:"; "+pop.failure_detail);
        return {};
    }
    const auto bound=m11_frozen::bind_native_fixed_to_candidate(fixed,candidate,amount,failure_detail);
    if(!bound)return {};
    std::array<std::size_t,4> offsets{};
    std::size_t k=0;
    for(std::size_t i=0;i<candidate.size();++i) {
        const auto d=static_cast<std::size_t>(m07_frozen::kBindings[i].domain);
        for(std::size_t j=0;j<candidate[i].configured.size();++j) {
            if(k>=bound->size()||offsets[d]>=pop.value->objective_input[d].configured.size())return {};
            auto& objective=pop.value->objective_input[d].configured[offsets[d]++];
            const auto& guard=(*bound)[k++];
            if(guard.required_in_frozen_k)objective.protected_from_correction=guard.protected_by_m11_mask;
        }
    }
    if(k!=bound->size())return {};
    auto result=compute_frozen_target_cost(pop.value->objective_input);
    if(failure_detail&&!result.valid_measured())
        *failure_detail="frozen target status="+std::to_string(static_cast<unsigned>(result.status));
    return result;
}
// A protected-only objective can be empty because a configured source
// feature is unavailable, rather than because M11 proves a complete
// match. Classify that boundary without relaxing any coverage, residual,
// safety, or publication gate. Whole-vector residuals remain failures.
struct UnavailableObjectiveDomain final {
    std::size_t missing{},met{},residual{};
    double coverage{};
};
using UnavailableObjectiveEvidence=std::array<UnavailableObjectiveDomain,4>;
[[nodiscard]] inline std::optional<UnavailableObjectiveEvidence>
classify_native_unavailable_objective(
    const m11_frozen::NativeFixedTargetAssessment& gate,const TargetCost& target)
{
    if(!gate.valid_current||gate.all_requested_targets_met||
       target.status!=TargetCostStatus::no_correction_required||target.j_target||
       gate.features.size()!=m07_frozen::kBindings.size())return {};
    UnavailableObjectiveEvidence evidence{};
    bool any=false;
    using Status=m11_frozen::FixedTargetStatus;
    for(std::size_t d=0;d<4U;++d) {
        if(target.domain_loss[d])return {};
        if(!gate.corrective[d])continue;
        if(!gate.requested[d]||!target.effective_coverage[d]||
           !std::isfinite(*target.effective_coverage[d])||
           *target.effective_coverage[d]<0.60||*target.effective_coverage[d]>1.0)return {};
        any=true;
        evidence[d].coverage=*target.effective_coverage[d];
    }
    for(std::size_t i=0;i<gate.features.size();++i) {
        const auto d=static_cast<std::size_t>(m07_frozen::kBindings[i].domain);
        if(!gate.corrective[d])continue;
        auto& e=evidence[d];
        const auto status=gate.features[i].status;
        if(status==Status::unavailable)++e.missing;
        else if(status==Status::met||status==Status::already_close)++e.met;
        else ++e.residual;
    }
    if(!any)return {};
    for(std::size_t d=0;d<4U;++d)
        if(gate.corrective[d]&&(!evidence[d].missing||!evidence[d].met||evidence[d].residual))return {};
    return evidence;
}
[[nodiscard]] inline AuthoritativeCostResult
score_exact_candidate_population(const AuthoritativeCostInput& input)
{
    if(!input.exact_m05_m06_source_and_m07_dependency_current||
       !input.m11_fixed_and_protected_snapshot_current||
       !input.optimization_target_equals_desired_attested)
        return {{},{},AuthoritativeCostReason::stale_or_missing_owner};
    // True no-correction is an independent M11 proof; it must not
    // arise by silently losing the NONE candidate during domain top8.
    bool any_corrective=false;
    for(bool bit:input.m08_corrective_mask)any_corrective|=bit;
    if(!any_corrective) {
        if(input.m11_no_correction_full_evidence_attested)
            return {{},{},
                AuthoritativeCostReason::proven_no_correction_required};
        return {{},{},AuthoritativeCostReason::stale_or_missing_owner};
    }
    if(!input.fresh_candidate_render_and_analysis_current||
       !input.hard_m11_and_independent_safety_preflight_passed)
        return {{},{},AuthoritativeCostReason::missing_actual_candidate_or_protection,"candidate freshness or independent preflight"};
    if(input.native_stereo_raw_safety_required_by_current_owner&&
       !input.native_stereo_raw_safety)
        return {{},{},AuthoritativeCostReason::missing_actual_candidate_or_protection,"required stereo evidence missing"};
    if(input.native_stereo_raw_safety) {
        const auto safety=m11_frozen::verify_m11_native_stereo_hard_safety(*input.native_stereo_raw_safety);
        if(!safety.passes_hard_gate()) {
            const auto& raw=*input.native_stereo_raw_safety;
            // Round-trip precision is diagnostic only. In particular,
            // distinguish genuine widening from a roundoff-sized delta.
            const auto exact_number=[](double value) {
                std::ostringstream out;
                out.imbue(std::locale::classic());
                out<<std::setprecision(std::numeric_limits<double>::max_digits10)<<value;
                return out.str();
            };
            std::string detail="stereo safety="+std::to_string(static_cast<unsigned>(safety.reason));
            if(safety.low_end_cutoff_ordinal) {
                const auto i=*safety.low_end_cutoff_ordinal;
                detail+="; cutoff="+std::to_string(i);
                if(raw.prepared_low_end_width[i]&&raw.candidate_low_end_width[i])
                    detail+="; width P="+exact_number(*raw.prepared_low_end_width[i])+
                        " C="+exact_number(*raw.candidate_low_end_width[i])+
                        " delta="+exact_number(*raw.candidate_low_end_width[i]-*raw.prepared_low_end_width[i]);
                if(raw.prepared_low_end_rho[i]&&raw.candidate_low_end_rho[i])
                    detail+="; rho P="+exact_number(*raw.prepared_low_end_rho[i])+
                        " C="+exact_number(*raw.candidate_low_end_rho[i]);
            }
            return {{},{},AuthoritativeCostReason::missing_actual_candidate_or_protection,std::move(detail)};
        }
    }
    auto population=m08_frozen::build_targeted_population(
        input.amount,input.exact_pair_slots,input.m08_corrective_mask);
    if(!population.value)
        return {{},{},
            AuthoritativeCostReason::invalid_27_slot_population};
    std::vector<m11_frozen::ProtectedComponent> bound_k=input.protected_full_k;
    if(input.independently_measured_fixed) {
        auto bound=m11_frozen::bind_native_fixed_to_candidate(
            *input.independently_measured_fixed,input.exact_pair_slots,input.amount);
        if(!bound)return {{},{},AuthoritativeCostReason::missing_actual_candidate_or_protection,"Fixed/candidate population binding failed"};
        bound_k=std::move(*bound);
    }
    std::vector<m11_frozen::ProtectedComponent> required_k;
    std::vector<std::string> required_labels;
    std::array<double,4> artistic_penalty_by_domain{};
    std::size_t expected_k_size=0U;
    for(const auto& slot:input.exact_pair_slots)
        expected_k_size+=slot.configured.size();
    if(expected_k_size!=bound_k.size())
        return {{},{},AuthoritativeCostReason::missing_actual_candidate_or_protection,"K cardinality mismatch"};
    // Cardinality alone does not bind the protected K to the scored
    // actual candidate. Compare every canonical ordered transformed
    // P/G/C value against its authenticated M07/M08 source slot.
    // In particular, a second fabricated benign K must never be
    // allowed to vouch for an unrelated regressing candidate.
    std::size_t canonical_index=0U;
    std::array<std::size_t,4> domain_ordinals{};
    for(std::size_t i=0;i<input.exact_pair_slots.size();++i) {
        const auto& slot=input.exact_pair_slots[i];
        const auto d=static_cast<std::size_t>(m07_frozen::kBindings[i].domain);
        std::size_t component_index=0;
        for(const auto& feature:slot.configured) {
            const auto slot_component=component_index++;
            const auto& guard=bound_k[canonical_index++];
            auto& objective=population.value->objective_input[d].configured[domain_ordinals[d]++];
            if(input.independently_measured_fixed) {
                if(!guard.required_in_frozen_k)continue;
                objective.protected_from_correction=guard.protected_by_m11_mask;
            }
            if(!feature.prepared.z||!feature.reference.z||
               !feature.current_candidate_z||
               !guard.exact_current||!guard.required_in_frozen_k||
               guard.prepared_z!=*feature.prepared.z||
               guard.gold_z!=*feature.reference.z||
               guard.candidate_z!=*feature.current_candidate_z)
                return {{},{},
                    AuthoritativeCostReason::
                        missing_actual_candidate_or_protection,"K slot mismatch: "+slot.binding_id};
            if(guard.protected_by_m11_mask&&guard.artistic_soft_margin>0.0) {
                const auto excess=m11_frozen::protected_v1_excess(guard);
                if(!excess)return {{},{},AuthoritativeCostReason::missing_actual_candidate_or_protection,"invalid artistic margin evidence"};
                const double ratio=std::min(1.0,*excess/guard.artistic_soft_margin);
                // Worst normalized excursion per domain: no dilution by
                // hundreds of unaffected spectral components.
                artistic_penalty_by_domain[d]=std::max(artistic_penalty_by_domain[d],ratio*ratio);
            }
            required_k.push_back(guard);
            required_labels.push_back(slot.binding_id+"["+std::to_string(slot_component)+"] selector="+feature.candidate_native.selector);
        }
    }
    const auto protected_check=
        m11_frozen::verify_frozen_protected_no_regression(
            required_k,
            input.m11_full_k_dependency_and_order_attested,
            input.hard_m11_and_independent_safety_preflight_passed);
    if(!protected_check.is_admissible()) {
        std::string detail="protected K="+std::to_string(static_cast<unsigned>(protected_check.reason));
        if(protected_check.first_bad_canonical_index) {
            const auto i=*protected_check.first_bad_canonical_index;
            detail+="; index="+std::to_string(i);
            if(i<required_k.size()) {
                // Diagnostic distance to the actual frozen admissible interval.
                // Not an alternative gate or an optimization score.
                const auto excess=[](const m11_frozen::ProtectedComponent& c) {
                    const double progress=c.gold_z-c.prepared_z;
                    const double allowance=c.frozen_deadband+c.extra_perceptual_slack;
                    if(std::abs(progress)<=c.frozen_deadband)
                        return std::max(0.0,std::abs(c.candidate_z-c.gold_z)-allowance);
                    const double sign=progress>0.0?1.0:-1.0;
                    const double floor=std::min(sign*c.fixed_z,sign*c.gold_z)-allowance;
                    const double remaining=std::abs(c.fixed_z-c.gold_z)+allowance;
                    return std::max({0.0,floor-sign*c.candidate_z,
                        std::abs(c.candidate_z-c.gold_z)-remaining});
                };
                const auto describe=[&](std::size_t k) {
                    const auto& c=required_k[k];
                    return required_labels[k]+" P="+std::to_string(c.prepared_z)+" G="+std::to_string(c.gold_z)+
                        " F="+std::to_string(c.fixed_z)+" C="+std::to_string(c.candidate_z)+
                        " d="+std::to_string(c.frozen_deadband)+" extra="+std::to_string(c.extra_perceptual_slack)+" soft="+std::to_string(c.artistic_soft_margin)+" excess="+std::to_string(excess(c));
                };
                detail+="; "+describe(i);
                // Diagnostics only: preserve every other protected violation
                // count and a bounded list of the exact source selectors.
                if(protected_check.reason==m11_frozen::NoRegressionReason::protected_component_regressed) {
                    std::size_t rejected=0;
                    double max_relative_excess=0.0;
                    for(std::size_t k=0;k<required_k.size();++k) {
                        const auto single=m11_frozen::verify_frozen_protected_no_regression(
                            std::span<const m11_frozen::ProtectedComponent>{&required_k[k],1},true,true);
                        if(single.reason!=m11_frozen::NoRegressionReason::protected_component_regressed)continue;
                        ++rejected;
                        const auto& component=required_k[k];
                        if(component.frozen_deadband>0.0)
                            max_relative_excess=std::max(max_relative_excess,
                                excess(component)/component.frozen_deadband);
                        if(k!=i&&rejected<=12)detail+="; "+describe(k);
                    }
                    detail+="; protected violations="+std::to_string(rejected)+
                        "; max relative excess="+std::to_string(max_relative_excess);
                }
            }
        }
        return {{},{},AuthoritativeCostReason::missing_actual_candidate_or_protection,std::move(detail)};
    }
    const auto measured=compute_frozen_target_cost(
        population.value->objective_input);
    if(!measured.valid_measured())
        return {{},measured,AuthoritativeCostReason::target_cost_rejected};
    auto key=total_measured_cost(
        measured,input.active_coordinates,input.active_owned_modules,
        input.enabled_artistic_bands,input.canonical_current_tuple,
        input.exact_topology_evidence_identity);
    if(!key)
        return {{},measured,
            AuthoritativeCostReason::invalid_reference_or_complexity};
    if(input.product_balanced_target_ranking) {
        if(!input.independently_measured_fixed)
            return {{},measured,AuthoritativeCostReason::invalid_reference_or_complexity,"balanced ranking requires independent Fixed"};
        const auto& fixed=*input.independently_measured_fixed;
        const auto baseline=diagnostic_native_target_loss(fixed,fixed.measured_fixed,input.amount,input.m08_corrective_mask);
        const auto balanced=balanced_native_target_loss(baseline,measured);
        const auto complexity=complexity_cost(input.active_owned_modules,input.enabled_artistic_bands);
        if(!balanced||!complexity)
            return {{},measured,AuthoritativeCostReason::invalid_reference_or_complexity,"balanced target evidence invalid"};
        const auto displacement=normalized_reference_distance(input.active_coordinates);
        if(!displacement)return {{},measured,AuthoritativeCostReason::invalid_reference_or_complexity};
        // Keep raw Jtarget in the key and diagnostic evidence: tie-breaks
        // and M13 reporting remain unchanged. Only primary ranking differs.
        key->total_j=*balanced+0.02*(*displacement)+0.01*(*complexity);
    }
    // Add nonnegative artistic compromise cost to J, not Jtarget or
    // Achieved. Existing nonnegative lower bound remains conservative.
    for(double domain:artistic_penalty_by_domain)key->total_j+=0.25*domain;
    if(!valid_key(*key))return {{},measured,AuthoritativeCostReason::invalid_reference_or_complexity};
    key->native_prediction=std::make_shared<const NativePredictionSnapshot>(
        NativePredictionSnapshot{input.exact_pair_slots,std::move(bound_k),
                                 input.m08_reporting_requested_domains,
                                 input.native_candidate_resource_identity,
                                 input.native_candidate_generation,
                                 input.native_candidate_ticket,
                                 input.native_m07_generation,
                                 input.native_linked_graph_content,
                                 input.native_execution_graph_content,
                                 input.native_original_definition_authority,
                                 input.native_definition_authority_content,
                                  input.native_independent_full_m16_linear_peak,
                                  input.native_independent_m11_ceiling_db_tp});
    return {std::move(key),measured,AuthoritativeCostReason::measured};
}
} // namespace rgsml::app::l3_automatch::m10_frozen
