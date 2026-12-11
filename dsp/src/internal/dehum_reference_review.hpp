#pragma once
#include <cmath>
#include <optional>

namespace rgsml::dsp::internal {
// RE2/TR2 symbolic, private reference only. All premises are supplied
// by the study caller; this code cannot authenticate or issue them.
// Explicit route selection: never an automatic fallback from RE2 to TR2.
enum class DehumReferenceReviewRoute { certified, explicit_intent };
enum class DehumReferenceReviewState { withhold, no_candidate, abstain, review_required };
struct DehumReferenceReviewPremises final {
    bool complete,current,exact_binding,cancelled;
    bool candidate_present;
    bool private_render_verified,review_authorized;
    bool independent_risk_policy,risk_admissible,contrary_evidence;
    std::optional<bool> technical,spectral,local;
    // RE2 only: certified selection and independently justified evidence.
    bool certified_selector_winner,independent_causal_evidence;
    std::optional<double> certified_upper;
    // TR2 only: independently authorized impact policy and actual impact.
    bool exact_human_intent,independent_impact_policy;
    std::optional<bool> impact;
};
[[nodiscard]] inline DehumReferenceReviewState classify_dehum_reference_review(
    DehumReferenceReviewRoute route,const DehumReferenceReviewPremises& p) noexcept
{
    using State=DehumReferenceReviewState;
    if(!p.complete||!p.current||!p.exact_binding||p.cancelled)return State::withhold;
    if(route!=DehumReferenceReviewRoute::certified&&
       route!=DehumReferenceReviewRoute::explicit_intent)return State::withhold;
    if(!p.candidate_present)return State::no_candidate;
    const auto pass=[](std::optional<bool> v){return v.has_value()&&*v;};
    if(!p.private_render_verified||!p.review_authorized||!p.independent_risk_policy||
       !p.risk_admissible||p.contrary_evidence||!pass(p.technical)||
       !pass(p.spectral)||!pass(p.local))return State::abstain;
    if(route==DehumReferenceReviewRoute::certified){
        if(!p.certified_selector_winner||!p.independent_causal_evidence||
           !p.certified_upper||!std::isfinite(*p.certified_upper)||
           !(*p.certified_upper<0.))return State::abstain;
    }else{
        if(!p.exact_human_intent||!p.independent_impact_policy||
           !pass(p.impact))return State::abstain;
    }
    // A prospective classification, not consent, staging, owner
    // publication, a production status, or a request to play audio.
    return State::review_required;
}
}
