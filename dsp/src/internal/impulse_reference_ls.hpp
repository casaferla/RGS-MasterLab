#pragma once
#include <atomic>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp::internal {
// Private dense reference experiment, one-sided Jacobi SVD. Explicit
// sweep budget and rcond; failure to converge/rank deficiency is refusal.
// No production tolerance, default, detector or correction authority.
// Row-major A; inputs immutable. No normal equations.
[[nodiscard]] std::optional<std::vector<double>> impulse_reference_least_squares(
    std::span<const double> matrix,std::size_t rows,std::size_t cols,
    std::span<const double> rhs,double rcond,std::size_t sweep_budget,
    const std::atomic<bool>* cancellation=nullptr);
}
