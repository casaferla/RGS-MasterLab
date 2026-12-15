#pragma once
#include "dc_reference_ds_selector.hpp"

namespace rgsml::dsp::internal {
// DR1 v0.45: non-issuing private predicates only. No DR2/O2-P1,
// provider, owner, render, actual consent, stage or publication.
enum class DcStudyReviewRoute {certified,explicit_intent};
enum class DcStudyReviewState {withhold,no_candidate,abstain,review_required};
enum class DcStudyRisk {unknown,low,bounded,high};
enum class DcStudyDecision {accept,reject,defer};
struct DcStudyReviewPremises final {
    bool complete,current,bound,policy;
    bool route_authorized,render_authorized,review_authorized,candidate_present;
    bool actual_verified,exact_intent,contrary_evidence,independent_benefit;
    std::array<DcStudyGate,6> gates; // technical,scope/write,verification,risk,impact,evidence
    DcStudyRisk risk;
    std::size_t ordinal;
};
[[nodiscard]] inline DcStudyReviewState dc_dr1_classify(
    DcStudyReviewRoute route,const DcStudyReviewPremises& p,
    bool full_tap,const DcStudyComparison* actual,const DcStudySelection& selection,
    const std::atomic<bool>* cancel=nullptr)noexcept{
    using State=DcStudyReviewState;using Gate=DcStudyGate;using namespace dc_study_detail;
    if(stopped(cancel)||!p.complete||!p.current||!p.bound||!p.policy||
       (route!=DcStudyReviewRoute::certified&&route!=DcStudyReviewRoute::explicit_intent))return State::withhold;
    if(!p.route_authorized||!p.render_authorized||!p.review_authorized)return State::abstain;
    if(!p.candidate_present)return State::no_candidate;
    if(!actual||(actual->interval&&!valid(*actual->interval)))return State::withhold;
    if(!full_tap||!p.actual_verified||actual->no_op||!actual->impact_pass||
       p.contrary_evidence||(p.risk!=DcStudyRisk::low&&p.risk!=DcStudyRisk::bounded)||
       !std::all_of(p.gates.begin(),p.gates.end(),[](auto g){return g==Gate::pass;})||
       (actual->interval&&order(actual->interval->lower,DcStudyScore{})>0))return State::abstain;
    if(route==DcStudyReviewRoute::certified){
        if(!p.independent_benefit||!actual->interval||!actual->interval->upper.negative||
           selection.status!=DcStudySelectionStatus::conditional_winner||selection.winner!=p.ordinal)return State::abstain;
    }else if(!p.exact_intent)return State::abstain;
    return stopped(cancel)?State::withhold:State::review_required;
}
struct DcStudyStagePremises final {
    bool exact_accept_binding,offer_revalidated,current,actual_verified_again,stage_authorized;
    DcStudyDecision decision;
};
// Predicate only: does not issue, accept or stage anything.
[[nodiscard]] inline bool dc_dr1_stage(
    DcStudyReviewRoute route,const DcStudyReviewPremises& review,bool full_tap,
    const DcStudyComparison* actual,const DcStudySelection& selection,
    const DcStudyStagePremises& p,const std::atomic<bool>* cancel=nullptr)noexcept{
    return p.exact_accept_binding&&p.offer_revalidated&&p.current&&p.actual_verified_again&&
        p.stage_authorized&&p.decision==DcStudyDecision::accept&&
        dc_dr1_classify(route,review,full_tap,actual,selection,cancel)==DcStudyReviewState::review_required&&
        !dc_study_detail::stopped(cancel);
}
} // namespace rgsml::dsp::internal
