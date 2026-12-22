#pragma once
#include "l3_m09_native_loudness_seed.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Common-band unweighted energy is only a loudness-change proxy;
// K-weighting, relative gating and peak behavior must be remeasured.
[[nodiscard]] inline std::optional<double> bounded_predictive_gain_trim(
    double native_l01_residual_db,double estimated_eq_energy_db,
    double fixed_peak_linear,double ceiling_db_tp) {
    if(!std::isfinite(native_l01_residual_db)||!std::isfinite(estimated_eq_energy_db)||
       !std::isfinite(fixed_peak_linear)||fixed_peak_linear<=0.0||
       !std::isfinite(ceiling_db_tp)||ceiling_db_tp>0.0)return {};
    const auto headroom=ceiling_db_tp-20.0*std::log10(fixed_peak_linear);
    if(!std::isfinite(headroom))return {};
    // Conservative positive-trim bound, not a predicted true peak pass.
    const auto upper=std::clamp(headroom-std::max(0.0,estimated_eq_energy_db),0.0,3.0);
    return std::clamp(native_l01_residual_db-estimated_eq_energy_db,-3.0,upper);
}
[[nodiscard]] inline std::optional<double> m19_predictive_gain_trim(
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,double estimated_eq_energy_db) {
    const auto seed=m09_frozen::derive_native_loudness_gain_seed(fixed,amount,requested,independent_ceiling);
    if(!seed||!fixed.measured_m16_linear_peak)return {};
    return bounded_predictive_gain_trim(seed->raw_gain_db,estimated_eq_energy_db,
        *fixed.measured_m16_linear_peak,independent_ceiling);
}
} // namespace rgsml::app::l3_automatch::canonical
