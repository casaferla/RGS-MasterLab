#pragma once
#include "l3_canonical_search_experiment.hpp"
#include "l3_canonical_engine_registry.hpp"

namespace rgsml::app::l3_automatch::canonical {
// PE1 internal source contract. References are borrowed from a single
// synchronous host invocation; never retained after the search returns.
// This is not a DLL ABI or the final public engine boundary.
inline constexpr std::uint32_t engine_search_contract_version_v1=engine_v1.selection.contract_version;
struct EngineSearchRequestV1 final {
    const Baseline& baseline;
    const std::vector<SeedStreamEntry>& stream;
    const m10_frozen::TargetCost& fixed;
    const SearchBudget& budget;
    const SeedPermissions& permissions;
    const std::array<bool,4>& corrective;
    double independent_ceiling;
    std::optional<double> target_l01_db;
};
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
