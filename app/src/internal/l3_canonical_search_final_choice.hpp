#pragma once
#include "l3_canonical_diagnostic_total.hpp"

namespace rgsml::app::l3_automatch::canonical {
enum class SearchFinalChoice:std::uint8_t { seed,refined };
// Refinement is a proposal, not an unconditional replacement. Full
// diagnostic totals use the SAME seed anchors, complexity and margin
// policy. Equal quantized cost retains the seed deterministically.
[[nodiscard]] inline std::optional<SearchFinalChoice> choose_final_diagnostic(
    const CanonicalDiagnosticTotal& seed,const CanonicalDiagnosticTotal& refined) noexcept {
    const auto a=m10_frozen::quantize_q1e9(seed.total);
    const auto b=m10_frozen::quantize_q1e9(refined.total);
    if(!a||!b||!std::isfinite(seed.balanced_target)||!std::isfinite(refined.balanced_target)||
       seed.balanced_target<0.0||refined.balanced_target<0.0)return {};
    return *b<*a&&refined.balanced_target<seed.balanced_target?
        SearchFinalChoice::refined:SearchFinalChoice::seed;
}
} // namespace rgsml::app::l3_automatch::canonical
