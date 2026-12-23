#pragma once
// AH-03R isolated recovery carriers for DC-10, DC-11, CL-08, CL-16 and
// explicit contextual (non-event) carriers for DC-03 and CA-01..CA-10.
// Diagnostic-only private reference math/premises on immutable input or
// private copy. No O2-P1 activation, no consent, no playback/listening,
// no productive receipt, no PCM/project mutation or repair admission.
#include "ah_math_insight_diagnostic_common.hpp"
#include "../../../dsp/src/internal/dc_reference_dr_pair.hpp"
#include "../../../dsp/src/internal/declip_context_reference.hpp"
#include <rgsml/core/checked_integer.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rgsml::app::ah_insight::diagnostic {
namespace dspi = rgsml::dsp::internal;

// ---------------- DC-10: prospective DR1 route predicate (non-issuing) ------
struct Dc10DiagnosticInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{};
    std::size_t channel{};
    Id first{};
    Id end{};
    Planes pcm;
    Planes after;
    std::uint64_t fs{};
    std::vector<std::optional<dspi::DcStudyBias>> bias;
    std::vector<dspi::DcStudyImpactLimits> limits;
    bool zero_bias_supplied_premise{};
    dspi::DcStudyReviewRoute route{dspi::DcStudyReviewRoute::certified};
    dspi::DcStudyReviewPremises review{};
    dspi::DcStudySelection selection{};
    bool full_tap_premise{};
    dspi::DcStudyStagePremises stage{};
    bool stale{};
};

[[nodiscard]] inline std::optional<InsightSnapshot> make_dc10_diagnostic(
    const Dc10DiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.after.size() != in.pcm.size() ||
        in.after.front().size() != in.pcm.front().size() ||
        in.first >= in.end || in.end > in.pcm.front().size() || in.fs == 0 ||
        !in.zero_bias_supplied_premise || in.limits.empty()) return std::nullopt;
    const auto xs = const_spans(in.pcm);
    const auto ys = const_spans(in.after);
    std::vector<dspi::DcStudyScope> scopes(in.pcm.size());
    for (std::size_t c = 0; c < scopes.size(); ++c)
        scopes[c] = dspi::DcStudyScope{static_cast<std::size_t>(in.first),
            static_cast<std::size_t>(in.end)};
    auto bias = in.bias;
    if (bias.empty()) {
        bias.assign(in.pcm.size(), std::nullopt);
        for (auto& item : bias)
            item = dspi::DcStudyBias{dspi::DcReferenceBiasEndpoint{false, {}, 1},
                dspi::DcReferenceBiasEndpoint{false, {}, 1}};
    }
    if (bias.size() != in.pcm.size()) return std::nullopt;
    auto limits = in.limits;
    if (limits.size() == 1 && in.pcm.size() > 1)
        limits.assign(in.pcm.size(), limits.front());
    if (limits.size() != in.pcm.size()) return std::nullopt;
    const auto actual = dspi::dc_ds_reference(span_of(xs), span_of(ys), in.fs,
        scopes, bias, limits, true, 65536, cancel);
    if (!actual) return std::nullopt;
    const auto state = dspi::dc_dr1_classify(in.route, in.review, in.full_tap_premise,
        &*actual, in.selection, cancel);
    const bool stage = dspi::dc_dr1_stage(in.route, in.review, in.full_tap_premise,
        &*actual, in.selection, in.stage, cancel);
    return build_single_channel("DC-10", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("route_code", static_cast<double>(static_cast<int>(in.route)), ParameterUnit::count),
         param("review_state_code", static_cast<double>(static_cast<int>(state)), ParameterUnit::count),
         param("stage_predicate", stage ? 1.0 : 0.0, ParameterUnit::flag)},
        "DR1 private non-issuing prospective route predicate only - no O2-P1 or consent", in.stale);
}

// ---------------- DC-11: private aligned common-gain pair --------------------
struct Dc11DiagnosticInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{};
    std::size_t channel{};
    Id first{};
    Id end{};
    Planes pcm;
    Planes after;
    std::uint64_t fs{};
    std::vector<std::optional<dspi::DcStudyBias>> bias;
    std::vector<dspi::DcStudyImpactLimits> limits;
    bool zero_bias_supplied_premise{};
    bool independent_exact_limits{};
    dspi::DcStudyReviewRoute route{dspi::DcStudyReviewRoute::certified};
    dspi::DcStudyReviewPremises review{};
    dspi::DcStudySelection selection{};
    double common_gain{};
    std::size_t sample_cap{};
    bool stale{};
};

[[nodiscard]] inline std::optional<InsightSnapshot> make_dc11_diagnostic(
    const Dc11DiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.after.size() != in.pcm.size() ||
        in.after.front().size() != in.pcm.front().size() ||
        in.first >= in.end || in.end > in.pcm.front().size() || in.fs == 0 ||
        !in.zero_bias_supplied_premise || in.limits.empty() || !in.independent_exact_limits ||
        in.sample_cap == 0) return std::nullopt;
    const auto xs = const_spans(in.pcm);
    const auto ys = const_spans(in.after);
    const auto n = in.pcm.front().size();
    std::vector<dspi::DcStudyScope> scopes(in.pcm.size(),
        dspi::DcStudyScope{0, n});
    auto bias = in.bias;
    if (bias.empty()) {
        bias.assign(in.pcm.size(), std::nullopt);
        for (auto& item : bias)
            item = dspi::DcStudyBias{dspi::DcReferenceBiasEndpoint{false, {}, 1},
                dspi::DcReferenceBiasEndpoint{false, {}, 1}};
    }
    if (bias.size() != in.pcm.size()) return std::nullopt;
    auto limits = in.limits;
    if (limits.size() == 1 && in.pcm.size() > 1)
        limits.assign(in.pcm.size(), limits.front());
    if (limits.size() != in.pcm.size()) return std::nullopt;
    const auto pair = dspi::dc_dr1_pair(in.route, in.review, xs, ys, in.fs, scopes,
        bias, limits, true, in.selection, in.common_gain, in.sample_cap, cancel);
    if (!pair || pair->end <= pair->begin || pair->a.empty() || pair->b.empty())
        return std::nullopt;
    double peak = 0.0;
    for (const auto* arm : {&pair->a, &pair->b})
        for (const auto& plane : *arm)
            for (double v : plane) peak = std::max(peak, std::abs(v));
    if (!std::isfinite(peak)) return std::nullopt;
    return build_single_channel("DC-11", in.owner, in.instance, in.revision,
        in.channel_count, in.channel,
        static_cast<Id>(pair->begin), static_cast<Id>(pair->end),
        {param("crop_frames", static_cast<double>(pair->end - pair->begin), ParameterUnit::frames),
         param("common_gain", pair->common_gain, ParameterUnit::dimensionless),
         param("pair_peak", peak, ParameterUnit::normalized_fs)},
        "DR1 private aligned crop/common-gain A/B study only - no transport/listening/consent", in.stale);
}

// ---------------- CL-08: isolated R11/CC2 prerequisite predicate -------------
struct Cl08DiagnosticInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{};
    std::size_t channel{};
    Id first{};
    Id end{};
    Planes pcm;
    std::uint64_t fs{};
    rgsml::dsp::DeclipH10Polarity polarity{rgsml::dsp::DeclipH10Polarity::positive};
    std::vector<dspi::DeclipEvidenceInterval> latent;
    std::vector<double> observed_radii;
    dspi::DeclipEvidenceInterval rail{};
    dspi::DeclipEvidencePremises evidence_premises{};
    dspi::DeclipPrerequisiteInput prerequisite{};
    std::size_t region_cap{};
    std::size_t tap_sample_cap{};
    bool stale{};
};

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl08_diagnostic(
    const Cl08DiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.first >= in.end || in.end > in.pcm.front().size() || in.fs == 0 ||
        in.region_cap == 0 || in.tap_sample_cap == 0) return std::nullopt;
    const auto xs = const_spans(in.pcm);
    const rgsml::dsp::DeclipH10Region region{in.channel, static_cast<std::int64_t>(in.first),
        static_cast<std::int64_t>(in.end), in.polarity};
    const auto evidence = dspi::declip_ce2_native_reference(span_of(xs), in.fs, region,
        in.latent, in.observed_radii, in.rail, in.evidence_premises,
        in.region_cap, in.tap_sample_cap, cancel);
    if (evidence.status == dspi::DeclipEvidenceStatus::invalid) return std::nullopt;
    const auto prereq = dspi::declip_cc2_prerequisites(in.prerequisite, evidence, cancel);
    if (prereq.status == dspi::DeclipPrerequisiteStatus::invalid) return std::nullopt;
    const double blocked = prereq.blocked_at
        ? static_cast<double>(static_cast<int>(*prereq.blocked_at)) : 255.0;
    const bool full_strict = evidence.full_strict &&
        *evidence.full_strict == dspi::DeclipEvidenceStrict::forced;
    return build_single_channel("CL-08", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("context_status", static_cast<double>(static_cast<int>(prereq.status)),
             ParameterUnit::count),
         param("blocked_stage", blocked, ParameterUnit::count),
         param("full_strict", full_strict ? 1.0 : 0.0, ParameterUnit::flag)},
        "R11/CC2 isolated prerequisite study only - production H11a policy remains HOLD", in.stale);
}

// ---------------- CL-16: isolated checked frame-budget materialization ------
struct Cl16DiagnosticInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{};
    std::size_t channel{};
    Id first{};
    Id end{};
    bool has_materialized_budget{};
    std::uint64_t materialized_frames{};
    std::uint64_t rational_ms_numerator{};
    std::uint64_t rational_ms_denominator{};
    std::uint64_t fs{};
    bool stale{};
};

struct FrameBudgetResult final {
    std::uint64_t effective_frames{};
    bool materialized{};
    bool rational_floor{};
};

// Checked floor(a*Fs/(1000*b)) with no rounding up and no minimum-one-frame
// rule; overflow/invalid values refuse rather than wrap.
[[nodiscard]] inline std::optional<FrameBudgetResult> declip_frame_budget_reference(
    bool has_materialized_budget, std::uint64_t materialized_frames,
    std::uint64_t a, std::uint64_t b, std::uint64_t fs) {
    if (has_materialized_budget) {
        if (materialized_frames == 0) return std::nullopt;
        return FrameBudgetResult{materialized_frames, true, false};
    }
    if (a == 0 || b == 0 || fs == 0) return std::nullopt;
    constexpr std::uint64_t max_i64 = 0x7fffffffffffffffULL;
    if (a > max_i64 || b > max_i64 || fs > max_i64) return std::nullopt;
    if (b > max_i64 / 1000ULL) return std::nullopt;
    const auto denominator = core::checked_multiply(
        static_cast<std::int64_t>(b), 1000);
    if (!denominator || !denominator.value()) return std::nullopt;
    const auto product = core::checked_multiply(
        static_cast<std::int64_t>(a), static_cast<std::int64_t>(fs));
    if (!product || !product.value() || *product.value() < 0 ||
        *denominator.value() <= 0)
        return std::nullopt;
    const std::int64_t frames = *product.value() / *denominator.value();
    if (frames < 0) return std::nullopt;
    return FrameBudgetResult{static_cast<std::uint64_t>(frames), false, true};
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_cl16_diagnostic(
    const Cl16DiagnosticInput& in) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.first >= in.end) return std::nullopt;
    const auto result = declip_frame_budget_reference(in.has_materialized_budget,
        in.materialized_frames, in.rational_ms_numerator,
        in.rational_ms_denominator, in.fs);
    if (!result) return std::nullopt;
    return build_single_channel("CL-16", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("effective_frames", static_cast<double>(result->effective_frames), ParameterUnit::frames),
         param("materialized", result->materialized ? 1.0 : 0.0, ParameterUnit::flag),
         param("rational_floor", result->rational_floor ? 1.0 : 0.0, ParameterUnit::flag)},
        "O08 isolated checked frame-budget geometry only - no production carrier", in.stale);
}

// ---------------- DC-03 / CA-01..CA-10 explicit contextual carriers --------
[[nodiscard]] inline const char* contextual_status_text(std::string_view schema) noexcept {
    if (schema == "DC-03") return "Context only: identical PCM may admit different causal explanations; not a causal detector or repair";
    if (schema == "CA-01") return "Context only: ordered stages on private taps and atomic owner publication; no universal module order";
    if (schema == "CA-02") return "Context only: conditional squared-error change bounds; module-specific formulas, no universal metric";
    if (schema == "CA-03") return "Context only: finite conditional selection with complete candidates and independent hard gates";
    if (schema == "CA-04") return "Context only: conceptual classification separate from consent, rendering and application";
    if (schema == "CA-05") return "Context only: aligned actual input and verified candidate with explicit common monitoring gain";
    if (schema == "CA-06") return "Context only: global improvement does not compensate for local harm; local risk gates are independent";
    if (schema == "CA-07") return "Context only: verification, consent, revalidation and owner publication remain separate";
    if (schema == "CA-08") return "Context only: distinct prospective review routes with independent gates; no automatic fallback";
    if (schema == "CA-09") return "Context only: disjoint writes can have read-after-write dependencies; verify transitive closure";
    if (schema == "CA-10") return "Context only: squared-error changes of edits on the same input contain a cross term; ordered stages use successive taps";
    return "Context only - conceptual cross-module contract, not an executed event";
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_contextual_diagnostic(
    const std::string& schema_id, RunKey owner, Id instance, Id revision,
    std::size_t channel_count, std::size_t channel, Id first, Id end, bool stale = false) {
    if ((channel_count != 1 && channel_count != 2) || channel >= channel_count ||
        first >= end) return std::nullopt;
    return make_contextual_snapshot(schema_id, owner, instance, revision, first, end,
        Id{1} << channel, contextual_status_text(schema_id), stale);
}

} // namespace rgsml::app::ah_insight::diagnostic
