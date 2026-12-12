#pragma once
#include "attempt_observation.hpp"
#include "../l3_canonical_engine_run_summary.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Reconcile an independently collected diagnostic ledger with the actual
// host invocation budget and immutable receipt count. Does not fabricate
// missing attempts from aggregate counts, or treat a receipt as Apply.
[[nodiscard]] inline std::optional<AttemptSummary> reconcile_host_attempts(
    const canonical::EngineRunSummary& host,std::span<const AttemptObservation> rows,
    const FreshObservation& fresh) {
    if(!host.reconciled())return {};
    const auto summary=summarize_attempts(rows,host.evaluations,
        host.evaluation_cap-host.reserved_fresh,fresh);
    if(!summary||summary->admitted!=host.receipts)return {};
    const bool fresh_attempted=fresh.state!=FreshState::not_attempted;
    if(host.fresh_attempts!=static_cast<std::size_t>(fresh_attempted))return {};
    switch(host.terminal){
    case canonical::EngineTerminal::verified_candidate:
        if(fresh.state!=FreshState::verified)return {};
        break;
    case canonical::EngineTerminal::fresh_rejected:
        if(fresh.state!=FreshState::failed)return {};
        break;
    case canonical::EngineTerminal::no_admissible_candidate:
        if(summary->admitted!=0U||fresh_attempted)return {};
        break;
    case canonical::EngineTerminal::no_improvement:
    case canonical::EngineTerminal::no_proposal:
        if(fresh_attempted||summary->counts[static_cast<std::size_t>(AttemptState::selected)]!=0U)return {};
        break;
    case canonical::EngineTerminal::cancelled:
    case canonical::EngineTerminal::failed:
        // A cancelled or failed invocation may have incomplete diagnostic
        // evidence; do not reclassify it as a verified outcome.
        if(fresh.state==FreshState::verified)return {};
        break;
    default:return {};
    }
    return summary;
}
} // namespace rgsml::app::l3_automatch::engine_v3
