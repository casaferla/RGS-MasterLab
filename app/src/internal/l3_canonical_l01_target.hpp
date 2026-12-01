#pragma once
#include "l3_m11_native_fixed_assessment.hpp"
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// The target remains fixed by M08 and its original P/G pair.
// Only the measured current L01 changes after each candidate.
[[nodiscard]] inline std::optional<double> corrective_l01_target(
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested) {
    constexpr auto domain=static_cast<std::size_t>(m07_frozen::Domain::loudness);
    const auto assessed=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!assessed.valid_current||!assessed.corrective[domain])return {};
    const auto guards=m11_frozen::bind_native_fixed_to_candidate(fixed,fixed.measured_fixed,amount);
    if(!guards)return {};
    std::size_t offset=0U;
    for(const auto& slot:fixed.measured_fixed) {
        if(slot.binding_id!="rgsml.reference-match.binding.loudness.l01") {
            offset+=slot.configured.size();continue;
        }
        if(slot.configured.size()!=1U||offset>=guards->size())return {};
        const auto& c=slot.configured.front();const auto& guard=(*guards)[offset];
        if(!c.current_valid||!c.current_candidate_z||!std::isfinite(*c.current_candidate_z)||
           !guard.required_in_frozen_k||guard.protected_by_m11_mask)return {};
        const auto desired=m08_frozen::desired_for_component(amount,domain,c.prepared,c.reference);
        if(!desired.value)return {};
        const auto value=desired.value->constraint_adjusted_z.value_or(desired.value->desired_z);
        if(!std::isfinite(value)||value<=*c.current_candidate_z)return {};
        return value;
    }
    return {};
}
} // namespace rgsml::app::l3_automatch::canonical
