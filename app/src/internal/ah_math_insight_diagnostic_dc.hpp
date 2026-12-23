#pragma once
// AH-03 DC Offset diagnostic carriers (DC-04..DC-09). Private reference
// mathematics executed on immutable/private copy; never O1 O2 authority.
#include "ah_math_insight_diagnostic_common.hpp"
#include "../../../dsp/src/internal/dc_reference_measure.hpp"
#include "../../../dsp/src/internal/dc_reference_bias_interval.hpp"
#include "../../../dsp/src/internal/dc_reference_ds.hpp"

#include <array>
#include <span>
#include <vector>

namespace rgsml::app::ah_insight::diagnostic {
namespace dspi = rgsml::dsp::internal;

struct DcDiagnosticInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{1};
    std::size_t channel{0};
    Id first{};
    Id end{};
    Planes pcm;
    Planes after; // explicit actual pair for DC-08/DC-09
    std::uint64_t fs{};
    // Explicit per-channel offset grids for DC-07 (no implicit grid).
    std::vector<std::vector<double>> offset_grid;
    // Independently supplied DM2 residual bounds (no implicit values).
    double residual_lower{};
    double residual_upper{};
    // Independently assessed DM2 premises; all four must be explicitly true.
    std::array<std::optional<bool>, 4> bias_premises{};
    // DC-08/DC-09 require an explicitly supplied zero-bias premise and
    // explicit impact limits; absent premises withhold rather than default.
    bool zero_bias_supplied_premise{};
    dspi::DcStudyImpactLimits limits{};
    bool stale{};
};

[[nodiscard]] inline std::optional<InsightSnapshot> make_dc04_diagnostic(
    const DcDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.first >= in.end || in.end > in.pcm.front().size() || in.fs == 0) return std::nullopt;
    const auto spans = const_spans(in.pcm);
    const auto measured = dspi::dc_reference_measure(span_of(spans), in.fs,
        std::array<dspi::DcReferenceSupport, 1>{{dspi::DcReferenceSupport{in.channel,
            static_cast<std::size_t>(in.first), static_cast<std::size_t>(in.end)}}},
        4, 4096, cancel);
    if (!measured || measured->observations.empty()) return std::nullopt;
    const auto& m = measured->observations.front();
    return build_single_channel("DC-04", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("mean_fs", m.rounded_mean, ParameterUnit::normalized_fs),
         param("sample_count", static_cast<double>(m.sum.count()), ParameterUnit::count)},
        "DM1 private exact measurement only - no Product owner or correction", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dc05_diagnostic(
    const DcDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.first >= in.end || in.end > in.pcm.front().size() || in.fs == 0 ||
        !std::isfinite(in.residual_lower) || !std::isfinite(in.residual_upper) ||
        in.residual_lower > in.residual_upper) return std::nullopt;
    const auto spans = const_spans(in.pcm);
    const std::array<dspi::DcReferenceSupport, 1> supports{{
        dspi::DcReferenceSupport{in.channel, static_cast<std::size_t>(in.first),
            static_cast<std::size_t>(in.end)}}};
    const auto measured = dspi::dc_reference_measure(span_of(spans), in.fs,
        supports, 4, 4096, cancel);
    if (!measured || measured->observations.empty()) return std::nullopt;
    const std::array<dspi::DcReferenceResidualBounds, 1> bounds{{
        dspi::DcReferenceResidualBounds{supports.front(), in.residual_lower, in.residual_upper}}};
    const auto bias = dspi::dc_reference_bias_interval(measured->observations,
        bounds, in.channel, in.bias_premises, cancel);
    if (!bias || !bias->lower || !bias->upper) return std::nullopt;
    const auto lower = signed_units_to_double(bias->lower->numerator.magnitude.data(),
        bias->lower->numerator.magnitude.size(), bias->lower->numerator.negative) /
        static_cast<double>(bias->lower->count);
    const auto upper = signed_units_to_double(bias->upper->numerator.magnitude.data(),
        bias->upper->numerator.magnitude.size(), bias->upper->numerator.negative) /
        static_cast<double>(bias->upper->count);
    return build_single_channel("DC-05", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("bias_lower", lower, ParameterUnit::normalized_fs),
         param("bias_upper", upper, ParameterUnit::normalized_fs)},
        "DM2 conditional interval only - independently supplied residual bounds", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dc06_diagnostic(
    const DcDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.first >= in.end || in.end > in.pcm.front().size() || in.fs == 0 ||
        !std::isfinite(in.residual_lower) || !std::isfinite(in.residual_upper) ||
        in.residual_lower > in.residual_upper) return std::nullopt;
    const auto spans = const_spans(in.pcm);
    const std::array<dspi::DcReferenceSupport, 1> supports{{
        dspi::DcReferenceSupport{in.channel, static_cast<std::size_t>(in.first),
            static_cast<std::size_t>(in.end)}}};
    const auto measured = dspi::dc_reference_measure(span_of(spans), in.fs,
        supports, 4, 4096, cancel);
    if (!measured || measured->observations.empty()) return std::nullopt;
    const std::array<dspi::DcReferenceResidualBounds, 1> bounds{{
        dspi::DcReferenceResidualBounds{supports.front(), in.residual_lower, in.residual_upper}}};
    const auto bias = dspi::dc_reference_bias_interval(measured->observations,
        bounds, in.channel, in.bias_premises, cancel);
    if (!bias || !bias->lower || !bias->upper) return std::nullopt;
    const auto lower = signed_units_to_double(bias->lower->numerator.magnitude.data(),
        bias->lower->numerator.magnitude.size(), bias->lower->numerator.negative) /
        static_cast<double>(bias->lower->count);
    const auto upper = signed_units_to_double(bias->upper->numerator.magnitude.data(),
        bias->upper->numerator.magnitude.size(), bias->upper->numerator.negative) /
        static_cast<double>(bias->upper->count);
    return build_single_channel("DC-06", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("bias_lower", lower, ParameterUnit::normalized_fs),
         param("bias_upper", upper, ParameterUnit::normalized_fs),
         param("zero_compatible", bias->state == dspi::DcReferenceBiasState::zero_compatible ? 1.0 : 0.0,
             ParameterUnit::flag)},
        std::string("DM2 conditional state: ") +
            (bias->state == dspi::DcReferenceBiasState::zero_compatible ? "zero_compatible"
             : bias->state == dspi::DcReferenceBiasState::conditional_nonzero ? "conditional_nonzero"
             : bias->state == dspi::DcReferenceBiasState::inconsistent ? "inconsistent" : "unavailable"),
        in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dc07_diagnostic(
    const DcDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.first >= in.end || in.end > in.pcm.front().size() || in.fs == 0 ||
        in.offset_grid.size() != in.pcm.size()) return std::nullopt;
    std::vector<std::span<const double>> offset_spans;
    offset_spans.reserve(in.offset_grid.size());
    for (const auto& grid : in.offset_grid) {
        if (grid.empty()) return std::nullopt;
        offset_spans.emplace_back(grid.data(), grid.size());
    }
    std::vector<dspi::DcStudyScope> scopes(in.pcm.size());
    for (std::size_t c = 0; c < scopes.size(); ++c)
        scopes[c] = dspi::DcStudyScope{static_cast<std::size_t>(in.first),
            static_cast<std::size_t>(in.end)};
    const auto spans = const_spans(in.pcm);
    const auto grid = dspi::dc_ds1_grid(span_of(spans), in.fs, scopes,
        std::span<const std::span<const double>>(offset_spans.data(), offset_spans.size()),
        16, 65536, 4096, cancel);
    if (!grid) return std::nullopt;
    return build_single_channel("DC-07", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("grid_plans", static_cast<double>(grid->offsets.size()), ParameterUnit::count),
         param("scope_samples", static_cast<double>(grid->scope_samples), ParameterUnit::count)},
        "DS1 private explicit offset grid alternatives only - no O1 proposal", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dc08_diagnostic(
    const DcDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.after.size() != in.pcm.size() || in.first >= in.end ||
        in.end > in.pcm.front().size() || in.fs == 0 ||
        !in.zero_bias_supplied_premise) return std::nullopt;
    const auto xspans = const_spans(in.pcm);
    const auto yspans = const_spans(in.after);
    std::vector<dspi::DcStudyScope> scopes(in.pcm.size());
    for (std::size_t c = 0; c < scopes.size(); ++c)
        scopes[c] = dspi::DcStudyScope{static_cast<std::size_t>(in.first),
            static_cast<std::size_t>(in.end)};
    std::vector<std::optional<dspi::DcStudyBias>> bias(in.pcm.size());
    for (auto& item : bias)
        item = dspi::DcStudyBias{dspi::DcReferenceBiasEndpoint{false, {}, 1},
            dspi::DcReferenceBiasEndpoint{false, {}, 1}};
    std::vector<dspi::DcStudyImpactLimits> limits(in.pcm.size(), in.limits);
    const auto comparison = dspi::dc_ds_reference(span_of(xspans), span_of(yspans),
        in.fs, scopes, bias, limits, true, 65536, cancel);
    if (!comparison || !comparison->interval) return std::nullopt;
    const auto den = comparison->interval->denominator;
    const auto signed_mag = [den](const dspi::DcStudyScore& s) -> std::optional<double> {
        return exact_ratio_units_to_double(s.magnitude, s.negative, den, -2148);
    };
    const auto lower = signed_mag(comparison->interval->lower);
    const auto upper = signed_mag(comparison->interval->upper);
    if (!lower || !upper) return std::nullopt;
    return build_single_channel("DC-08", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("delta_lower", *lower, ParameterUnit::energy),
         param("delta_upper", *upper, ParameterUnit::energy),
         param("impact_pass", comparison->impact_pass ? 1.0 : 0.0, ParameterUnit::flag)},
        "DS1/DS2 exact conditional benefit/impact only - no autonomous repair", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dc09_diagnostic(
    const DcDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.after.size() != in.pcm.size() || in.first >= in.end ||
        in.end > in.pcm.front().size() || in.fs == 0) return std::nullopt;
    const auto xspans = const_spans(in.pcm);
    const auto yspans = const_spans(in.after);
    std::vector<dspi::DcStudyScope> scopes(in.pcm.size());
    for (std::size_t c = 0; c < scopes.size(); ++c)
        scopes[c] = dspi::DcStudyScope{static_cast<std::size_t>(in.first),
            static_cast<std::size_t>(in.end)};
    // DC-09 actual edit peak / mean-square are independent of the DC-08 bias
    // interval premise; the zero-bias endpoint is used only if explicitly
    // supplied, otherwise the interval is withheld by the reference itself.
    std::vector<std::optional<dspi::DcStudyBias>> bias(in.pcm.size());
    if (in.zero_bias_supplied_premise) {
        for (auto& item : bias)
            item = dspi::DcStudyBias{dspi::DcReferenceBiasEndpoint{false, {}, 1},
                dspi::DcReferenceBiasEndpoint{false, {}, 1}};
    }
    std::vector<dspi::DcStudyImpactLimits> limits(in.pcm.size(), in.limits);
    const auto comparison = dspi::dc_ds_reference(span_of(xspans), span_of(yspans),
        in.fs, scopes, bias, limits, true, 65536, cancel);
    if (!comparison || comparison->channels.size() <= in.channel) return std::nullopt;
    const auto& row = comparison->channels[in.channel];
    if (row.count == 0) return std::nullopt;
    // DcStudyImpactRow::peak is exact |y-x| in units 2^-1074 per sample max.
    const auto peak = exact_ratio_units_to_double(row.peak, false, 1, -1074);
    // DcStudyImpactRow::square_sum is SUM of (y-x)^2 in units 2^-2148 with
    // row.count as the MS denominator (dc_reference_ds.hpp). Report the exact
    // mean-square square_sum/count, not the raw sum.
    const auto ms = exact_ratio_units_to_double(row.square_sum, false, row.count, -2148);
    if (!peak || !ms) return std::nullopt;
    return build_single_channel("DC-09", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("edit_peak", *peak, ParameterUnit::normalized_fs),
         param("edit_mean_square", *ms, ParameterUnit::energy)},
        "DS2 protection/impact diagnostic only - no fade or applied action", in.stale);
}

} // namespace rgsml::app::ah_insight::diagnostic
