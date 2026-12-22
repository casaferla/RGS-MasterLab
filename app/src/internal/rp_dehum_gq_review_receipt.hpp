#pragma once
#include "rp_dehum_gq_reference.hpp"
#include "../../../dsp/src/internal/dehum_reference_review.hpp"

namespace rgsml::app::internal {
// Private prospective review classification over the actual GQ2 receipt.
// A caller must still supply independently established and exact-bound
// render verification, risk, impact, intent and review authorization.
// No transport, consent, public status or implicit route fallback.
[[nodiscard]] inline dsp::internal::DehumReferenceReviewState
dehum_gq_reference_review_receipt(
    const dsp::internal::DehumReferenceIntegratedSearch& search,
    const DehumGQConditionalStudy& study,std::size_t ordinal,
    dsp::internal::DehumReferenceReviewRoute route,
    dsp::internal::DehumReferenceReviewPremises premises,
    const std::atomic<bool>* cancellation=nullptr)
{
    using namespace dsp::internal;
    using State=DehumReferenceReviewState;
    const auto stopped=[&]{return premises.cancelled||
        (cancellation&&cancellation->load(std::memory_order_acquire));};
    if(stopped()||!premises.complete||!premises.current||!premises.exact_binding||
       ordinal>=search.plans.size()||study.frames==0||
       (study.channels!=1&&study.channels!=2)||
       study.frames>(std::numeric_limits<std::size_t>::max)()/study.channels||
       study.receipts.size()!=search.plans.size()||
       study.candidate_digests.size()!=search.plans.size())return State::withhold;
    const auto per_plan=study.frames*study.channels;
    if(search.plans.size()>(std::numeric_limits<std::size_t>::max)()/per_plan||
       study.evaluated_samples!=search.plans.size()*per_plan)return State::withhold;
    for(std::size_t i=0;i<study.receipts.size();++i)
        if(stopped()||study.receipts[i].ordinal!=i||search.plans[i].ordinal!=i)return State::withhold;
    const auto selected=dehum_reference_reconcile_receipts(search,study.receipts,
        true,true,true,true,cancellation);
    if(!selected||stopped()||selected->winner_ordinal!=study.selection.winner_ordinal||
       selected->unresolved!=study.selection.unresolved)return State::withhold;
    const auto& receipt=study.receipts[ordinal];
    // External claims cannot substitute for measured hard gates or
    // the exact selected ordinal and represented certified upper.
    // Preserve more restrictive external gates, never upgrade UNKNOWN.
    const auto both=[](std::optional<bool> a,std::optional<bool> b)->std::optional<bool>{
        if(a==false||b==false)return false;
        if(!a||!b)return {};
        return true;
    };
    premises.technical=both(premises.technical,receipt.technical);
    premises.spectral=both(premises.spectral,receipt.spectral);
    premises.local=both(premises.local,receipt.local);
    premises.certified_selector_winner=premises.certified_selector_winner&&
        selected->winner_ordinal==ordinal;
    // The independently bound caller must agree exactly with the
    // receipt; no substitute tighter upper or inferred proof.
    if(premises.certified_upper!=receipt.certified_upper)premises.certified_upper.reset();
    return classify_dehum_reference_review(route,premises);
}
}
