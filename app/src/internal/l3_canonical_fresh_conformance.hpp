#pragma once
#include "l3_canonical_native_qualification.hpp"
#include "l3_m13_fresh_native_population.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct FreshConformance final {
    m13_frozen::M13TwentySevenConformance bindings;
    m13_frozen::FullM08Comparison proximity;
    bool same_context{},independent_ticket{},safety_pass{};
    [[nodiscard]] bool native_numerical_evidence_passed()const noexcept {
        return same_context&&independent_ticket&&safety_pass&&bindings.complete_passing_evidence()&&
            proximity.all_required_pass();
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
    [[nodiscard]] constexpr bool authorizes_verified()const noexcept{return false;}
};
[[nodiscard]] inline FreshConformance compare_fresh_canonical_evidence(
    const NativeDraftQualification& accepted,const NativeDraftQualification& fresh) {
    FreshConformance out;
    out.same_context=accepted.context&&fresh.context&&accepted.context->matches(*fresh.context)&&
        !accepted.candidate_identity.empty()&&accepted.candidate_identity==fresh.candidate_identity;
    out.independent_ticket=accepted.pass==QualificationPass::candidate&&fresh.pass==QualificationPass::fresh_replay&&
        !accepted.ticket.empty()&&!fresh.ticket.empty()&&accepted.ticket!=fresh.ticket;
    if(!out.same_context||!out.independent_ticket)return out;
    const auto ceiling=accepted.context->ceiling;
    out.safety_pass=accepted.admissible_diagnostic()&&fresh.admissible_diagnostic()&&
        accepted.independent_ceiling==ceiling&&fresh.independent_ceiling==ceiling&&
        accepted.full_m16_peak&&fresh.full_m16_peak&&
        m10_frozen::check_actual_p2_m16_linear_peak(*accepted.full_m16_peak,ceiling).passes()&&
        m10_frozen::check_actual_p2_m16_linear_peak(*fresh.full_m16_peak,ceiling).passes();
    const m13_frozen::M13FreshNativePopulation actual{{},fresh.native_population};
    out.bindings=m13_frozen::compare_m13_accepted_and_fresh_native_bindings(
        accepted.native_population,actual,true);
    out.proximity=m13_frozen::compare_m13_accepted_and_fresh_native_proximity(
        accepted.native_population,actual,accepted.context->requested,true).conformance;
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
