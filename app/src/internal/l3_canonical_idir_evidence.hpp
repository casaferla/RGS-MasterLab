#pragma once
#include "l3_canonical_native_qualification.hpp"
#include "l3_native_residual_reconcile.hpp"
#include "l3_canonical_idir_anchors.hpp"
#include "l3_canonical_idir_policy.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct IDIRDiagnosticScore final {
    double balanced_target{};
    double reference_distance{};
    double diagnostic_j{};
};
// Not the authoritative M10 comparator: no complexity/margin cost or
// M13 receipt. A controlled same-topology experiment, never Apply.
[[nodiscard]] inline std::optional<IDIRDiagnosticScore> idir_diagnostic_score(
    const CandidateDraft& draft,const NativeDraftQualification& measured,
    const m10_frozen::TargetCost& fixed,const CoordinateInventory& original,
    const CoordinateInventory& current) {
    if(draft.candidate_identity.empty()||measured.candidate_identity!=draft.candidate_identity||
       measured.ticket.empty()||current.center_identity!=draft.candidate_identity||
       !measured.admissible_diagnostic()||
       measured.target.effective_coverage!=fixed.effective_coverage||
       !reconcile_binding_residuals(measured.residuals,measured.target))return {};
    const auto balanced=m10_frozen::balanced_native_target_loss(fixed,measured.target);
    const auto r=idir_reference_distance(original,current);
    if(!balanced||!r)return {};
    const double j=*balanced+0.02*(*r);
    if(!std::isfinite(j))return {};
    return IDIRDiagnosticScore{*balanced,*r,j};
}
[[nodiscard]] inline bool idir_strict_improvement(const IDIRDiagnosticScore& prior,
    const IDIRDiagnosticScore& candidate,double minimum) noexcept {
    if(!std::isfinite(prior.diagnostic_j)||!std::isfinite(candidate.diagnostic_j)||
       !std::isfinite(prior.balanced_target)||!std::isfinite(candidate.balanced_target)||
       !std::isfinite(minimum)||minimum<0.0)return false;
    return prior.diagnostic_j-candidate.diagnostic_j>minimum&&
        candidate.balanced_target<prior.balanced_target;
}
} // namespace rgsml::app::l3_automatch::canonical
