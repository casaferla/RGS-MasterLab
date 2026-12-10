#pragma once
#include "parametric_eq_coefficients.hpp"
#include <rgsml/dsp/dehum_p1_p3_preflight.hpp>
#include <rgsml/dsp/dehum_t1_geometry.hpp>
#include <atomic>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp::internal {
// Isolated full-origin reference, not a Product module, candidate or
// permission. No IDs, automatic parameters, checkpoint or owner binding.
// A caller supplies immutable planar PCM, explicit plan, T1 and crop.
// The returned private buffer is the exact crop of the canonical result.
[[nodiscard]] std::optional<std::vector<std::vector<double>>> dehum_reference_crop(
    std::span<const std::span<const double>> input,double native_rate_hz,
    EqRouting routing,std::span<const DehumSectionPreflight> sections,
    DehumT1Geometry region,std::int64_t crop_begin,std::int64_t crop_end,
    const std::atomic<bool>* cancellation=nullptr);
}
