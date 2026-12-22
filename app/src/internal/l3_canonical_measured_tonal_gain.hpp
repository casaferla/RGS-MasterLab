#pragma once
#include "l3_canonical_delta_permissions.hpp"
#include "l3_canonical_native_qualification.hpp"
#include "l3_canonical_seed_gain.hpp"
#include <algorithm>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// A separate, budgeted future native qualification is mandatory.
// No extrapolated achieved values, no limiter insertion.
namespace detail {
[[nodiscard]] inline std::optional<CandidateDraft> tonal_gain_from_parent_peak(
    const Baseline& baseline,const CandidateDraft& parent,const SeedPermissions& permissions,
    double ceiling_db_tp,double measured_peak,double positive_l01_residual_db) {
    if(!std::isfinite(ceiling_db_tp)||ceiling_db_tp>0.0||
       !std::isfinite(positive_l01_residual_db)||positive_l01_residual_db<=0.0||
       !std::isfinite(measured_peak)||measured_peak<=0.0||
       !delta_permitted(baseline,parent,permissions)||baseline.inventory.has_p2())return {};
    auto changes=draft_delta(baseline,parent);
    // Causal isolation: only a newly activated or changed ordinary PEQ
    // may be the parent. Do not copy a donor gain or overwrite other DSPs.
    if(!changes||changes->size()!=1U||changes->front().slot!=Slot::peq||
       !parent.chain.instances()[1].active())return {};
    if(!m10_frozen::check_actual_p2_m16_linear_peak(measured_peak,ceiling_db_tp).passes())return {};
    // Scalar headroom is a useful proposal only before an otherwise
    // linear graph; an active nonlinear processor may change its envelope.
    const auto nodes=parent.chain.instances();
    if(nodes.size()!=6U||nodes[2].active()||nodes[3].active()||nodes[4].active())return {};
    const auto& prior=std::get<dsp::GainParameters>(parent.bindings[0].parameters);
    const double current=parent.chain.instances()[0].active()?prior.gain_db():0.0;
    const double room=ceiling_db_tp-20.0*std::log10(measured_peak)-0.1;
    const double delta=(std::min)({positive_l01_residual_db,room,6.0,6.0-current});
    if(!std::isfinite(delta)||delta<=0.0)return {};
    const auto gain=canonical_gain_seed(baseline,delta,GainDestination::input_gain,permissions);
    if(!gain)return {};
    const std::array<SlotEdit,2> edits{*gain,
        SlotEdit{Slot::peq,changes->front().instance,changes->front().after,false}};
    auto next=draft(baseline,edits);
    if(!next||!delta_permitted(baseline,*next,permissions)||
       next->candidate_identity==parent.candidate_identity)return {};
    return next;
}
 } // namespace detail
[[nodiscard]] inline std::optional<CandidateDraft> propose_measured_tonal_gain(
    const Baseline& baseline,const CandidateDraft& parent,const NativeDraftQualification& observed,
    const SeedPermissions& permissions,double ceiling_db_tp,double positive_l01_residual_db) {
    if(!observed.admissible_diagnostic()||observed.ticket.empty()||
       observed.candidate_identity!=parent.candidate_identity||
       observed.pass!=QualificationPass::candidate||!observed.full_m16_peak||
       !observed.independent_ceiling||*observed.independent_ceiling!=ceiling_db_tp)return {};
    return detail::tonal_gain_from_parent_peak(baseline,parent,permissions,ceiling_db_tp,
        *observed.full_m16_peak,positive_l01_residual_db);
}
} // namespace rgsml::app::l3_automatch::canonical
