#pragma once
#include "impulse_reference_uncertainty.hpp"
#include "impulse_reference_selector.hpp"

namespace rgsml::dsp::internal {
// IR2 v0.35: distinct prospective review routes, no automatic fallback.
// Trusted structured symbolic facts only, not owner-authenticated receipts.
enum class ImpulseReviewRoute {certified,explicit_intent};
enum class ImpulseReviewState {withhold,no_candidate,abstain,review_required};
enum class ImpulseReviewRisk {unknown,low,bounded,high};
enum class ImpulseReviewDecision {accept,reject,defer};
struct ImpulseReviewPremises final {
    bool complete,current,exact_binding,policy;
    bool candidate_present,actual_private_render_verified,private_render_authorized,review_authorized;
    // Technical, dependency coverage, write permission, verification,
    // independent local risk, impact. No actual providers are implied.
    std::array<ImpulseSelectionGate,6> gates;
    ImpulseReviewRisk risk;
    bool contrary_evidence;
    std::optional<ImpulseScoreInterval> benefit;
    bool independently_justified_benefit;
    std::size_t candidate_ordinal;
    ImpulseSelectionResult selection;
    bool exact_human_intent;
};
[[nodiscard]] inline ImpulseReviewState impulse_ir2_review(
    ImpulseReviewRoute route,const ImpulseReviewPremises& p,
    const std::atomic<bool>* cancel=nullptr)noexcept{
    using State=ImpulseReviewState;
    using Gate=ImpulseSelectionGate;
    using namespace impulse_score_detail;
    if(stopped(cancel)||!p.complete||!p.current||!p.exact_binding||!p.policy||
       (route!=ImpulseReviewRoute::certified&&route!=ImpulseReviewRoute::explicit_intent))return State::withhold;
    if(!p.candidate_present)return State::no_candidate;
    if(p.benefit&&!valid(*p.benefit))return State::withhold;
    if(!p.actual_private_render_verified||!p.private_render_authorized||!p.review_authorized||
       p.contrary_evidence||(p.risk!=ImpulseReviewRisk::low&&p.risk!=ImpulseReviewRisk::bounded)||
       !std::all_of(p.gates.begin(),p.gates.end(),[](auto g){return g==Gate::pass;})||
       (p.benefit&&order(p.benefit->lower,ImpulseScore{})>0))return State::abstain;
    if(route==ImpulseReviewRoute::certified){
        if(p.selection.status!=ImpulseSelectionStatus::conditional_winner||
           p.selection.winner!=p.candidate_ordinal||!p.independently_justified_benefit||
           !p.benefit||!p.benefit->upper.negative)return State::abstain;
    }else if(!p.exact_human_intent)return State::abstain;
    if(stopped(cancel))return State::withhold;
    return State::review_required;
}
struct ImpulseReviewStagePremises final {
    bool offer_revalidated,current_binding,actual_result_verified,stage_authorized,decision_exact_bound;
    ImpulseReviewDecision decision;
};
// This is a private eligibility predicate, not a stage or CA3 action.
// Exact human intent never substitutes for separately bound acceptance.
[[nodiscard]] inline bool impulse_ir2_stage(
    ImpulseReviewRoute route,const ImpulseReviewPremises& review,
    const ImpulseReviewStagePremises& stage,const std::atomic<bool>* cancel=nullptr)noexcept{
    using impulse_score_detail::stopped;
    return !stopped(cancel)&&stage.offer_revalidated&&stage.current_binding&&
        stage.actual_result_verified&&stage.stage_authorized&&stage.decision_exact_bound&&
        stage.decision==ImpulseReviewDecision::accept&&
        impulse_ir2_review(route,review,cancel)==ImpulseReviewState::review_required&&!stopped(cancel);
}
} // namespace rgsml::dsp::internal
