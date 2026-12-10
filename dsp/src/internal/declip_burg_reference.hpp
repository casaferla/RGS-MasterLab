#pragma once
#include <atomic>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp::internal {
// Isolated O01-O04 mathematical study. No detector/eligibility or
// authority to repair. Explicit integral support ratio subset only.
struct DeclipBurgReference final {
    double mean,lambda;
    std::vector<double> coefficients,reflections;
};
[[nodiscard]] std::optional<DeclipBurgReference> declip_burg_centered_reference(
    std::span<const double> centered,std::size_t order,double lambda,
    double reflection_limit,const std::atomic<bool>* cancellation=nullptr);
[[nodiscard]] std::optional<DeclipBurgReference> declip_burg_side_reference(
    std::span<const double> chronological,std::size_t order,
    std::size_t integral_support_ratio,double ridge_relative,double energy_floor,
    double reflection_limit,bool reverse_for_fit,
    const std::atomic<bool>* cancellation=nullptr);
[[nodiscard]] std::optional<std::vector<double>> declip_burg_predict_reference(
    std::span<const double> oriented_raw_context,const DeclipBurgReference& model,
    std::size_t length,const std::atomic<bool>* cancellation=nullptr);
}
