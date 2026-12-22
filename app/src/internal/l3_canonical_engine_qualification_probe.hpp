#pragma once
#include "l3_canonical_engine_search_contract.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Deliberately non-optimizing second implementation for qualification.
// Evaluate at most one ordinary draft through the SAME host service;
// retain the observed diagnostic outcome, but never propose final Apply.
// This does not claim that Fixed meets the reference or is optimal.
template<class Evaluate>
[[nodiscard]] inline std::optional<SearchExperiment> run_engine_qualification_probe(
    const EngineSearchRequest& request,Evaluate&& evaluate,
    const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_search_budget(request.budget)||!request.fixed.valid_measured())return {};
    for(const auto& item:request.stream)
        if(item.candidate&&!delta_permitted(request.baseline,*item.candidate,request.permissions))return {};
    SearchExperiment out;
    auto measured=screen_canonical_seeds(request.stream,request.fixed,1U,
        [&](const CandidateDraft& draft){
            ++out.qualification_attempts;
            return std::invoke(evaluate,draft);
        },cancellation);
    if(!measured)return {};
    out.screen=std::move(*measured);
    out.cancelled=out.screen.cancelled;
    out.refinement_unavailable=out.screen.winner.has_value();
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
