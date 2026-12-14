#pragma once
#include <array>
#include <cstdint>

namespace rgsml::app::internal {
// DR1/DR2 prospective non-issuing INTENT branch. These inputs are
// symbolic; even all PASS cannot authenticate a policy, grant render
// permission, create an offer, accept it or publish PREPARED.
// CERTIFIED/DS1 winner selection is not part of this O2-only contract.
struct RpDcO2ReviewContract final {
    enum class Gate : std::uint8_t {unknown,pass,fail};
    enum class Risk : std::uint8_t {unknown,low,bounded,unbounded};
    enum class Benefit : std::uint8_t {unavailable,lower_not_positive,positive_lower};
    enum class Disposition : std::uint8_t {refused,unresolved,prospective_review_required};
    struct Authority final {
        Gate route{Gate::unknown},render{Gate::unknown},review{Gate::unknown};
    };
    struct HardGates final {
        Gate technical{Gate::unknown},scope_write{Gate::unknown},
            actual_verification{Gate::unknown},independent_local_risk{Gate::unknown},
            ds2_impact{Gate::unknown},independent_evidence_admissibility{Gate::unknown};
    };
    struct CandidateFacts final {
        bool current_exact{},complete_full_tap{},numeric_change{},
            explicit_exact_intent{},common_gain_sample_check{};
    };
    [[nodiscard]] static Disposition classify_intent(const CandidateFacts& facts,
        const Authority& authority,const HardGates& gates,
        Risk risk=Risk::unknown,Benefit benefit=Benefit::unavailable) noexcept {
        if(!facts.current_exact||!facts.complete_full_tap||!facts.numeric_change||
           !facts.explicit_exact_intent||!facts.common_gain_sample_check)return Disposition::refused;
        if(risk==Risk::unbounded||benefit==Benefit::positive_lower)return Disposition::refused;
        if(risk!=Risk::unknown&&risk!=Risk::low&&risk!=Risk::bounded)return Disposition::refused;
        if(benefit!=Benefit::unavailable&&benefit!=Benefit::lower_not_positive)return Disposition::refused;
        const std::array<Gate,9> required{authority.route,authority.render,authority.review,
            gates.technical,gates.scope_write,gates.actual_verification,gates.independent_local_risk,
            gates.ds2_impact,gates.independent_evidence_admissibility};
        bool unresolved=risk==Risk::unknown;
        for(const auto gate:required){
            if(gate==Gate::fail)return Disposition::refused;
            if(gate==Gate::unknown)unresolved=true;
            else if(gate!=Gate::pass)return Disposition::refused;
        }
        // Unknown benefit is not a benefit claim and cannot replace any
        // independent evidence/impact/risk gate. Even this positive
        // prospective result is NOT an issued offer or stage authority.
        return unresolved?Disposition::unresolved:Disposition::prospective_review_required;
    }
};
} // namespace rgsml::app::internal
