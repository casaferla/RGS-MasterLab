#pragma once
#include "l3_canonical_search_experiment.hpp"
#include "l3_canonical_engine_registry.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Versioned internal strategy contract. All references are borrowed
// from one synchronous host invocation, never retained by an engine.
// The current SearchExperiment result is a transitional V1-shaped
// representation; the host receipt store owns its numerical authority.
inline constexpr std::uint32_t engine_search_contract_version_v1=engine_v1.selection.contract_version;
struct EngineSearchRequest final {
    const Baseline& baseline;
    const std::vector<SeedStreamEntry>& stream;
    const m10_frozen::TargetCost& fixed;
    const SearchBudget& budget;
    const SeedPermissions& permissions;
    const std::array<bool,4>& corrective;
    double independent_ceiling;
    std::optional<double> target_l01_db;
};
using EngineSearchRequestV1=EngineSearchRequest;
} // namespace rgsml::app::l3_automatch::canonical
