#pragma once
#include "l3_canonical_mixed_ordinary_seed_stream.hpp"
#include "l3_canonical_search_budget.hpp"
#include <atomic>

namespace rgsml::app::l3_automatch::canonical {
// Common candidate-generation input, borrowed before native evaluation.
// Graph legality and receipt authority belong to the host. A strategy may
// choose only existing probes or generate additions; no V1 bank required.
struct EngineSeedRequest final {
    const Baseline& baseline;
    std::int64_t sample_rate;
    const std::array<bool,4>& corrective;
    double independent_ceiling;
    const SearchBudget& budget;
    const SeedPermissions& permissions;
    std::span<const core::Uuid> project_ids;
    std::optional<m09_frozen::NativeP2CoordinatePolicy> p2_policy;
};
} // namespace rgsml::app::l3_automatch::canonical
