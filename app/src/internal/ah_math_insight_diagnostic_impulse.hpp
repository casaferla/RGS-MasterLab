#pragma once
// AH-03 Declick/Decrackle diagnostic carriers (IM-02..IM-10).
// Isolated private impulse reference primitives only; no production
// detector, candidate publication, write mask or repair authority.
#include "ah_math_insight_diagnostic_common.hpp"
#include "dsp/src/internal/impulse_reference_hypotheses.hpp"
#include "dsp/src/internal/impulse_reference_alternatives.hpp"
#include "dsp/src/internal/impulse_reference_adapter.hpp"
#include "dsp/src/internal/impulse_reference_kernel.hpp"
#include "dsp/src/internal/impulse_reference_ls.hpp"
#include "dsp/src/internal/impulse_reference_geometry.hpp"
#include "dsp/src/internal/impulse_reference_score.hpp"
#include "dsp/src/internal/impulse_reference_selector.hpp"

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
    std::size_t channel_count{1};
    std::size_t channel{0};
    Id first{};
    Id end{};
    Planes pcm;
    Planes after;
    double fs{48000.0};
    std::size_t support_begin{8};
    std::size_t support_end{16};
    std::vector<std::size_t> hypothesis_lengths{2, 3};
    bool stale{};
};

namespace impulse_diag_detail {
[[nodiscard]] inline dspi::ImpulseReferenceParameters params(bool singleton) {
    return dspi::ImpulseReferenceParameters{2, 8, 2, 8, 32, 1.0e-4, 1.0e-8, 64, 65536, singleton};
}
[[nodiscard]] inline std::optional<dspi::ImpulseHypothesisBank> hypothesis_bank(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm)) return std::nullopt;
    const auto frames = in.pcm.front().size();
    if (in.support_begin == 0 || in.support_begin >= in.support_end ||
        in.support_end >= frames || in.hypothesis_lengths.empty()) return std::nullopt;
    const auto x = const_spans(in.pcm);
    const std::array<dspi::ImpulseHypothesisSupport, 1> supports{{
        dspi::ImpulseHypothesisSupport{in.channel, in.support_begin, in.support_end}}};
    const dspi::ImpulseHypothesisCaps caps{256, 4096};
    return dspi::impulse_ih1_reference(span_of(x), supports, in.hypothesis_lengths, caps, cancel);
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
    if (!bank) return std::nullopt;
    const auto flags = dspi::impulse_ih2_reference(*bank, {}, true, 1024, cancel);
    if (!flags) return std::nullopt;
    std::vector<dspi::ImpulseCurvatureState> curvature(bank->rows.size(),
        dspi::ImpulseCurvatureState::incompatible);
    const std::array<dspi::ImpulseReferenceRecord, 0> known{};
    const std::array<dspi::ImpulseReferenceDomain, 1> domains{{
        dspi::ImpulseReferenceDomain{in.channel, 0,
            static_cast<std::int64_t>(in.pcm.front().size())}}};
    const std::array<dspi::ImpulseReferenceParameters, 1> grid{{params(true)}};
    const dspi::ImpulseAlternativeCaps caps{8, 65536, 1000000, 100000};
    auto plan = dspi::impulse_im1_reference(*bank, curvature, *flags,
        std::span<const dspi::ImpulseReferenceRecord>(known.data(), known.size()),
        domains, grid, true, true, caps, cancel);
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
    const auto bank = impulse_diag_detail::hypothesis_bank(in, cancel);
    if (!bank) return std::nullopt;
    const std::array<dspi::ImpulseHypothesisSupport, 1> protected_intervals{{
        dspi::ImpulseHypothesisSupport{in.channel, in.support_begin + 1, in.support_end}}};
    const auto flags = dspi::impulse_ih2_reference(*bank, protected_intervals, true, 1024, cancel);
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
    const std::array<double, 10> matrix{{1, 0, 0, 1, 1, 1, 1, -1, 2, 1}};
    const std::array<double, 5> rhs{{1.0, 2.0, 3.0, 0.0, 5.0}};
    const auto coefficients = dspi::impulse_reference_least_squares(matrix, 5, 2,
        rhs, 1.0e-10, 64, cancel);
    if (!coefficients) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-04",
        {param("coefficient_count", static_cast<double>(coefficients->size()), ParameterUnit::count),
         param("rcond", 1.0e-10, ParameterUnit::dimensionless)},
        "IK1 private AR ridge least-squares fit only - rank is not confidence");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im05_diagnostic(
    const ImpulseDiagnosticInput& in) {
    const auto frames = in.pcm.empty() ? 64 : static_cast<std::int64_t>(in.pcm.front().size());
    const std::array<dspi::ImpulseReferenceRecord, 2> records{{
        dspi::ImpulseReferenceRecord{in.channel, 8, 10},
        dspi::ImpulseReferenceRecord{in.channel, 14, 16}}};
    const std::array<dspi::ImpulseReferenceDomain, 1> domains{{
        dspi::ImpulseReferenceDomain{in.channel, 0, frames}}};
    const std::array<std::uint8_t, 2> selected{{1, 0}};
    const auto components = dspi::impulse_reference_components(frames, in.channel_count,
        records, domains, selected, 2, 2, 8, 16, false);
    if (!components || components->empty()) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-05",
        {param("component_count", static_cast<double>(components->size()), ParameterUnit::count),
         param("component_span", static_cast<double>((*components)[0].end - (*components)[0].begin),
             ParameterUnit::frames)},
        "IK2 private dependency component decomposition only - gap > p fixed model");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im06_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || in.pcm.size() != in.channel_count) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const std::array<dspi::ImpulseReferenceRecord, 1> records{{
        dspi::ImpulseReferenceRecord{in.channel, 20, 22}}};
    const std::array<dspi::ImpulseReferenceDomain, 1> domains{{
        dspi::ImpulseReferenceDomain{in.channel, 0, frames}}};
    const std::array<std::uint8_t, 1> selected{{1}};
    const auto params = impulse_diag_detail::params(true);
    const auto x = const_spans(in.pcm);
    const auto out = dspi::impulse_reference_crop(span_of(x), in.fs, records, domains,
        selected, params, 0, frames, cancel);
    if (!out) return std::nullopt;
    const auto changed = impulse_diag_detail::changed_count(in.pcm, *out);
    return impulse_diag_detail::build_impulse(in, "IM-06",
        {param("singleton_components", 1.0, ParameterUnit::count),
         param("changed_samples", static_cast<double>(changed), ParameterUnit::count)},
        "IK2 private singleton residual solve only - no order reduction or mode switch");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im07_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || in.pcm.size() != in.channel_count) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const std::array<dspi::ImpulseReferenceRecord, 2> records{{
        dspi::ImpulseReferenceRecord{in.channel, 20, 22},
        dspi::ImpulseReferenceRecord{in.channel, 23, 25}}};
    const std::array<dspi::ImpulseReferenceDomain, 1> domains{{
        dspi::ImpulseReferenceDomain{in.channel, 0, frames}}};
    const std::array<std::uint8_t, 2> selected{{1, 1}};
    const auto params = impulse_diag_detail::params(false);
    const auto x = const_spans(in.pcm);
    const auto out = dspi::impulse_reference_crop(span_of(x), in.fs, records, domains,
        selected, params, 0, frames, cancel);
    if (!out) return std::nullopt;
    bool outside_preserved = true;
    for (std::size_t c = 0; c < in.pcm.size(); ++c)
        for (std::size_t i = 0; i < in.pcm[c].size(); ++i) {
            const bool selected_sample = (c == in.channel && ((i >= 20 && i < 22) ||
                (i >= 23 && i < 25)));
            if (!selected_sample && std::bit_cast<std::uint64_t>(in.pcm[c][i]) !=
                std::bit_cast<std::uint64_t>((*out)[c][i])) outside_preserved = false;
        }
    if (!outside_preserved) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-07",
        {param("selected_samples", 4.0, ParameterUnit::count),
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
        in.pcm.size() != in.after.size() || in.pcm.front().size() != in.after.front().size() ||
        in.pcm.front().size() < in.support_end + 2) return std::nullopt;
    const auto x = const_spans(in.pcm);
    const auto y = const_spans(in.after);
    const std::array<dspi::ImpulseCleanAnchor, 1> anchors{{
        dspi::ImpulseCleanAnchor{in.channel, in.support_begin, in.support_end, 0.01, true, true}}};
    const auto box = dspi::impulse_is1_box(span_of(x), anchors, true, 128, 100000, cancel);
    if (!box) return std::nullopt;
    const auto score = dspi::impulse_is1_reference(span_of(x), span_of(y), *box,
        true, 128, 100000, cancel);
    if (!score || !score->interval) return std::nullopt;
    const auto lower = units32_to_double(score->interval->lower.magnitude, score->interval->lower.negative, -2148) /
        static_cast<double>(score->interval->denominator);
    const auto upper = units32_to_double(score->interval->upper.magnitude, score->interval->upper.negative, -2148) /
        static_cast<double>(score->interval->denominator);
    return impulse_diag_detail::build_impulse(in, "IM-09",
        {param("score_lower", lower, ParameterUnit::energy),
         param("score_upper", upper, ParameterUnit::energy),
         param("score_denominator", static_cast<double>(score->interval->denominator), ParameterUnit::count)},
        "IS1 private common chord envelope score only - no defective-as-clean authority");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_im10_diagnostic(
    const ImpulseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const std::array<double, 12> matrix{{1, 0, 0, 1, 1, 1, 1, -1, 2, 1, 0.5, 0.25}};
    const std::array<double, 6> rhs{{1.0, 2.0, 3.0, 0.0, 5.0, 1.25}};
    const auto coefficients = dspi::impulse_reference_least_squares(matrix, 6, 2,
        rhs, 1.0e-10, 64, cancel);
    if (!coefficients) return std::nullopt;
    return impulse_diag_detail::build_impulse(in, "IM-10",
        {param("augmented_rows", 6.0, ParameterUnit::count),
         param("coefficient_count", static_cast<double>(coefficients->size()), ParameterUnit::count)},
        "IK1 private augmented ridge least-squares only - full numerical rank required");
}

} // namespace rgsml::app::ah_insight::diagnostic
