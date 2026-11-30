#pragma once
#include "offline_lane_governor.hpp"
#include "offline_resource_ledger.hpp"
namespace rgsml::app::offline {
// Composes the governor with the caller's existing ledger; no separate
// accounting authority, no allocation, no solver permission.
[[nodiscard]] inline LaneDecision observe_resource_decision(
    LaneGovernor& governor,const LanePolicy& policy,const ResourceLedger& ledger,
    ResourceLedger::Envelope per_lane,LaneInputs inputs,
    ResourceLedger::Clock::time_point now) noexcept {
    inputs.memory_lanes=ledger.max_admissible_lanes(per_lane,policy.maximum,now);
    return governor.observe(policy,inputs,now);
}
} // namespace rgsml::app::offline
