#pragma once
#include "noise_reference_impact.hpp"
#include "noise_reference_selector.hpp"
#include "dehum_reference_audition.hpp"

namespace rgsml::dsp::internal {
// NR2 private prospective reference only. Supplied flags are symbolic,
// never authentication, actual owner authorization, consent or CA3 publication.
enum class NoiseReviewRoute {certified,explicit_intent};
enum class NoiseReviewState {withhold,no_candidate,abstain,review_required};
enum class NoiseReviewRisk {unknown,low,bounded,high};
enum class NoiseReviewDecision {accept,reject,defer};
struct NoiseReviewPremises final {
    bool complete,current,exact_binding,policy;
    bool candidate_present,private_render_authorized,review_authorized;
    // technical, dependency/profile, write permission, actual render
    // verification, independent local risk, NR1 impact.
    std::array<NoiseSelectionGate,6> gates;
    NoiseReviewRisk risk;
    bool contrary_evidence;
    std::optional<NoiseScoreInterval> benefit;
    bool independently_justified_benefit;
    std::size_t candidate_ordinal;
    NoiseSelectionResult selection;
    bool exact_human_intent;
};
[[nodiscard]] inline NoiseReviewState noise_nr2_review(
    NoiseReviewRoute route,const NoiseReviewPremises& p,
    const std::atomic<bool>* cancellation=nullptr)noexcept{
    using State=NoiseReviewState;
    using Gate=NoiseSelectionGate;
    using noise_bank_detail::stopped;
    using namespace noise_selection_detail;
    if(stopped(cancellation)||!p.complete||!p.current||!p.exact_binding||!p.policy||
       (route!=NoiseReviewRoute::certified&&route!=NoiseReviewRoute::explicit_intent))return State::withhold;
    if(!p.candidate_present)return State::no_candidate;
    if(p.benefit&&!valid(*p.benefit))return State::withhold;
    if(!p.private_render_authorized||!p.review_authorized||p.contrary_evidence||
       (p.risk!=NoiseReviewRisk::low&&p.risk!=NoiseReviewRisk::bounded)||
       !std::all_of(p.gates.begin(),p.gates.end(),[](auto g){return g==Gate::pass;})||
       (p.benefit&&order(p.benefit->lower,NoiseScore{})>0))return State::abstain;
    if(route==NoiseReviewRoute::certified){
        if(p.selection.status!=NoiseSelectionStatus::conditional_winner||
           p.selection.winner!=p.candidate_ordinal||!p.independently_justified_benefit||
           !p.benefit||!p.benefit->upper.negative)return State::abstain;
    }else if(!p.exact_human_intent)return State::abstain;
    if(stopped(cancellation))return State::withhold;
    return State::review_required;
}
struct NoiseReviewStagePremises final {
    bool offer_revalidated,current_binding,actual_result_verified,stage_authorized,decision_exact_bound;
    NoiseReviewDecision decision;
};
[[nodiscard]] inline bool noise_nr2_stage(
    NoiseReviewRoute route,const NoiseReviewPremises& review,const NoiseReviewStagePremises& stage,
    const std::atomic<bool>* cancellation=nullptr)noexcept{
    return !noise_bank_detail::stopped(cancellation)&&stage.offer_revalidated&&stage.current_binding&&
        stage.actual_result_verified&&stage.stage_authorized&&stage.decision_exact_bound&&
        stage.decision==NoiseReviewDecision::accept&&
        noise_nr2_review(route,review,cancellation)==NoiseReviewState::review_required&&
        !noise_bank_detail::stopped(cancellation);
}
// Same native crop and exact common gain; no independent normalization,
// time shift or rerender. Reuse arithmetic projection primitive only,
// not Dehum AP permissions or policy. Full pair finite preflight.
struct NoiseReviewPair final {
    std::size_t begin,end;
    std::uint64_t native_rate;
    double common_gain;
    std::vector<std::vector<double>> a,b;
};
[[nodiscard]] inline std::optional<NoiseReviewPair> noise_nr2_audition(
    std::span<const std::span<const double>> x,std::span<const std::span<const double>> y,
    std::uint64_t rate,std::size_t begin,std::size_t end,double common_gain,
    bool exact_actual_pair,bool review_authorized,std::size_t sample_cap,
    const std::atomic<bool>* cancellation=nullptr){
    using noise_bank_detail::stopped;
    if(stopped(cancellation)||!exact_actual_pair||!review_authorized||
       (rate!=44100&&rate!=48000&&rate!=88200&&rate!=96000&&rate!=176400&&rate!=192000)||
       (x.size()!=1&&x.size()!=2)||x.size()!=y.size()||x.front().empty()||
       begin>=end||end>x.front().size()||x.front().size()>sample_cap/(2*x.size())||
       !std::isfinite(common_gain)||common_gain<=0.||common_gain>1.)return {};
    const auto n=x.front().size();
    for(std::size_t ch=0;ch<x.size();++ch){
        if(x[ch].size()!=n||y[ch].size()!=n)return {};
        for(std::size_t i=0;i<n;++i)
            if(stopped(cancellation)||!std::isfinite(x[ch][i])||!std::isfinite(y[ch][i]))return {};
    }
    try{
        NoiseReviewPair out{begin,end,rate,common_gain,{},{}};
        for(std::size_t ch=0;ch<x.size();++ch){
            std::vector<double> a,b;
            a.reserve(end-begin);b.reserve(end-begin);
            for(std::size_t i=begin;i<end;++i){
                if(stopped(cancellation))return {};
                const auto aa=dehum_audition_detail::project_sample(x[ch][i],common_gain);
                const auto bb=dehum_audition_detail::project_sample(y[ch][i],common_gain);
                if(!aa||!bb)return {};
                a.push_back(*aa);b.push_back(*bb);
            }
            out.a.push_back(std::move(a));out.b.push_back(std::move(b));
        }
        if(stopped(cancellation))return {};
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
