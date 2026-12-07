#pragma once
#include "l3_canonical_host_receipt_store.hpp"
#include "l3_canonical_host_engine_result_shape.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Replace strategy-owned copies with authentic host evidence. The ticket
// and exact candidate identity are lookup keys, never authority by themselves.
// Context is compared against the immutable invocation admitted by the host.
[[nodiscard]] inline bool restore_host_engine_evidence(
    SearchExperiment& result,const std::vector<SeedStreamEntry>& stream,
    const QualificationContext& context,
    const HostReceiptStore<NativeDraftQualification>& receipts) {
    const auto restore=[&](const CandidateDraft& draft,NativeDraftQualification& claimed) {
        const auto authentic=receipts.find_unique([&](const auto& observed){
            return observed.ticket==claimed.ticket&&
                observed.candidate_identity==draft.candidate_identity&&
                observed.context&&observed.context->matches(context)&&
                observed.pass==QualificationPass::candidate&&observed.admissible_diagnostic();
        });
        if(!authentic)return false;
        claimed=*authentic;
        return true;
    };
    if(result.screen.winner) {
        const auto i=*result.screen.winner;
        if(i>=stream.size()||!stream[i].candidate||!result.screen.evidence||
           !restore(*stream[i].candidate,*result.screen.evidence))return false;
    }
    if(result.mbeq_repairs&&result.mbeq_repairs->winner){
        auto& round=*result.mbeq_repairs;
        const auto i=*round.winner;
        if(i>=round.attempts.size()||!round.evidence||
           !restore(round.attempts[i].proposal.draft,*round.evidence))return false;
    }
    if(result.refinement_seed) {
        if(!result.refinement_evidence||
           !restore(*result.refinement_seed,*result.refinement_evidence))return false;
    }
    if(result.discarded_refinement){
        if(!result.complements||!result.complements->tonal_alternate||
           !result.complements->tonal_alternate_evidence)return false;
        const auto i=*result.complements->tonal_alternate;
        if(i>=result.complements->attempts.size()||
           !restore(result.complements->attempts[i].proposal.draft,*result.complements->tonal_alternate_evidence))return false;
    }
    if(result.refinement&&!restore(result.refinement->incumbent,result.refinement->evidence))return false;
    return true;
}
} // namespace rgsml::app::l3_automatch::canonical
