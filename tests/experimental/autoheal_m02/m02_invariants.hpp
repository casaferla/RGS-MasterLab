#pragma once

#include <string>

namespace autoheal_m02_invariants {

// Shared M02 mandatory invariant policy. Deliberate negative controls carry
// negative_control=1 and are expected to degrade their intentionally misrouted
// channel; all ordinary rows must satisfy channel/outside-region invariants.
inline bool is_violation(const std::string& decision, const std::string& notes,
    bool has_bitexact_outside, bool bitexact_outside,
    bool abstained, bool has_bitexact_input, bool bitexact_input)
{
    if (decision == "bench_error_harness") return true;
    if (decision == "proposal_unexpectedly_repaired") return true;
    if (has_bitexact_outside && !bitexact_outside) return true;
    if (notes.find("unselected_records_bitexact=0") != std::string::npos) return true;
    if (notes.find("right_channel_bitexact=0") != std::string::npos) return true;
    const bool negativeControl = notes.find("negative_control=1") != std::string::npos;
    if (!negativeControl && notes.find("left_channel_bitexact=0") != std::string::npos) return true;
    if (abstained && has_bitexact_input && !bitexact_input) return true;
    return false;
}

} // namespace autoheal_m02_invariants
