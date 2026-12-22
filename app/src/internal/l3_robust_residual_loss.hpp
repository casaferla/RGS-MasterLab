#pragma once
// Perceptual loss v2: retain the quadratic core, replace the saturated
// tail by the continuous Huber tail (value and first derivative at 4).
// This is a dimensionless loss, not an acoustic safety predicate.
#include <cmath>
#include <limits>
#include <string_view>

namespace rgsml::app::l3_automatch {
inline constexpr std::string_view kRobustResidualLossPolicy=
    "rgsml.l3.residual-loss/huber4-v2";
[[nodiscard]] inline double robust_residual_loss(double residual) noexcept
{
    const double a=std::abs(residual);
    if(!std::isfinite(a))return std::numeric_limits<double>::infinity();
    // Guard the linear tail before multiplication; fail closed in callers.
    if(a>std::numeric_limits<double>::max()/8.0)
        return std::numeric_limits<double>::infinity();
    return a<=4.0?a*a:8.0*a-16.0;
}
} // namespace rgsml::app::l3_automatch
