#pragma once
#include "autoheal_ca_reference.hpp"

namespace rgsml::dsp::internal::ca_study {
// CA3 terminal dispositions are study-only symbolic facts. A failure,
// missing job or unresolved outcome cannot be relabeled unchanged.
enum class Disposition {correction,authorized_unchanged,pending,unresolved,failure};
enum class UnchangedReason {none,no_op,rejected,abstained};
struct Receipt final {
    Binding binding;
    Tag output,derivation,candidate;
    Disposition disposition;
    UnchangedReason unchanged_reason;
    bool complete,current,integrity,resources,verified,stage_authorized;
    bool unchanged_policy,explicit_terminal_disposition,residual_recorded;
    ClassInput assessment;
    std::optional<ReviewEvidence> review;
    std::optional<Consent> consent;
};
struct CommitPremises final {
    bool root_current,plan_current,owner_current,complete,integrity,resources;
    bool publication_authorized,empty_plan_authorized;
};
struct Closure final {
    Tag final_input,final_derivation;
    std::size_t corrections,unchanged;
};
[[nodiscard]] inline bool stage_valid(const Binding& expected,const Receipt& r)noexcept{
    if(r.binding!=expected||!r.complete||!r.current||!r.integrity||!r.resources||
       !r.verified||!r.stage_authorized||!r.output||!r.derivation||
       r.derivation==expected.predecessor)return false;
    const auto classification=classify(r.assessment);
    switch(r.disposition){
    case Disposition::correction:
        if(!r.candidate||r.candidate!=r.output||r.output==expected.input||
           r.unchanged_reason!=UnchangedReason::none)return false;
        if(classification==Classification::automatic_healing)
            return !r.review&&!r.consent;
        return classification==Classification::review_required&&r.review&&r.consent&&
            exact_accept(expected,r.candidate,*r.review,*r.consent);
    case Disposition::authorized_unchanged:
        if(r.output!=expected.input||!r.unchanged_policy||!r.explicit_terminal_disposition||
           !r.residual_recorded)return false;
        switch(r.unchanged_reason){
        case UnchangedReason::no_op:return !r.review&&!r.consent;
        case UnchangedReason::rejected:
            return classification==Classification::review_required&&r.candidate&&
                r.review&&r.consent&&r.review->binding==expected&&
                r.review->candidate==r.candidate&&r.review->actual_render_verified&&
                r.review->render_authorized&&r.review->review_authorized&&
                r.review->pair_verified&&r.review->same_absolute_geometry&&
                r.review->common_gain_verified&&r.consent->binding==expected&&
                r.consent->candidate==r.candidate&&r.consent->decision==Decision::reject;
        case UnchangedReason::abstained:
            return classification==Classification::abstention&&!r.review&&!r.consent;
        default:return false;
        }
    default:return false;
    }
}
// No side effects: returns a prospective closure only. The caller must
// establish all facts anew at the actual owner transaction. No cache,
// pool, worker, owner commit, PREPARED mutation or execution permission.
[[nodiscard]] inline std::optional<Closure> reconcile(const Plan& plan,
    const Plan& current,std::span<const Receipt> receipts,CommitPremises p,
    std::size_t cap,const std::atomic<bool>* cancel=nullptr)noexcept{
    if(!valid_plan(plan,cap,cancel)||!valid_plan(current,cap,cancel)||
       plan.root!=current.root||plan.stages!=current.stages||
       receipts.size()!=plan.stages.size()||
       !p.root_current||!p.plan_current||!p.owner_current||!p.complete||
       !p.integrity||!p.resources||!p.publication_authorized||
       (plan.stages.empty()&&!p.empty_plan_authorized))return {};
    Closure out{plan.root.native_pcm,plan.root.plan,0,0};
    for(std::size_t i=0;i<receipts.size();++i){
        if(stopped(cancel))return {};
        const Binding expected{plan.root,plan.stages[i],i,out.final_derivation,out.final_input};
        const auto& r=receipts[i];
        if(!stage_valid(expected,r))return {};
        // Derivation tags are symbolic distinct prefix identities.
        if(r.derivation==plan.root.plan)return {};
        for(std::size_t j=0;j<i;++j)
            if(stopped(cancel)||r.derivation==receipts[j].derivation)return {};
        out.final_input=r.output;out.final_derivation=r.derivation;
        if(r.disposition==Disposition::correction)++out.corrections;else ++out.unchanged;
    }
    if(stopped(cancel))return {};
    return out;
}
} // namespace rgsml::dsp::internal::ca_study
