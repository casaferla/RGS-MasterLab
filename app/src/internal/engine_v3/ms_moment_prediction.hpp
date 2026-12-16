#pragma once
#include "prediction_contract.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Raw, NOT mean-subtracted, moments on one common stereo sample population,
// with M=(L+R)/sqrt(2), S=(L-R)/sqrt(2). Retain the cross term: E(MS)
// is required to recover separate L/R energies after unequal M/S gain.
struct MsMoments final {
    double mid_square{};
    double side_square{};
    double mid_side_cross{};
    [[nodiscard]] bool valid() const noexcept {
        if (!std::isfinite(mid_square) || !std::isfinite(side_square) ||
            !std::isfinite(mid_side_cross) || mid_square < 0.0 || side_square < 0.0)
            return false;
        const double bound = std::sqrt(mid_square) * std::sqrt(side_square);
        return std::isfinite(bound) && std::abs(mid_side_cross) <= bound;
    }
};

struct StereoMoments final {
    MsMoments ms;
    double left_square{};
    double right_square{};
    double left_right_cross{};
};

struct MsMomentPrediction final {
    Refusal refusal{Refusal::missing_evidence};
    std::optional<StereoMoments> moments;
    [[nodiscard]] constexpr bool authorizes_apply() const noexcept { return false; }
};

// Source audit: Stereo/M-S v1 uses orthonormal transform and broadband
// positive gains; side mute is an exact rank-one projection and bypasses
// crossover. For unmuted active mono-bass crossover, full temporal/spectral
// state is required; do not model it as scalar gain. Physical mono is
// bit-identical in the native DSP and has no stereo moments in this API.
[[nodiscard]] inline MsMomentPrediction predict_broadband_ms_moments(
    const MsMoments& input, double mid_gain_db, double side_gain_db,
    bool side_muted, bool crossover_active, std::uint32_t channels) noexcept {
    if (channels != 2U || (crossover_active && !side_muted))
        return {Refusal::unsupported_topology, {}};
    if (!input.valid()) return {Refusal::missing_evidence, {}};
    if (!std::isfinite(mid_gain_db) || !std::isfinite(side_gain_db) ||
        mid_gain_db < -12.0 || mid_gain_db > 12.0 ||
        side_gain_db < -24.0 || side_gain_db > 12.0)
        return {Refusal::outside_model, {}};
    const double gm = std::pow(10.0, mid_gain_db / 20.0);
    const double gs = side_muted ? 0.0 : std::pow(10.0, side_gain_db / 20.0);
    const MsMoments ms{input.mid_square * (gm * gm),
                       input.side_square * (gs * gs),
                       input.mid_side_cross * (gm * gs)};
    if (!ms.valid() || (input.mid_square > 0.0 && ms.mid_square == 0.0) ||
        (!side_muted && input.side_square > 0.0 && ms.side_square == 0.0) ||
        (!side_muted && input.mid_side_cross != 0.0 && ms.mid_side_cross == 0.0))
        return {Refusal::numerical_failure, {}};
    const double half_total = 0.5 * ms.mid_square + 0.5 * ms.side_square;
    const StereoMoments out{ms, half_total + ms.mid_side_cross,
                            half_total - ms.mid_side_cross,
                            0.5 * ms.mid_square - 0.5 * ms.side_square};
    if (!std::isfinite(out.left_square) || !std::isfinite(out.right_square) ||
        !std::isfinite(out.left_right_cross) || out.left_square < 0.0 ||
        out.right_square < 0.0)
        return {Refusal::numerical_failure, {}};
    return {Refusal::none, out};
}

} // namespace rgsml::app::l3_automatch::engine_v3
