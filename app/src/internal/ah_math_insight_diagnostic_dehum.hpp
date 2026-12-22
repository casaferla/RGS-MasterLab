#pragma once
// AH-03 Dehum diagnostic carriers (DH-02..DH-18). Isolated private
// reference primitives on immutable/private PCM copies only.
#include "ah_math_insight_diagnostic_common.hpp"
#include "dsp/src/internal/dehum_reference_spectral_peaks.hpp"
#include "dsp/src/internal/dehum_reference_frequency.hpp"
#include "dsp/src/internal/dehum_reference_plan.hpp"
#include "dsp/src/internal/dehum_reference_kernel.hpp"
#include "dsp/src/internal/dehum_reference_transfer.hpp"
#include "dsp/src/internal/dehum_reference_impact_geometry.hpp"
#include "dsp/src/internal/dehum_reference_impact.hpp"
#include "dsp/src/internal/dehum_reference_orchestration.hpp"
#include "dsp/src/internal/dehum_reference_qo_search.hpp"
#include "dsp/src/internal/dehum_reference_qo_bound.hpp"
#include "dsp/src/internal/dehum_reference_search_budget.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace rgsml::app::ah_insight::diagnostic {
namespace dspi = rgsml::dsp::internal;

struct DehumDiagnosticInput final {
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
    double frequency_hz{1000.0};
    double q{20.0};
    double depth_db{-12.0};
    std::vector<double> probes;
    std::vector<double> amplitudes;
    std::vector<double> radii;
    std::vector<dspi::DehumReferenceFrequencyBand> bands;
    std::vector<std::uint64_t> assignment;
    dspi::DehumReferenceFrequencyBand fundamental{{50, 1}, {60, 1}};
    dspi::DehumReferenceFrequency nyquist{24000, 1};
    std::vector<dspi::DehumReferenceSearchBand> search_bands;
    std::vector<std::size_t> weights;
    bool stale{};
};

namespace dehum_diag_detail {
[[nodiscard]] inline double freq_double(dspi::DehumReferenceFrequency f) {
    return static_cast<double>(static_cast<long double>(f.numerator) /
        static_cast<long double>(f.denominator));
}
[[nodiscard]] inline rgsml::audio::ChannelLayout layout(std::size_t channels) {
    return channels == 1 ? rgsml::audio::ChannelLayout::MONO_C
                         : rgsml::audio::ChannelLayout::STEREO_LR;
}
[[nodiscard]] inline std::vector<dspi::DehumReferenceFrequency> one_line(double hz) {
    const auto ticks = static_cast<std::uint64_t>(std::llround(hz * 1000.0));
    return {dspi::DehumReferenceFrequency{ticks == 0 ? 1 : ticks, 1000}};
}
[[nodiscard]] inline std::vector<rgsml::dsp::DehumSectionPreflight> one_section(
    double hz, double q, double depth_db) {
    const bool bell = depth_db < 0.0;
    return {rgsml::dsp::DehumSectionPreflight{
        bell ? rgsml::dsp::EqFilterType::BELL : rgsml::dsp::EqFilterType::NOTCH,
        hz, q, bell ? std::optional<double>{depth_db} : std::nullopt, true}};
}
[[nodiscard]] inline std::optional<std::vector<std::vector<double>>> run_crop(
    const DehumDiagnosticInput& in, const std::vector<rgsml::dsp::DehumSectionPreflight>& sections,
    const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm)) return std::nullopt;
    const auto spans = const_spans(in.pcm);
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const rgsml::dsp::DehumT1Geometry region{frames, 0, frames,
        frames > 0 ? 0 : 0, 0};
    return dspi::dehum_reference_crop(span_of(spans), static_cast<double>(in.fs),
        rgsml::dsp::EqRouting::STEREO, sections, region, 0, frames, cancel);
}
} // namespace dehum_diag_detail

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh02_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (in.probes.size() < 3 || in.probes.size() != in.amplitudes.size() ||
        (in.radii.empty() && false)) return std::nullopt;
    auto radii = in.radii;
    if (radii.empty()) radii.assign(in.probes.size(), 0.0);
    if (radii.size() != in.probes.size()) return std::nullopt;
    const auto peaks = dspi::dehum_reference_conditional_peaks(in.probes, in.amplitudes,
        radii, in.fs, in.probes.size(), cancel);
    if (!peaks || peaks->empty()) return std::nullopt;
    const auto it = std::find_if(peaks->begin(), peaks->end(), [](const auto& r) {
        return r.kind == dspi::DehumConditionalPeakKind::strict;});
    const auto& row = it != peaks->end() ? *it : peaks->front();
    return build_single_channel("DH-02", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("probe_frequency", row.frequency, ParameterUnit::hertz),
         param("probe_amplitude", row.amplitude, ParameterUnit::dimensionless)},
        "HE1/HE2 sampled spectral observation only - no product policy", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh03_diagnostic(
    const DehumDiagnosticInput& in) {
    if (in.bands.empty() || in.bands.size() != in.assignment.size()) return std::nullopt;
    const auto result = dspi::dehum_reference_harmonic_intersection(in.bands,
        in.assignment, in.fundamental, in.nyquist);
    if (!result || !result->compatible) return std::nullopt;
    return build_single_channel("DH-03", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("interval_low_hz", dehum_diag_detail::freq_double(result->compatible->low),
             ParameterUnit::hertz),
         param("interval_high_hz", dehum_diag_detail::freq_double(result->compatible->high),
             ParameterUnit::hertz)},
        "GH1 conditional harmonic compatibility only - alternatives preserved", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh04_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || in.fs == 0) return std::nullopt;
    const auto shape = in.depth_db < 0.0 ? rgsml::dsp::EqFilterType::BELL
                                         : rgsml::dsp::EqFilterType::NOTCH;
    const dspi::DehumReferenceShapeOption option{shape, in.q,
        shape == rgsml::dsp::EqFilterType::BELL ? std::optional<double>{in.depth_db} : std::nullopt};
    const std::array<dspi::DehumReferenceShapeOption, 1> options{option};
    const std::array<rgsml::dsp::EqRouting, 1> routes{rgsml::dsp::EqRouting::STEREO};
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const std::array<rgsml::dsp::DehumT1Geometry, 1> scopes{{
        rgsml::dsp::DehumT1Geometry{frames, 0, frames, 0, 0}}};
    if (!dspi::dehum_reference_configuration_valid(in.fs, dehum_diag_detail::layout(in.channel_count),
        frames, options, routes, scopes, 2, 4, cancel)) return std::nullopt;
    const auto sections = rgsml::dsp::DehumSectionPreflight{shape, in.frequency_hz, in.q,
        option.depth_db, true};
    const std::array<rgsml::dsp::DehumSectionPreflight, 1> section_array{sections};
    const auto spans = const_spans(in.pcm);
    const auto out = dspi::dehum_reference_crop(span_of(spans), static_cast<double>(in.fs),
        rgsml::dsp::EqRouting::STEREO, section_array, scopes.front(), 0, frames, cancel);
    if (!out) return std::nullopt;
    return build_single_channel("DH-04", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("center_hz", in.frequency_hz, ParameterUnit::hertz),
         param("q_factor", in.q, ParameterUnit::dimensionless),
         param("depth_db", option.depth_db.value_or(0.0), ParameterUnit::decibel)},
        "Private reference shape response only - illustrative, not preset or measure", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh05_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm)) return std::nullopt;
    const std::vector<std::vector<dspi::DehumReferenceFrequency>> lines{
        dehum_diag_detail::one_line(in.frequency_hz)};
    const std::array<dspi::DehumReferenceShapeOption, 1> options{{
        {rgsml::dsp::EqFilterType::NOTCH, in.q, std::nullopt}}};
    const std::array<rgsml::dsp::EqRouting, 1> routes{rgsml::dsp::EqRouting::STEREO};
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const std::array<rgsml::dsp::DehumT1Geometry, 1> scopes{{
        rgsml::dsp::DehumT1Geometry{frames, 0, frames, 0, 0}}};
    const auto plans = dspi::dehum_reference_materialize_group(lines, in.fs,
        dehum_diag_detail::layout(in.channel_count), frames, options, routes, scopes, 2, 16, cancel);
    if (!plans || plans->empty()) return std::nullopt;
    return build_single_channel("DH-05", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("section_count", static_cast<double>(plans->front().sections.size()), ParameterUnit::count),
         param("plan_count", static_cast<double>(plans->size()), ParameterUnit::count)},
        "Private ordered serial filter bank reference only - full-origin state", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh06_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || in.pcm.size() != 2) return std::nullopt;
    const auto sections = dehum_diag_detail::one_section(in.frequency_hz, in.q, in.depth_db);
    const auto spans = const_spans(in.pcm);
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const rgsml::dsp::DehumT1Geometry region{frames, 0, frames, 0, 0};
    const auto out = dspi::dehum_reference_crop(span_of(spans), static_cast<double>(in.fs),
        rgsml::dsp::EqRouting::LEFT, sections, region, 0, frames, cancel);
    if (!out || out->size() != 2) return std::nullopt;
    bool preserved = true;
    for (std::size_t i = 0; i < in.pcm[1].size(); ++i)
        preserved = preserved && in.pcm[1][i] == (*out)[1][i];
    if (!preserved) return std::nullopt;
    return build_single_channel("DH-06", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("routing_code", static_cast<double>(static_cast<int>(rgsml::dsp::EqRouting::LEFT)),
             ParameterUnit::count),
         param("channels", static_cast<double>(in.pcm.size()), ParameterUnit::count)},
        "Private explicit routing reference only - non-target channel bits preserved", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh07_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || in.pcm.front().size() < 12) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const std::int64_t begin = 4;
    const std::int64_t end = frames - 4;
    const rgsml::dsp::DehumT1Geometry region{frames, begin, end, 2, 2};
    if (!rgsml::dsp::dehum_t1_geometry_valid(region)) return std::nullopt;
    const auto sections = dehum_diag_detail::one_section(in.frequency_hz, in.q, in.depth_db);
    const auto spans = const_spans(in.pcm);
    const auto out = dspi::dehum_reference_crop(span_of(spans), static_cast<double>(in.fs),
        rgsml::dsp::EqRouting::STEREO, sections, region, begin, end, cancel);
    if (!out) return std::nullopt;
    return build_single_channel("DH-07", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("region_begin", static_cast<double>(begin), ParameterUnit::frames),
         param("region_end", static_cast<double>(end), ParameterUnit::frames),
         param("ramp_frames", static_cast<double>(region.left_ramp + region.right_ramp),
             ParameterUnit::frames)},
        "Private T1 full-origin raised-cosine scope geometry only", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh08_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const dspi::DehumQOTransferPremises tp{true, true, true, true, true};
    const auto epsilon = dspi::dehum_qo_reference_epsilon(10.0, 40.0, 20.0, 1.0, 1.0, tp);
    const dspi::DehumQOScorePremises sp{true, true, true, true, true};
    const auto lower = dspi::dehum_qo_reference_score_lower(1.0, 1.0, 0.1, 1.0, 0.1, sp);
    if (!epsilon || !lower) return std::nullopt;
    (void)cancel;
    return build_single_channel("DH-08", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("epsilon_upper", *epsilon, ParameterUnit::dimensionless),
         param("score_lower", *lower, ParameterUnit::dimensionless)},
        "S-A/QO1 private conditional common-Q bound only - no certified outcome", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh09_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (in.probes.size() < 3 || in.amplitudes.size() < in.probes.size() ||
        in.radii.size() != in.amplitudes.size()) return std::nullopt;
    std::vector<std::span<const double>> amps;
    std::vector<std::span<const double>> radii;
    amps.emplace_back(in.amplitudes.data(), in.probes.size());
    radii.emplace_back(in.radii.data(), in.probes.size());
    const std::array<dspi::DehumReferenceSeriesInput, 1> series{{
        {amps.front(), radii.front()}}};
    const dspi::DehumReferenceSearchBudget budget{{16, 100000, 100000, 100, 100, 100, 100}, {}};
    const auto search = dspi::dehum_reference_compose_he2(in.probes, series, 1, 1,
        in.fs, 2, budget, cancel);
    if (!search) return std::nullopt;
    std::size_t sets = 0;
    for (const auto& row : search->series) sets += row.sets.size();
    return build_single_channel("DH-09", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("series_profiles", static_cast<double>(search->series.size()), ParameterUnit::count),
         param("alternative_sets", static_cast<double>(sets), ParameterUnit::count)},
        "GQ1 private finite search composition only - no best-so-far publication", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh10_diagnostic(
    const DehumDiagnosticInput& in) {
    const dspi::DehumReferenceTransferPremises premises{true, true, true, true, true};
    const auto bound = dspi::dehum_reference_transfer_bound(0.1, 0.2, 0.3, premises);
    if (!bound) return std::nullopt;
    const auto exact = units32_to_double(bound->exact_units, false, -2148);
    const auto upper = bound->finite_upper.value_or(0.0);
    return build_single_channel("DH-10", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("transfer_energy", exact, ParameterUnit::energy),
         param("transfer_upper", upper, ParameterUnit::energy)},
        "TR1 conditional transferred disturbance bound only - schematic L2 ball", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh11_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (in.search_bands.empty()) return std::nullopt;
    const auto sets = dspi::dehum_reference_disjoint_sets(in.search_bands, 2, 512, 128, cancel);
    if (!sets) return std::nullopt;
    const auto& b = in.search_bands.front();
    return build_single_channel("DH-11", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("band_low_hz", b.low, ParameterUnit::hertz),
         param("band_high_hz", b.high, ParameterUnit::hertz),
         param("alternative_sets", static_cast<double>(sets->sets.size()), ParameterUnit::count)},
        "HE2 private disjoint band alternatives only - touching bands excluded", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh12_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (in.bands.empty() || !finite_planes(in.pcm)) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    std::vector<dspi::DehumReferenceShapeOption> options{{
        {rgsml::dsp::EqFilterType::NOTCH, 20.0, std::nullopt}}};
    const std::vector<rgsml::dsp::EqRouting> routes{rgsml::dsp::EqRouting::STEREO};
    const std::vector<rgsml::dsp::DehumT1Geometry> scopes{
        {frames, 0, frames, 0, 0}};
    const auto result = dspi::dehum_reference_materialize_independent(in.bands,
        in.fs, dehum_diag_detail::layout(in.channel_count), frames, 1, options,
        routes, scopes, 2, 8, 64, 64, cancel);
    if (!result) return std::nullopt;
    const auto centre = dehum_diag_detail::freq_double(
        in.bands.front().low);
    return build_single_channel("DH-12", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("line_centre_hz", centre, ParameterUnit::hertz),
         param("plan_count", static_cast<double>(result->plans.size()), ParameterUnit::count)},
        "GH1 private independent line-centre grid only - no common fundamental", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh13_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        in.pcm.size() != in.after.size() || in.pcm.size() != in.channel_count)
        return std::nullopt;
    const auto xs = const_spans(in.pcm);
    const auto ys = const_spans(in.after);
    const std::array<dspi::DehumReferenceImpactScale, 1> scales{{
        {static_cast<std::size_t>(in.pcm.front().size()),
         static_cast<std::size_t>(in.pcm.front().size()), 1.0, 1.0}}};
    const auto result = dspi::dehum_reference_impact(span_of(xs), span_of(ys),
        scales, 1.0, 8, 100000, cancel);
    if (!result || result->rows.size() <= in.channel) return std::nullopt;
    const auto& row = result->rows[in.channel];
    return build_single_channel("DH-13", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("window_peak", units32_to_double(row.peak_units, false, -1074),
             ParameterUnit::normalized_fs),
         param("window_mean_square", units32_to_double(row.square_sum_units, false, -2148),
             ParameterUnit::energy)},
        "AP1 private multiscale window impact diagnostic only - no production limit", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh14_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (in.weights.empty()) return std::nullopt;
    const auto count = dspi::dehum_reference_bank_count(in.weights, 2, 1, 1, 1024);
    const auto ordinals = dspi::dehum_reference_bank_ordinals(in.weights, 2, 1, 1, 1024, cancel);
    if (!count || !ordinals) return std::nullopt;
    return build_single_channel("DH-14", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("bank_count", static_cast<double>(*count), ParameterUnit::count),
         param("ordinal_count", static_cast<double>(ordinals->size()), ParameterUnit::count)},
        "GH2 exact pre-count and canonical ordinals only - no truncation", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh15_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const dspi::DehumQOReferencePremises premises{true, true, true, true, true, true};
    const auto evaluate = [](std::size_t ordinal) -> std::optional<double> {
        return -1.0 * static_cast<double>(ordinal + 1);
    };
    const auto lower = [](std::size_t, std::size_t) -> std::optional<dspi::DehumQOReferenceBound> {
        return std::nullopt;
    };
    const auto study = dspi::dehum_qo_reference_search(4, 8, premises, evaluate, lower, cancel);
    if (!study || !study->winner || !study->winner_upper) return std::nullopt;
    return build_single_channel("DH-15", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("winner_upper", *study->winner_upper, ParameterUnit::dimensionless),
         param("pruned_count", static_cast<double>(study->pruned.size()), ParameterUnit::count)},
        "QO1/QO2 private common-Q branch-and-bound study only - no certified winner", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh16_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (in.probes.size() < 3 || in.amplitudes.size() < in.probes.size() ||
        in.radii.size() != in.amplitudes.size()) return std::nullopt;
    std::vector<std::span<const double>> amps;
    std::vector<std::span<const double>> radii;
    amps.emplace_back(in.amplitudes.data(), in.probes.size());
    radii.emplace_back(in.radii.data(), in.probes.size());
    const std::array<dspi::DehumReferenceSeriesInput, 1> series{{
        {amps.front(), radii.front()}}};
    const dspi::DehumReferenceSearchBudget budget{{16, 100000, 100000, 100, 100, 100, 100}, {}};
    const auto search = dspi::dehum_reference_compose_he2(in.probes, series, 1, 1,
        in.fs, 2, budget, cancel);
    if (!search) return std::nullopt;
    std::size_t used_sum = 0, cap_sum = 0;
    for (std::size_t i = 0; i < search->budget.used.size(); ++i) {
        used_sum += search->budget.used[i];
        cap_sum += search->budget.caps[i];
    }
    return build_single_channel("DH-16", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("used_work_units", static_cast<double>(used_sum), ParameterUnit::count),
         param("cap_work_units", static_cast<double>(cap_sum), ParameterUnit::count)},
        "GQ1 seven cumulative abstract work counters only - not host resource bound", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh17_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm)) return std::nullopt;
    const auto sections = dehum_diag_detail::one_section(in.frequency_hz, in.q, in.depth_db);
    const auto out = dehum_diag_detail::run_crop(in, sections, cancel);
    if (!out) return std::nullopt;
    Planes result = *out;
    return build_single_channel("DH-17", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("kernel_output_peak", peak_abs(result), ParameterUnit::normalized_fs),
         param("kernel_sections", static_cast<double>(sections.size()), ParameterUnit::count)},
        "Private DF2T recurrence reference only - not a new FP graph", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh18_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || in.pcm.front().size() < 32) return std::nullopt;
    const auto sections = dehum_diag_detail::one_section(in.frequency_hz, in.q, in.depth_db);
    const auto full = dehum_diag_detail::run_crop(in, sections, cancel);
    if (!full) return std::nullopt;
    const auto spans = const_spans(in.pcm);
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const rgsml::dsp::DehumT1Geometry region{frames, 0, frames, 0, 0};
    const auto crop = dspi::dehum_reference_crop(span_of(spans), static_cast<double>(in.fs),
        rgsml::dsp::EqRouting::STEREO, sections, region, 4, 20, cancel);
    if (!crop) return std::nullopt;
    bool exact = true;
    for (std::size_t c = 0; c < full->size(); ++c) {
        if ((*crop)[c].size() != 16) { exact = false; break; }
        for (std::size_t i = 0; i < 16; ++i)
            exact = exact && ((*crop)[c][i] == (*full)[c][i + 4]);
    }
    if (!exact) return std::nullopt;
    return build_single_channel("DH-18", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("crop_frames", 16.0, ParameterUnit::frames),
         param("full_origin_frames", static_cast<double>(frames), ParameterUnit::frames),
         param("exact_match", 1.0, ParameterUnit::flag)},
        "Private full-origin checkpoint compatibility simulation only", in.stale);
}

} // namespace rgsml::app::ah_insight::diagnostic
