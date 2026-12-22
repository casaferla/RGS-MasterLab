#pragma once
#include <optional>
#include <span>

namespace rgsml::dsp::internal {
// Isolated outward-interval experiment for S-B. Radius is an explicit
// mathematical input, not a confidence or automatically inferred bound.
// No certificate or selector integration until FP/oracle qualification.
struct DehumRobustInterval final {double lower,upper;};
[[nodiscard]] std::optional<DehumRobustInterval> dehum_robust_interval(
    std::span<const double> input,std::span<const double> output,
    std::span<const double> estimated_hum,double radius) noexcept;
}
