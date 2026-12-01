#pragma once
#include "l3_canonical_delta_complexity.hpp"
#include "l3_canonical_margin_cost.hpp"
#include "l3_canonical_idir_evidence.hpp"
namespace rgsml::app::l3_automatch::canonical {
struct CanonicalDiagnosticTotal final {
    double raw_target{},balanced_target{},reference_distance{},complexity{},total{};
    std::array<double,4> margin_penalty{};
    DeltaComplexity delta{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Retains all numerical terms but never creates a REF_LINKED M10 key.
// Ownership counting is a proposed canonical policy, not final M10.
[[nodiscard]] inline std::optional<CanonicalDiagnosticTotal> canonical_diagnostic_total(
    const Baseline& baseline,const CandidateDraft& seed,const CandidateDraft& candidate,const NativeDraftQualification& measured,
    const m11_frozen::NativeFixedPopulation& fixed,const CoordinateInventory& original) {
    if(!measured.context||measured.pass!=QualificationPass::candidate||
       measured.context->fixed_ticket!=fixed.exact_fixed_ticket||
       measured.context->fixed_graph!=fixed.exact_fixed_graph_content||
       measured.context->definition_authority!=fixed.exact_definition_authority_content||
       measured.context->generation!=fixed.exact_m07_generation||!measured.admissible_diagnostic())return {};
    const auto& context=*measured.context;
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,context.amount,context.requested);
    if(!gate.valid_current||gate.all_requested_targets_met)return {};
    const auto fixed_target=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,context.amount,gate.corrective);
    const auto measured_target=m10_frozen::diagnostic_native_target_loss(fixed,measured.native_population,context.amount,gate.corrective);
    if(!measured_target.valid_measured()||measured_target.j_target!=measured.target.j_target||
       measured_target.domain_loss!=measured.target.domain_loss||
       measured_target.effective_coverage!=measured.target.effective_coverage)return {};
    // Authenticate the original anchor against the seed, never against
    // a later incumbent with a newly rebased reference.
    if(original.center_identity!=seed.candidate_identity)return {};
    const auto authenticated_seed=idir_rebind_inventory(baseline,seed,original);
    if(!authenticated_seed)return {};
    for(std::size_t i=0;i<original.bindings.size();++i) {
        const auto& a=original.bindings[i];const auto& b=authenticated_seed->bindings[i];
        if(a.initial_physical!=b.initial_physical||a.initial_u!=b.initial_u||a.reference_u!=b.reference_u)return {};
    }
    const auto current=idir_rebind_inventory(baseline,candidate,original);
    if(!current)return {};
    const auto score=idir_diagnostic_score(candidate,measured,fixed_target,original,*current);
    const auto count=delta_complexity(baseline,candidate);
    const auto penalty=canonical_margin_penalties(fixed,measured.native_population,context.amount);
    if(!score||!count||!penalty)return {};
    const auto c=m10_frozen::complexity_cost(count->modules,count->bands);
    if(!c)return {};
    double total=score->diagnostic_j+0.01*(*c);
    for(double p:*penalty)total+=p;
    if(!m10_frozen::quantize_q1e9(total))return {};
    return CanonicalDiagnosticTotal{*measured.target.j_target,score->balanced_target,
        score->reference_distance,*c,total,*penalty,*count};
}
} // namespace rgsml::app::l3_automatch::canonical
