#pragma once
#include <atomic>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp::internal {
// Isolated O01-O04 mathematical study. No detector/eligibility or
// authority to repair. Explicit integral support ratio subset only.
// Private diagnostic receipt, not a canonical H11b enum. Only positively
// identified local arithmetic/energy/reflection failures permit fallback.
// All other null results (including allocation and FP environment) withhold.
enum class DeclipBurgLocalFailure { none, arithmetic, energy_floor, denominator, reflection };
struct DeclipBurgReference final {
    double mean,lambda;
    std::vector<double> coefficients,reflections;
};
[[nodiscard]] std::optional<DeclipBurgReference> declip_burg_centered_reference(
    std::span<const double> centered,std::size_t order,double lambda,
    double reflection_limit,const std::atomic<bool>* cancellation=nullptr,
    DeclipBurgLocalFailure* failure=nullptr);
[[nodiscard]] std::optional<DeclipBurgReference> declip_burg_side_reference(
    std::span<const double> chronological,std::size_t order,
    std::size_t integral_support_ratio,double ridge_relative,double energy_floor,
    double reflection_limit,bool reverse_for_fit,
    const std::atomic<bool>* cancellation=nullptr,DeclipBurgLocalFailure* failure=nullptr);
[[nodiscard]] std::optional<std::vector<double>> declip_burg_predict_reference(
    std::span<const double> oriented_raw_context,const DeclipBurgReference& model,
    std::size_t length,const std::atomic<bool>* cancellation=nullptr,
    DeclipBurgLocalFailure* failure=nullptr);

// O05/O06/O07/O09 raw full-region guard study. Nullopt means the
// required scalars could not be evaluated; no issued status or policy.
struct DeclipRawGuardReference final {
   double context_peak,context_mean_square,prediction_peak,prediction_mean_square;
   double peak_bound,energy_bound;
   bool peak_pass,energy_pass;
};
[[nodiscard]] std::optional<DeclipRawGuardReference> declip_lpc_raw_guard_reference(
   std::span<const double> actual_side,std::span<const double> full_prediction,
   double peak_ratio,double energy_ratio,const std::atomic<bool>* cancellation=nullptr);
[[nodiscard]] std::optional<DeclipRawGuardReference> declip_hermite_raw_guard_reference(
   std::span<const double> actual_left,std::span<const double> actual_right,
   std::span<const double> full_prediction,double peak_ratio,double energy_ratio,
   const std::atomic<bool>* cancellation=nullptr);

// Full-R mathematical Hermite prediction, no safety/eligibility authority.
[[nodiscard]] std::optional<std::vector<double>> declip_hermite_prediction_reference(
   std::span<const double> chronological_left,std::span<const double> chronological_right,
   std::size_t length,const std::atomic<bool>* cancellation=nullptr);

// Caller-supplied cos64 must round the real cosine of the supplied binary64
// argument to RN. No evaluator is certified or selected by this reference.
using DeclipCos64Reference=std::optional<double>(*)(double) noexcept;
[[nodiscard]] std::optional<std::vector<double>> declip_fusion_reference(
    std::span<const double> forward_chronological,std::span<const double> backward_forecast_order,
    DeclipCos64Reference cos64,const std::atomic<bool>* cancellation=nullptr);
// Positive Amount arithmetic only; preflight/neutral/crop and authorization
// belong to a separate caller. Never bypass the literal graph at Amount100.
[[nodiscard]] std::optional<std::vector<double>> declip_positive_amount_reference(
    std::span<const double> original_full_region,std::span<const double> repair_full_region,
    double amount_percent,const std::atomic<bool>* cancellation=nullptr);

// R10/D3 mathematical scatter only, one immutable node-input channel.
// All spans/coordinates explicit; not an authenticated carrier, scope,
// eligibility, consent, publication or Amount0 preflight implementation.
struct DeclipReferenceInterval final { std::size_t start,end; };
[[nodiscard]] std::optional<std::vector<double>> declip_crop_staged_region_reference(
    std::span<const double> node_input,DeclipReferenceInterval original_region,
    std::span<const double> staged_full_region,DeclipReferenceInterval scope,
    DeclipReferenceInterval window,const std::atomic<bool>* cancellation=nullptr);

// Private mathematical Hermite stage, only after an independent caller has
// established the need for this path. No inference of fallback permission.
// Absent endpoint is distinct from failure to evaluate a numerical stage.
struct DeclipHermiteStageReference final {
    bool missing_endpoint=false;
    bool prediction_evaluated=false;
    std::optional<DeclipRawGuardReference> guard;
    std::optional<std::vector<double>> safe_prediction;
};
[[nodiscard]] std::optional<DeclipHermiteStageReference> declip_hermite_stage_reference(
    std::span<const double> chronological_left,std::span<const double> chronological_right,
    std::size_t length,double peak_ratio,double energy_ratio,
    const std::atomic<bool>* cancellation=nullptr);
}
