#pragma once
#include "l3_canonical_engine_search_contract.hpp"
#include "l3_canonical_engine_final_proposal.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Qualification-only alternate: bounded seed screen, no IDIR, no
// refinement ledger, no fabricated improvement or Apply authority.
// Uses the same admitted native evaluator and immutable receipt keys.
template<class Evaluate>
[[nodiscard]] inline std::optional<SearchExperiment> run_engine_qualification_seed(
    const EngineSearchRequest& request,Evaluate&& evaluate,
    const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_search_budget(request.budget)||!request.fixed.valid_measured())return {};
    for(const auto& item:request.stream)
        if(item.candidate&&!delta_permitted(request.baseline,*item.candidate,request.permissions))return {};
    SearchExperiment out;
    auto measured=screen_canonical_seeds(request.stream,request.fixed,request.budget.seed_attempts,
        [&](const CandidateDraft& draft){
            ++out.qualification_attempts;
            return std::invoke(evaluate,draft);
        },cancellation);
    if(!measured)return {};
    out.screen=std::move(*measured);
    out.cancelled=out.screen.cancelled;
    return out;
}
// Diagnostic ledger is transitional. The proposal itself requires only
// one measured graph and its authorized coordinate anchor.
[[nodiscard]] inline std::optional<EngineFinalProposal> adapt_qualification_seed_proposal(
    const SearchExperiment& search,const std::vector<SeedStreamEntry>& stream,
    const CoordinateInventory& coordinates) {
    if(search.cancelled||search.no_improvement||!search.screen.winner||
       *search.screen.winner>=stream.size()||!stream[*search.screen.winner].candidate||
       !search.screen.evidence)return {};
    const auto& seed=*stream[*search.screen.winner].candidate;
    if(coordinates.center_identity!=seed.candidate_identity)return {};
    return EngineFinalProposal{{seed,search.screen.evidence->ticket},
        {seed,search.screen.evidence->ticket},coordinates};
}
} // namespace rgsml::app::l3_automatch::canonical
