#pragma once
// AH-03 Declick/Decrackle diagnostic carriers (IM-02..IM-10).
// Isolated private impulse reference primitives only; no production
// detector, candidate publication, write mask or repair authority.
#include "ah_math_insight_diagnostic_common.hpp"
#include "../../../dsp/src/internal/impulse_reference_hypotheses.hpp"
#include "../../../dsp/src/internal/impulse_reference_alternatives.hpp"
#include "../../../dsp/src/internal/impulse_reference_adapter.hpp"
#include "../../../dsp/src/internal/impulse_reference_kernel.hpp"
#include "../../../dsp/src/internal/impulse_reference_ls.hpp"
#include "../../../dsp/src/internal/impulse_reference_geometry.hpp"
#include "../../../dsp/src/internal/impulse_reference_score.hpp"
#include "../../../dsp/src/internal/impulse_reference_selector.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace rgsml::app::ah_insight::diagnostic {
namespace dspi = rgsml::dsp::internal;

struct ImpulseDiagnosticInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{};
    std::size_t channel{};
    Id first{};
    Id end{};
    Planes pcm;
    Planes after;
    double fs{};
    std::size_t support_begin{};
    std::size_t support_end{};
    std::vector<std::size_t> hypothesis_lengths;
    dspi::ImpulseHypothesisCaps hypothesis_caps{};
    std::vector<dspi::ImpulseHypothesisSupport> protected_intervals;
    bool protection_independently_justified{};
    std::size_t row_cap{};
    std::vector<dspi::ImpulseCurvatureState> curvature_states;
    std::vector<dspi::ImpulseReferenceRecord> records;
    std::vector<dspi::ImpulseReferenceDomain> domains;
    std::vector<std::uint8_t> selected;
    dspi::ImpulseReferenceParameters parameters{};
    bool same_tap_justified{};
    dspi::ImpulseAlternativeCaps alternative_caps{};
    std::int64_t crop_begin{};
    std::int64_t crop_end{};
    // IM-04/IM-10 explicit least-squares matrix (row-major), RHS and policy.
    std::vector<double> ls_matrix;
    std::vector<double> ls_rhs;
    std::size_t ls_rows{};
    std::size_t ls_columns{};
    double ls_rcond{};
    std::size_t ls_sweep_budget{};
    // IM-05/IM-06/IM-07 explicit dependency geometry.
    std::int64_t component_p{};
    std::int64_t component_min_flank{};
    std::int64_t component_maxlen{};
    std::int64_t component_maxspan{};
    bool singleton_component{};
    // IM-09 explicit clean-anchor box and independent premises.
    double anchor_curvature{};
    bool anchor_endpoints_justified{};
    bool anchor_curvature_justified{};
    bool common_binding_justified{};
    std::size_t coordinate_cap{};
    std::size_t sample_cap{};
    bool stale{};
};

namespace impulse_diag_detail {
[[nodiscard]] inline std::optional<dspi::ImpulseHypothesisBank> hypothesis_bank(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.support_begin == 0 || in.support_begin >= in.support_end ||
        in.support_end >= in.pcm.front().size() || in.hypothesis_lengths.empty() ||
        in.hypothesis_caps.hypotheses == 0 || in.hypothesis_caps.residual_terms == 0)
        return std::nullopt;
    const auto x = const_spans(in.pcm);
    const std::array<dspi::ImpulseHypothesisSupport, 1> supports{{
        dspi::ImpulseHypothesisSupport{in.channel, in.support_begin, in.support_end}}};
    return dspi::impulse_ih1_reference(span_of(x), supports, in.hypothesis_lengths,
        in.hypothesis_caps, cancel);
}
[[nodiscard]] inline std::optional<InsightSnapshot> build_impulse(
    const ImpulseDiagnosticInput& in, std::string schema, std::vector<InsightParameter> params,
    std::string status) {
    return build_single_channel(std::move(schema), in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end, std::move(params), std::move(status), in.stale);
}
struct PlanBundle final {
    dspi::ImpulseHypothesisBank bank;
    std::vector<dspi::ImpulseProtectionFlag> flags;
    dspi::ImpulseAlternativePlan plan;
};
[[nodiscard]] inline std::optional<PlanBundle> make_plan(const ImpulseDiagnosticInput& in,
    const std::atomic<bool>* cancel) {
    auto bank = hypothesis_bank(in, cancel);
    if (!bank || !in.protection_independently_justified || in.row_cap == 0 ||
        !in.same_tap_justified || in.alternative_caps.additional == 0 ||
        in.alternative_caps.dp_cells == 0 || in.alternative_caps.sets == 0 ||
        in.alternative_caps.plans == 0 || in.curvature_states.size() != bank->rows.size() ||
        in.domains.empty() || in.parameters.order <= 0 || in.parameters.min_training_rows < in.parameters.order ||
        in.parameters.min_flank < in.parameters.order || in.parameters.max_record <= 0 ||
        in.parameters.max_component < in.parameters.max_record ||
        !std::isfinite(in.parameters.ridge_relative) || in.parameters.ridge_relative <= 0.0 ||
        !std::isfinite(in.parameters.rcond) || in.parameters.rcond <= 0.0 ||
        in.parameters.rcond >= 1.0 || in.parameters.sweep_budget == 0 ||
        in.parameters.matrix_element_cap == 0) return std::nullopt;
    const auto flags = dspi::impulse_ih2_reference(*bank, in.protected_intervals,
        in.protection_independently_justified, in.row_cap, cancel);
    if (!flags) return std::nullopt;
    const std::array<dspi::ImpulseReferenceParameters, 1> grid{{in.parameters}};
    auto plan = dspi::impulse_im1_reference(*bank, in.curvature_states, *flags,
        in.records, in.domains, grid, in.parameters.singleton_record,
        in.same_tap_justified, in.alternative_caps, cancel);
    if (!plan) return std::nullopt;
    return PlanBundle{std::move(*bank), std::move(*flags), std::move(*plan)};
}
[[nodiscard]] inline std::size_t changed_count(const Planes& before, const Planes& after) {
    std::size_t changed = 0;
    for (std::size_t c = 0; c < before.size() && c < after.size(); ++c)
        for (std::size_t i = 0; i < before[c].size() && i < after[c].size(); ++i)
            if (std::bit_cast<std::uint64_t>(before[c][i]) !=
                std::bit_cast<std::uint64_t>(after[c][i])) ++changed;
    return changed;
}
} // namespace impulse_diag_detail

[[nodiscard]] inline std::optional<InsightSnapshot> make_im02_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto bundle = impulse_diag_detail::make_plan(in, cancel);
    if (!bundle) return std::nullopt;
    if (!bundle->plan.alternatives.empty()) {
        const auto records = dspi::impulse_im2_records(bundle->plan, 0, cancel);
        if (!records) return std::nullopt;
    }
    return impulse_diag_detail::build_impulse(in, "IM-02",
        {param("hypotheses", static_cast<double>(bundle->bank.rows.size()), ParameterUnit::count),
         param("alternative_plans", static_cast<double>(bundle->plan.alternatives.size()),
             ParameterUnit::count)},
        "IH1/IM1/IM2 private bounded hypothetical alternatives only - no known-defect promotion");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im03_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!in.protection_independently_justified || in.row_cap == 0)
        return std::nullopt;
    const auto bank = impulse_diag_detail::hypothesis_bank(in, cancel);
    if (!bank) return std::nullopt;
    const auto flags = dspi::impulse_ih2_reference(*bank, in.protected_intervals,
        in.protection_independently_justified, in.row_cap, cancel);
    if (!flags) return std::nullopt;
    std::size_t overlap = 0, eligible = 0;
    for (const auto& f : *flags) {
        if (f.write_overlap || f.endpoint_overlap) ++overlap;
        if (f.eligible_for_private_projection) ++eligible;
    }
    return impulse_diag_detail::build_impulse(in, "IM-03",
        {param("protected_overlap", static_cast<double>(overlap), ParameterUnit::count),
         param("eligible_count", static_cast<double>(eligible), ParameterUnit::count)},
        "IH2 private protected/context flag intersection only - independent protection");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im04_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.first >= in.end || in.ls_rows == 0 || in.ls_columns == 0 ||
        in.ls_matrix.size() != in.ls_rows * in.ls_columns ||
        in.ls_rhs.size() != in.ls_rows || !std::isfinite(in.ls_rcond) ||
        in.ls_rcond <= 0.0 || in.ls_sweep_budget == 0) return std::nullopt;
    const auto coefficients = dspi::impulse_reference_least_squares(
        std::span<const double>(in.ls_matrix), in.ls_rows, in.ls_columns,
        std::span<const double>(in.ls_rhs), in.ls_rcond, in.ls_sweep_budget, cancel);
    if (!coefficients || coefficients->size() != in.ls_columns) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-04",
        {param("coefficient_count", static_cast<double>(coefficients->size()), ParameterUnit::count),
         param("rcond", in.ls_rcond, ParameterUnit::dimensionless)},
        "IK1 private AR ridge least-squares fit only - rank is not confidence");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im05_diagnostic(
    const ImpulseDiagnosticInput& in) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.first >= in.end || in.records.empty() || in.domains.empty() ||
        in.selected.size() != in.records.size() || in.pcm.empty() ||
        in.pcm.size() != in.channel_count || in.channel >= in.pcm.size() ||
        in.component_p < 1 || in.component_min_flank < in.component_p ||
        in.component_maxlen < 1 || in.component_maxspan < in.component_maxlen)
        return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const auto components = dspi::impulse_reference_components(frames, in.channel_count,
        in.records, in.domains, in.selected, in.component_p, in.component_min_flank,
        in.component_maxlen, in.component_maxspan, in.singleton_component);
    if (!components || components->empty()) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-05",
        {param("component_count", static_cast<double>(components->size()), ParameterUnit::count),
         param("component_span", static_cast<double>((*components)[0].end - (*components)[0].begin),
             ParameterUnit::frames)},
        "IK2 private dependency component decomposition only - gap > p fixed model");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im06_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.first >= in.end || in.end > in.pcm.front().size() || in.records.empty() ||
        in.selected.size() != in.records.size() || in.domains.empty() ||
        !in.parameters.singleton_record) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const auto components = dspi::impulse_reference_components(frames,
        in.channel_count, in.records, in.domains, in.selected, in.component_p,
        in.component_min_flank, in.component_maxlen, in.component_maxspan, true);
    if (!components || components->empty()) return std::nullopt;
    const auto x = const_spans(in.pcm);
    const auto out = dspi::impulse_reference_crop(span_of(x), in.fs, in.records, in.domains,
        in.selected, in.parameters, in.crop_begin, in.crop_end, cancel);
    if (!out) return std::nullopt;
    const auto changed = impulse_diag_detail::changed_count(in.pcm, *out);
    return impulse_diag_detail::build_impulse(in, "IM-06",
        {param("singleton_components", static_cast<double>(components->size()), ParameterUnit::count),
         param("changed_samples", static_cast<double>(changed), ParameterUnit::count)},
        "IK2 private singleton residual solve only - no order reduction or mode switch");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im07_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.first >= in.end || in.end > in.pcm.front().size() || in.records.empty() ||
        in.selected.size() != in.records.size() || in.domains.empty() ||
        in.parameters.singleton_record) return std::nullopt;
    const auto x = const_spans(in.pcm);
    const auto out = dspi::impulse_reference_crop(span_of(x), in.fs, in.records, in.domains,
        in.selected, in.parameters, in.crop_begin, in.crop_end, cancel);
    if (!out) return std::nullopt;
    bool outside_preserved = true;
    std::size_t selected_samples = 0;
    for (const auto& r : in.records) {
        bool selected_record = false;
        for (std::size_t i = 0; i < in.selected.size(); ++i)
            if (&r == &in.records[i] && in.selected[i]) selected_record = true;
        if (selected_record) selected_samples += static_cast<std::size_t>(r.end - r.begin);
    }
    for (std::size_t c = 0; c < in.pcm.size(); ++c)
        for (std::size_t i = 0; i < in.pcm[c].size(); ++i) {
            bool selected_sample = false;
            for (std::size_t j = 0; j < in.records.size(); ++j) {
                const auto& r = in.records[j];
                if (in.selected[j] && r.channel == c &&
                    i >= static_cast<std::size_t>(r.begin) &&
                    i < static_cast<std::size_t>(r.end)) selected_sample = true;
            }
            if (!selected_sample && std::bit_cast<std::uint64_t>(in.pcm[c][i]) !=
                std::bit_cast<std::uint64_t>((*out)[c][i])) outside_preserved = false;
        }
    if (!outside_preserved) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-07",
        {param("selected_samples", static_cast<double>(selected_samples), ParameterUnit::count),
         param("outside_preserved", 1.0, ParameterUnit::flag)},
        "IK2 private joint residual solve only - selected samples resolved, outside preserved");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im08_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto bundle = impulse_diag_detail::make_plan(in, cancel);
    if (!bundle || bundle->plan.alternatives.empty()) return std::nullopt;
    const auto records = dspi::impulse_im2_records(bundle->plan, 0, cancel);
    if (!records) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-08",
        {param("hypothesis_sets", static_cast<double>(bundle->plan.alternatives.size()),
             ParameterUnit::count),
         param("expanded_plans", static_cast<double>(bundle->plan.expanded_plans),
             ParameterUnit::count)},
        "IM1/IM2 private finite disjoint alternatives with pre-count only - no promotion/truncation");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im09_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.pcm.size() != in.after.size() || in.pcm.front().size() != in.after.front().size() ||
        in.first >= in.end || in.end > in.pcm.front().size() ||
        in.support_begin >= in.support_end ||
        in.support_end >= in.pcm.front().size() ||
        in.support_end - in.support_begin < 2 ||
        !std::isfinite(in.anchor_curvature) || in.anchor_curvature < 0.0 ||
        !in.anchor_endpoints_justified || !in.anchor_curvature_justified ||
        !in.common_binding_justified || in.coordinate_cap == 0 || in.sample_cap == 0)
        return std::nullopt;
    const auto x = const_spans(in.pcm);
    const auto y = const_spans(in.after);
    const std::array<dspi::ImpulseCleanAnchor, 1> anchors{{
        dspi::ImpulseCleanAnchor{in.channel, in.support_begin, in.support_end,
            in.anchor_curvature, in.anchor_endpoints_justified, in.anchor_curvature_justified}}};
    const auto box = dspi::impulse_is1_box(span_of(x), anchors, in.common_binding_justified,
        in.coordinate_cap, in.sample_cap, cancel);
    if (!box) return std::nullopt;
    const auto score = dspi::impulse_is1_reference(span_of(x), span_of(y), *box,
        in.common_binding_justified, in.coordinate_cap, in.sample_cap, cancel);
    if (!score || !score->interval) return std::nullopt;
    const auto lower = exact_ratio_units_to_double(score->interval->lower.magnitude,
        score->interval->lower.negative, score->interval->denominator, -2148);
    const auto upper = exact_ratio_units_to_double(score->interval->upper.magnitude,
        score->interval->upper.negative, score->interval->denominator, -2148);
    if (!lower || !upper) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-09",
        {param("score_lower", *lower, ParameterUnit::energy),
         param("score_upper", *upper, ParameterUnit::energy),
         param("score_denominator", static_cast<double>(score->interval->denominator), ParameterUnit::count)},
        "IS1 private common chord envelope score only - no defective-as-clean authority");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im10_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.first >= in.end || in.ls_rows == 0 || in.ls_columns == 0 ||
        in.ls_matrix.size() != in.ls_rows * in.ls_columns ||
        in.ls_rhs.size() != in.ls_rows || !std::isfinite(in.ls_rcond) ||
        in.ls_rcond <= 0.0 || in.ls_sweep_budget == 0) return std::nullopt;
    const auto coefficients = dspi::impulse_reference_least_squares(
        std::span<const double>(in.ls_matrix), in.ls_rows, in.ls_columns,
        std::span<const double>(in.ls_rhs), in.ls_rcond, in.ls_sweep_budget, cancel);
    if (!coefficients || coefficients->size() != in.ls_columns) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-10",
        {param("augmented_rows", static_cast<double>(in.ls_rows), ParameterUnit::count),
         param("coefficient_count", static_cast<double>(coefficients->size()), ParameterUnit::count)},
        "IK1 private augmented ridge least-squares only - full numerical rank required");
}

} // namespace rgsml::app::ah_insight::diagnostic
