#pragma once
#include "l3_canonical_coordinate_inventory.hpp"
#include <string_view>

namespace rgsml::app::l3_automatch::canonical {
// Common final-proposal contract, borrowed for one synchronous invocation.
// A proposal conveys graphs, a reference anchor and receipt lookup keys,
// not measured scores, safety attestations, or publication authority.
// A single-candidate engine may offer the same graph as both anchor and
// candidate. The host resolves both keys against its own receipt store.
struct EngineMeasuredOffer final {
    const CandidateDraft& draft;
    std::string_view receipt_ticket;
};
struct EngineFinalProposal final {
    EngineMeasuredOffer anchor;
    EngineMeasuredOffer candidate;
    const CoordinateInventory& coordinates;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
} // namespace rgsml::app::l3_automatch::canonical
