#pragma once
#include "l3_canonical_engine_search_contract.hpp"

namespace rgsml::app::l3_automatch::canonical {
// The callbacks are host services: evaluation authenticates the trial,
// coordinates derive the allowed anchor. Neither grants Apply authority.
// Resource/cancellation/progress are borrowed, unchanged from V1.
template<class Evaluate,class Coordinates>
[[nodiscard]] inline std::optional<SearchExperiment> run_engine_v1_search(
    const EngineSearchRequestV1& request,Evaluate&& evaluate,Coordinates&& coordinates,
    const std::atomic<bool>* cancellation=nullptr,SeedParallelContext* parallel=nullptr,
    IncumbentPreview* preview=nullptr) {
    return run_search_experiment(request.baseline,request.stream,request.fixed,
        request.budget,request.permissions,evaluate,coordinates,cancellation,parallel,
        request.corrective,request.independent_ceiling,request.target_l01_db,preview);
}
} // namespace rgsml::app::l3_automatch::canonical
