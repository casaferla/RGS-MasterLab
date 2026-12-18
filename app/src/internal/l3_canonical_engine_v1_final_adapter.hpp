#pragma once
#include "l3_canonical_engine_final_proposal.hpp"
#include "l3_canonical_search_experiment.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Adapter from the historical V1 diagnostic ledger. Do not expose its
// seed/refinement layout as the generic engine's final proposal format.
[[nodiscard]] inline std::optional<EngineFinalProposal> adapt_v1_final_proposal(
    const SearchExperiment& search,const std::vector<SeedStreamEntry>& stream) {
    if(search.host_strategy_proposal) {
        const auto& proposal=*search.host_strategy_proposal;
        if(search.cancelled||search.no_improvement||proposal.anchor.candidate_identity.empty()||
           proposal.candidate.candidate_identity.empty()||proposal.anchor_ticket.empty()||
           proposal.candidate_ticket.empty()||
           proposal.coordinates.center_identity!=proposal.anchor.candidate_identity)return {};
        return EngineFinalProposal{{proposal.anchor,proposal.anchor_ticket},
            {proposal.candidate,proposal.candidate_ticket},proposal.coordinates};
    }
    if(search.cancelled||search.no_improvement||!search.refinement||!search.original_anchor||
       search.refinement_seed.has_value()!=search.refinement_evidence.has_value())return {};
    const CandidateDraft* seed=nullptr;
    const NativeDraftQualification* evidence=nullptr;
    if(search.refinement_seed) {
        seed=&*search.refinement_seed;
        evidence=&*search.refinement_evidence;
    }else{
        if(!search.screen.winner||*search.screen.winner>=stream.size()||
           !stream[*search.screen.winner].candidate||!search.screen.evidence)return {};
        seed=&*stream[*search.screen.winner].candidate;
        evidence=&*search.screen.evidence;
    }
    return EngineFinalProposal{{*seed,evidence->ticket},
        {search.refinement->incumbent,search.refinement->evidence.ticket},*search.original_anchor};
}
} // namespace rgsml::app::l3_automatch::canonical
