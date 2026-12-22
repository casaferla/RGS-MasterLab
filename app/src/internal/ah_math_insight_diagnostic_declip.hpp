#pragma once
// AH-03 Declip diagnostic carriers (CL-02..CL-07, CL-09..CL-15).
// Isolated private reference primitives only; no production eligibility,
// repair authorization, candidate publication or PCM mutation.
#include "ah_math_insight_diagnostic_common.hpp"
#include <rgsml/dsp/declip_h10_geometry.hpp>
#include "dsp/src/internal/declip_evidence_reference.hpp"
#include "dsp/src/internal/declip_context_reference.hpp"
#include "dsp/src/internal/declip_burg_reference.hpp"
#include "dsp/src/internal/declip_postfit_reference.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace rgsml::app::ah_insight::diagnostic {
namespace dspi = rgsml::dsp::internal;

struct DeclipDiagnosticInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{1};
    std::size_t channel{0};
    Id first{};
    Id end{};
    Planes pcm;
    Planes after;
    std::uint64_t fs{48000};
    std::vector<double> left_context;
    std::vector<double> right_context;
    std::size_t repair_length{4};
    double amount_percent{50.0};
    double peak_ratio{2.0};
    double energy_ratio{4.0};
    double ridge_relative{1.0e-4};
    double energy_floor{0.0};
    double reflection_limit{0.99};
    std::size_t order{2};
    std::size_t support_ratio{2};
    double left_radius{0.0};
    double right_radius{0.0};
    dspi::DeclipEvidenceInterval curvature{-0.001, 0.001};
    bool stale{};
};

namespace declip_diag_detail {
[[nodiscard]] inline std::optional<double> cos64(double theta) noexcept {
    if (!std::isfinite(theta)) return std::nullopt;
    const double v = std::cos(theta);
    return std::isfinite(v) ? std::optional<double>(v) : std::nullopt;
}
[[nodiscard]] inline std::vector<double> make_wave(std::size_t n, double start, double step) {
    std::vector<double> out(n);
    for (std::size_t i = 0; i < n; ++i) out[i] = start + step * static_cast<double>(i);
    return out;
}
[[nodiscard]] inline rgsml::dsp::DeclipH10Region region(const DeclipDiagnosticInput& in) {
    return rgsml::dsp::DeclipH10Region{in.channel,
        static_cast<std::int64_t>(in.first), static_cast<std::int64_t>(in.end),
        rgsml::dsp::DeclipH10Polarity::positive};
}
[[nodiscard]] inline std::optional<InsightSnapshot> postfit_build(
    const DeclipDiagnosticInput& in, const std::string& schema,
    const std::vector<double>& z, const dspi::DeclipPostfitResult& result) {
    (void)z;
    const auto actual_peak = units32_to_double(result.components.front().peak, false, -1074);
    const auto global_peak = units32_to_double(result.global_peak, false, -1074);
    if (schema == "CL-09") {
        return build_single_channel("CL-09", in.owner, in.instance, in.revision,
            in.channel_count, in.channel, in.first, in.end,
            {param("actual_peak", actual_peak, ParameterUnit::normalized_fs),
             param("global_peak", global_peak, ParameterUnit::normalized_fs),
             param("impact_pass", result.impact_pass ? 1.0 : 0.0, ParameterUnit::flag)},
            "CB1/CB2 private post-fit scope reference only - no authorized write", in.stale);
    }
    return build_single_channel("CL-15", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("global_edit_peak", global_peak, ParameterUnit::normalized_fs),
         param("component_count", static_cast<double>(result.components.size()), ParameterUnit::count)},
        "CB2 private maximal contiguous write component impact only", in.stale);
}
[[nodiscard]] inline std::optional<dspi::DeclipPostfitResult> run_postfit(
    const DeclipDiagnosticInput& in, std::vector<double>& z,
    dspi::DeclipContextEnvelope* envelope = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        in.after.size() != in.pcm.size() || in.channel >= in.pcm.size() ||
        in.first >= in.end || in.end > in.pcm.front().size()) return std::nullopt;
    const auto reg = region(in);
    z.assign(in.after[in.channel].begin() + static_cast<std::ptrdiff_t>(in.first),
        in.after[in.channel].begin() + static_cast<std::ptrdiff_t>(in.end));
    const auto xs = const_spans(in.pcm);
    const auto ys = const_spans(in.after);
    const std::array<dspi::DeclipReferenceInterval, 1> scope{{static_cast<std::size_t>(in.first),
        static_cast<std::size_t>(in.end)}};
    const dspi::DeclipPostfitImpactLimits limits{4.0, 4.0, 4.0};
    if (envelope) {
        return dspi::declip_cb1_cb2_context_reference(span_of(xs), span_of(ys),
            in.fs, reg, z, *envelope, scope, limits, 4096, 100000, 8);
    }
    std::vector<dspi::DeclipEvidenceInterval> latent;
    latent.reserve(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        const double a = in.pcm[in.channel][in.first + i];
        const double b = z[i];
        latent.push_back({std::min(a, b) - 0.01, std::max(a, b) + 0.01});
    }
    return dspi::declip_cb1_cb2_reference(span_of(xs), span_of(ys),
        in.fs, reg, z, latent, scope, limits, 4096, 100000, 8);
}
} // namespace declip_diag_detail

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl02_diagnostic(
    const DeclipDiagnosticInput& in) {
    if (in.first >= in.end || in.channel >= in.channel_count) return std::nullopt;
    const auto reg = declip_diag_detail::region(in);
    const std::array<rgsml::dsp::DeclipH10Region, 1> records{reg};
    const auto index = rgsml::dsp::DeclipH10GeometryIndex::build(
        static_cast<std::int64_t>(in.pcm.empty() ? in.end : in.pcm.front().size()),
        in.channel_count, records);
    if (!index) return std::nullopt;
    const auto context = index->context(0, 64);
    if (!context) return std::nullopt;
    const auto context_frames = static_cast<double>(
        (static_cast<std::int64_t>(in.first) - context->left_begin) +
        (context->right_end - static_cast<std::int64_t>(in.end)));
    return build_single_channel("CL-02", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("region_begin", static_cast<double>(in.first), ParameterUnit::frames),
         param("region_end", static_cast<double>(in.end), ParameterUnit::frames),
         param("context_frames", context_frames, ParameterUnit::frames)},
        "R10/D3 private full-original region and contiguous flank geometry only", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl03_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto left = in.left_context.empty()
        ? declip_diag_detail::make_wave(32, 0.1, 0.01) : in.left_context;
    const auto right = in.right_context.empty()
        ? declip_diag_detail::make_wave(32, 0.2, -0.01) : in.right_context;
    const auto lm = dspi::declip_burg_side_reference(left, in.order, in.support_ratio,
        in.ridge_relative, in.energy_floor, in.reflection_limit, false, cancel);
    const auto rm = dspi::declip_burg_side_reference(right, in.order, in.support_ratio,
        in.ridge_relative, in.energy_floor, in.reflection_limit, true, cancel);
    if (!lm || !rm) return std::nullopt;
    const auto pred = dspi::declip_burg_predict_reference(left, *lm, in.repair_length, cancel);
    if (!pred) return std::nullopt;
    return build_single_channel("CL-03", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("coefficient_count", static_cast<double>(lm->coefficients.size()), ParameterUnit::count),
         param("prediction_frames", static_cast<double>(pred->size()), ParameterUnit::frames)},
        "O01-O09 private bilateral Burg prediction reference only - not a candidate", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl04_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    auto forward = in.left_context.empty()
        ? declip_diag_detail::make_wave(8, 0.1, 0.02) : in.left_context;
    auto backward = in.right_context.empty()
        ? declip_diag_detail::make_wave(8, 0.2, -0.02) : in.right_context;
    if (forward.size() != backward.size() || forward.empty()) return std::nullopt;
    const auto fused = dspi::declip_fusion_reference(forward, backward,
        &declip_diag_detail::cos64, cancel);
    if (!fused) return std::nullopt;
    Planes peak_source{*fused};
    return build_single_channel("CL-04", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("fusion_samples", static_cast<double>(fused->size()), ParameterUnit::frames),
         param("fusion_peak", peak_abs(peak_source), ParameterUnit::normalized_fs)},
        "O04 private raised-cosine directional fusion only - not scope fade or RN change", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl05_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto left = in.left_context.empty()
        ? declip_diag_detail::make_wave(8, 0.1, 0.01) : in.left_context;
    const auto right = in.right_context.empty()
        ? declip_diag_detail::make_wave(8, 0.2, -0.01) : in.right_context;
    const auto stage = dspi::declip_hermite_stage_reference(left, right,
        in.repair_length, in.peak_ratio, in.energy_ratio, cancel);
    if (!stage || !stage->prediction_evaluated || !stage->safe_prediction) return std::nullopt;
    return build_single_channel("CL-05", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("prediction_frames", static_cast<double>(stage->safe_prediction->size()),
             ParameterUnit::frames),
         param("guard_peak_pass", stage->guard && stage->guard->peak_pass ? 1.0 : 0.0,
             ParameterUnit::flag)},
        "O09 private Hermite fallback stage only - frozen guards independently established", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl06_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (in.pcm.empty() || in.after.empty() || in.after[0].size() < in.end) return std::nullopt;
    std::vector<double> original(in.pcm[0].begin() + static_cast<std::ptrdiff_t>(in.first),
        in.pcm[0].begin() + static_cast<std::ptrdiff_t>(in.end));
    std::vector<double> repair(in.after[0].begin() + static_cast<std::ptrdiff_t>(in.first),
        in.after[0].begin() + static_cast<std::ptrdiff_t>(in.end));
    if (original.size() != repair.size() || original.empty()) return std::nullopt;
    const auto blended = dspi::declip_positive_amount_reference(original, repair,
        in.amount_percent, cancel);
    if (!blended) return std::nullopt;
    Planes peak_source{*blended};
    return build_single_channel("CL-06", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("amount_percent", in.amount_percent, ParameterUnit::percent),
         param("blended_peak", peak_abs(peak_source), ParameterUnit::normalized_fs)},
        "O/Amount private blend reference only - zero identity preserved, no default", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl07_diagnostic(
    const DeclipDiagnosticInput& in) {
    if (!(in.first < in.end)) return std::nullopt;
    const auto envelope = dspi::declip_cc1_reference(static_cast<std::size_t>(in.end - in.first),
        dspi::DeclipEvidenceInterval{0.1, 0.2}, dspi::DeclipEvidenceInterval{0.2, 0.3},
        in.curvature, 4096);
    if (!envelope || envelope->bounds.empty()) return std::nullopt;
    const auto low = signed_units_to_double(envelope->bounds.front().first.magnitude.data(),
        envelope->bounds.front().first.magnitude.size(),
        envelope->bounds.front().first.negative) / static_cast<double>(envelope->denominator);
    const auto high = signed_units_to_double(envelope->bounds.front().second.magnitude.data(),
        envelope->bounds.front().second.magnitude.size(),
        envelope->bounds.front().second.negative) / static_cast<double>(envelope->denominator);
    return build_single_channel("CL-07", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("envelope_low", low, ParameterUnit::normalized_fs),
         param("envelope_high", high, ParameterUnit::normalized_fs)},
        "CC1 private asymmetric latent envelope only - outer box not joint feasibility proof", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl09_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    std::vector<double> z;
    const auto result = declip_diag_detail::run_postfit(in, z);
    if (!result || result->components.empty()) return std::nullopt;
    (void)cancel;
    return declip_diag_detail::postfit_build(in, "CL-09", z, *result);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl10_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto context = in.left_context.empty()
        ? declip_diag_detail::make_wave(32, 0.1, 0.01) : in.left_context;
    const auto centered = dspi::declip_burg_centered_reference(context, in.order,
        1.0e-4, in.reflection_limit, cancel);
    const auto side = dspi::declip_burg_side_reference(context, in.order, in.support_ratio,
        in.ridge_relative, in.energy_floor, in.reflection_limit, true, cancel);
    if (!centered || !side) return std::nullopt;
    return build_single_channel("CL-10", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("centered_order", static_cast<double>(centered->coefficients.size()), ParameterUnit::count),
         param("reflection_count", static_cast<double>(side->reflections.size()), ParameterUnit::count)},
        "CL-10 private Burg common-window fit reference only - no order reduction", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl11_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto side = in.left_context.empty()
        ? declip_diag_detail::make_wave(16, 0.1, 0.01) : in.left_context;
    const auto pred = in.right_context.empty()
        ? declip_diag_detail::make_wave(4, 0.12, 0.01) : in.right_context;
    const auto guard = dspi::declip_lpc_raw_guard_reference(side, pred,
        in.peak_ratio, in.energy_ratio, cancel);
    if (!guard) return std::nullopt;
    return build_single_channel("CL-11", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("prediction_peak", guard->prediction_peak, ParameterUnit::normalized_fs),
         param("peak_bound", guard->peak_bound, ParameterUnit::normalized_fs),
         param("peak_pass", guard->peak_pass ? 1.0 : 0.0, ParameterUnit::flag)},
        "O03-O07 private LPC raw guard reference only - no clamp", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl12_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto left = in.left_context.empty()
        ? declip_diag_detail::make_wave(8, 0.1, 0.01) : in.left_context;
    const auto right = in.right_context.empty()
        ? declip_diag_detail::make_wave(8, 0.2, -0.01) : in.right_context;
    const auto pred = dspi::declip_hermite_prediction_reference(left, right,
        in.repair_length, cancel);
    const auto stage = dspi::declip_hermite_stage_reference(left, right,
        in.repair_length, in.peak_ratio, in.energy_ratio, cancel);
    if (!pred || !stage) return std::nullopt;
    return build_single_channel("CL-12", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("prediction_frames", static_cast<double>(pred->size()), ParameterUnit::frames),
         param("missing_endpoint", stage->missing_endpoint ? 1.0 : 0.0, ParameterUnit::flag)},
        "O09 private Hermite 3/2/1-point slope hierarchy only - missing endpoint refuses", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl13_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto left = in.left_context.empty()
        ? declip_diag_detail::make_wave(8, 0.1, 0.01) : in.left_context;
    const auto right = in.right_context.empty()
        ? declip_diag_detail::make_wave(8, 0.2, -0.01) : in.right_context;
    const auto prediction = dspi::declip_hermite_prediction_reference(left, right,
        in.repair_length, cancel);
    if (!prediction) return std::nullopt;
    const auto guard = dspi::declip_hermite_raw_guard_reference(left, right,
        *prediction, in.peak_ratio, in.energy_ratio, cancel);
    if (!guard) return std::nullopt;
    return build_single_channel("CL-13", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("hermite_peak", guard->prediction_peak, ParameterUnit::normalized_fs),
         param("energy_pass", guard->energy_pass ? 1.0 : 0.0, ParameterUnit::flag)},
        "O09 private raw full-region Hermite guard only - equality accepted, before Amount", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl14_diagnostic(
    const DeclipDiagnosticInput& in) {
    if (!finite_planes(in.pcm) || in.channel >= in.pcm.size() ||
        in.first >= in.end || in.end > in.pcm.front().size()) return std::nullopt;
    std::vector<dspi::DeclipEvidenceSample> rows;
    rows.reserve(static_cast<std::size_t>(in.end - in.first));
    for (std::size_t i = static_cast<std::size_t>(in.first);
         i < static_cast<std::size_t>(in.end); ++i) {
        const double x = in.pcm[in.channel][i];
        rows.push_back({dspi::DeclipEvidenceInterval{x - 0.05, x + 0.05},
            dspi::DeclipEvidenceInterval{std::max(0.001, x - 0.02), x + 0.02}});
    }
    const auto result = dspi::declip_ce1_reference(rows,
        dspi::DeclipEvidenceInterval{0.1, 4.0}, 4096);
    if (!result.common_rail) return std::nullopt;
    const auto& rail = *result.common_rail;
    const auto lower = signed_units_to_double(rail.first.magnitude.data(),
        rail.first.magnitude.size(), rail.first.negative);
    const auto upper = signed_units_to_double(rail.second.magnitude.data(),
        rail.second.magnitude.size(), rail.second.negative);
    std::size_t forced = 0;
    for (const auto state : result.samples)
        if (state == dspi::DeclipEvidenceStrict::forced) ++forced;
    return build_single_channel("CL-14", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("rail_lower", lower, ParameterUnit::normalized_fs),
         param("rail_upper", upper, ParameterUnit::normalized_fs),
         param("forced_samples", static_cast<double>(forced), ParameterUnit::count)},
        "CE1 private signed common-rail evidence only - conditional, not causality", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl15_diagnostic(
    const DeclipDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (in.first >= in.end) return std::nullopt;
    auto envelope = dspi::declip_cc1_reference(static_cast<std::size_t>(in.end - in.first),
        dspi::DeclipEvidenceInterval{0.1, 0.2}, dspi::DeclipEvidenceInterval{0.2, 0.3},
        in.curvature, 4096);
    if (!envelope) return std::nullopt;
    std::vector<double> z;
    const auto result = declip_diag_detail::run_postfit(in, z, &*envelope);
    if (!result || result->components.empty()) return std::nullopt;
    (void)cancel;
    return declip_diag_detail::postfit_build(in, "CL-15", z, *result);
}

} // namespace rgsml::app::ah_insight::diagnostic
