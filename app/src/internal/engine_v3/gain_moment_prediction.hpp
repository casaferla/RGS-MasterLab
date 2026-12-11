#pragma once
#include "prediction_contract.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Local unweighted moments for one PCM channel over a fixed nonempty
// sample set. These are not L01, true peak, or official Product scores.
struct ScalarMoments final {
    double mean_square{};
    double sample_peak{};
    [[nodiscard]] bool valid() const noexcept {
        if (!std::isfinite(mean_square) || !std::isfinite(sample_peak) ||
            mean_square < 0.0 || sample_peak < 0.0) return false;
        // A nonzero peak with numerically lost energy is outside this model.
        if (mean_square == 0.0) return sample_peak == 0.0;
        return std::sqrt(mean_square) <= sample_peak;
    }
};

struct GainMomentPrediction final {
    Refusal refusal{Refusal::missing_evidence};
    std::optional<ScalarMoments> moments;
    [[nodiscard]] constexpr bool authorizes_apply() const noexcept { return false; }
};

// Source audit: Gain-v1 is stateless, uses 10^(dB/20), accepts [-24,24] dB,
// copies zero-gain samples, and rejects nonfinite output. No clipping.
// Exact in the real scalar model; native sample rounding, subnormals and
// downstream nonlinear stages require independent evidence.
[[nodiscard]] inline GainMomentPrediction predict_gain_moments(
    const ScalarMoments& input, double gain_db) noexcept {
    if (!input.valid()) return {Refusal::missing_evidence, {}};
    if (!std::isfinite(gain_db) || gain_db < -24.0 || gain_db > 24.0)
        return {Refusal::outside_model, {}};
    if (gain_db == 0.0) return {Refusal::none, input};
    const double g = std::pow(10.0, gain_db / 20.0);
    const ScalarMoments output{input.mean_square * (g * g), input.sample_peak * g};
    if (!output.valid() || (input.mean_square > 0.0 && output.mean_square == 0.0) ||
        (input.sample_peak > 0.0 && output.sample_peak == 0.0))
        return {Refusal::numerical_failure, {}};
    return {Refusal::none, output};
}

} // namespace rgsml::app::l3_automatch::engine_v3
