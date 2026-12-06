#pragma once
#include "l3_canonical_native_qualification.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Compact measurement ledger, not the native population or render PCM.
// An unavailable observation is distinct from a measured failed gate.
struct AttemptObservation final {
    std::optional<double> raw_target,full_m16_peak;
    std::array<std::optional<double>,4> domain_target,domain_proximity;
    bool peak_pass{},protected_pass{},stereo_required{},stereo_pass{};
    m10_frozen::P2ActualM16SafetyReason peak_reason{m10_frozen::P2ActualM16SafetyReason::unbound_or_invalid_source};
    std::optional<double> independent_ceiling;
    std::optional<double> measured_l01_db{};
    std::shared_ptr<const m11_frozen::ProtectionShadow> protection_shadow{};
    std::optional<m11_frozen::NativeStereoSafetyResult> stereo_reason{};
    std::optional<m11_frozen::NativeStereoRawSafety> stereo_raw{};
    m11_frozen::NoRegressionResult protected_reason{};
    // Preserve native close-population evidence even for rejected
    // exploratory trials. Reporting only; never consulted by selection.
    std::array<m08_frozen::DomainDistanceEvidence,4> native_distances{};
    std::array<std::optional<double>,4> native_coverage{};
    bool native_population_current{};
};
[[nodiscard]] inline AttemptObservation summarize_attempt(const NativeDraftQualification& evidence) {
    AttemptObservation out;
    out.raw_target=evidence.target.j_target;
    out.native_population_current=evidence.proximity.canonical_population_current;
    out.native_distances=evidence.proximity.distances;
    for(std::size_t i=0;i<out.native_coverage.size();++i)
        out.native_coverage[i]=evidence.proximity.domains[i].effective_coverage;
    out.full_m16_peak=evidence.full_m16_peak;
    out.domain_target=evidence.target.domain_loss;
    for(std::size_t i=0;i<out.domain_proximity.size();++i)
        if(evidence.proximity.domains[i].proximity.comparable())
            out.domain_proximity[i]=evidence.proximity.domains[i].proximity.raw;
    out.peak_pass=evidence.safety.peak.passes();
    out.peak_reason=evidence.safety.peak.reason;
    out.independent_ceiling=evidence.independent_ceiling;
    // Preserve only the measured scalar, never synthesize an observation
    // from peak, Gain settings or an absent native binding.
    for(const auto& slot:evidence.native_population) {
        if(slot.binding_id!="rgsml.reference-match.binding.loudness.l01")continue;
        if(slot.configured.size()==1U) {
            const auto& c=slot.configured.front();
            if(c.current_valid&&c.current_candidate_z&&std::isfinite(*c.current_candidate_z))
                out.measured_l01_db=*c.current_candidate_z;
        }
        break;
    }
    out.protected_pass=evidence.safety.protected_k.is_admissible();
    out.stereo_required=evidence.safety.stereo_required;
    out.stereo_pass=!out.stereo_required||(evidence.safety.stereo&&evidence.safety.stereo->passes_hard_gate());
    out.protection_shadow=evidence.protection_shadow;
    out.stereo_reason=evidence.safety.stereo;
    out.stereo_raw=evidence.safety.stereo_raw;
    out.protected_reason=evidence.safety.protected_k;
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
