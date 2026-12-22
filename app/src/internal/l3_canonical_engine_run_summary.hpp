#pragma once
#include "l3_canonical_engine_registry.hpp"
#include <cstddef>

namespace rgsml::app::l3_automatch::canonical {
// Common host result envelope. Neither a V1 refinement nor a Product
// publication is implied by a verified diagnostic candidate.
enum class EngineTerminal:std::uint8_t {
    failed,cancelled,no_admissible_candidate,no_proposal,no_improvement,
    fresh_rejected,verified_candidate
};
struct EngineRunSummary final {
    EngineSelection engine;
    EngineTerminal terminal{EngineTerminal::failed};
    std::size_t evaluation_cap{},reserved_fresh{},evaluations{},receipts{},fresh_attempts{};
    bool parallel_requested{};
    [[nodiscard]] constexpr bool reconciled()const noexcept {
        return registered_engine(engine).has_value()&&evaluation_cap>0U&&
            reserved_fresh==1U&&evaluation_cap>reserved_fresh&&
            evaluations<=evaluation_cap-reserved_fresh&&receipts<=evaluations&&
            fresh_attempts<=reserved_fresh&&
            (terminal!=EngineTerminal::verified_candidate||
             (receipts>0U&&fresh_attempts==1U))&&
            (terminal!=EngineTerminal::fresh_rejected||fresh_attempts==1U);
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
[[nodiscard]] constexpr const char* engine_terminal_name(EngineTerminal value) noexcept {
    switch(value) {
    case EngineTerminal::failed:return "failed";
    case EngineTerminal::cancelled:return "cancelled";
    case EngineTerminal::no_admissible_candidate:return "no_admissible_candidate";
    case EngineTerminal::no_proposal:return "no_proposal";
    case EngineTerminal::no_improvement:return "no_improvement";
    case EngineTerminal::fresh_rejected:return "fresh_rejected";
    case EngineTerminal::verified_candidate:return "verified_candidate";
    }
    return "failed";
}
} // namespace rgsml::app::l3_automatch::canonical
