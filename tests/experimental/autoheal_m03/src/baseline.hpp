#pragma once

#include "common.hpp"

namespace autoheal_m03 {

// Experimental surrogate baseline adapter. Real repository measurement
// primitives are invoked from baseline.cpp; no productive classifier or
// threshold exists in the baseline repository for these seven families.
[[nodiscard]] ScoreResult baseline_detector(Detector d, const Case& c);

} // namespace autoheal_m03
