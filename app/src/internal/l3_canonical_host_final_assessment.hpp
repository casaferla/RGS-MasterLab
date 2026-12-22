#pragma once
#include "l3_canonical_engine_final_proposal.hpp"
#include "l3_canonical_host_receipt_store.hpp"
#include "l3_canonical_search_final_choice.hpp"
#include "l3_canonical_search_coordinates.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Numerical authority is host-owned, not supplied by an engine.
// Validation does not render or authorize Apply; the independent fresh
// replay and subsequent Product transaction remain mandatory.
struct HostFinalAssessment final {
    HostReceiptStore<NativeDraftQualification>::Receipt anchor_evidence,candidate_evidence;
    CanonicalDiagnosticTotal anchor_total,candidate_total;
};

[[nodiscard]] inline std::optional<HostFinalAssessment> assess_host_final_proposal(
    const EngineFinalProposal& proposal,const Baseline& baseline,
    const m10_frozen::P2NativeProductWorkerScope& owners,
    const m11_frozen::NativeFixedPopulation& fixed,const QualificationContext& context,
    const SeedPermissions& permissions,const HostReceiptStore<NativeDraftQualification>& receipts) {
    const auto resolve=[&](const EngineMeasuredOffer& offer){
        using Receipt=HostReceiptStore<NativeDraftQualification>::Receipt;
        if(!delta_permitted(baseline,offer.draft,permissions))return Receipt{};
        const auto job=NativeDraftJob::recreate(baseline,offer.draft,owners);
        if(!job)return Receipt{};
        const auto ticket=qualification_ticket(*job,owners,context.generation,fixed.exact_fixed_ticket);
        if(!ticket||std::string_view(*ticket)!=offer.receipt_ticket)return Receipt{};
        return receipts.find_unique([&](const auto& observed){
            return observed.ticket==*ticket&&observed.candidate_identity==offer.draft.candidate_identity&&
                observed.context&&observed.context->matches(context)&&
                observed.pass==QualificationPass::candidate&&observed.admissible_diagnostic();
        });
    };
    const auto anchor=resolve(proposal.anchor);
    const auto candidate=resolve(proposal.candidate);
    if(!anchor||!candidate||!owners.current_prepared||
       proposal.coordinates.sample_rate!=owners.current_prepared->view().format().sample_rate().value()||
       proposal.coordinates.center_identity!=proposal.anchor.draft.candidate_identity)return {};
    std::vector<CoordinateRequest> requests;
    for(const auto& item:proposal.coordinates.bindings)requests.push_back(item.request);
    const auto approved=search_coordinates(baseline,proposal.anchor.draft,requests,
        proposal.coordinates.sample_rate,permissions);
    if(!approved||approved->bindings.size()!=proposal.coordinates.bindings.size())return {};
    for(std::size_t i=0;i<approved->bindings.size();++i) {
        const auto& a=proposal.coordinates.bindings[i];const auto& b=approved->bindings[i];
        if(a.initial_physical!=b.initial_physical||a.initial_u!=b.initial_u||a.reference_u!=b.reference_u||
           a.weight!=b.weight||a.transform.kind()!=b.transform.kind()||
           a.transform.lower()!=b.transform.lower()||a.transform.upper()!=b.transform.upper())return {};
    }
    const auto anchor_total=canonical_diagnostic_total(baseline,proposal.anchor.draft,
        proposal.anchor.draft,*anchor,fixed,*approved);
    const auto candidate_total=canonical_diagnostic_total(baseline,proposal.anchor.draft,
        proposal.candidate.draft,*candidate,fixed,*approved);
    if(!anchor_total||!candidate_total)return {};
    return HostFinalAssessment{anchor,candidate,*anchor_total,*candidate_total};
}
} // namespace rgsml::app::l3_automatch::canonical
