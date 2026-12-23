#pragma once
// AH-03 Dehum diagnostic carriers (DH-02..DH-18). Isolated private
// reference primitives on immutable/private PCM copies only.
#include "ah_math_insight_diagnostic_common.hpp"
#include "../../../dsp/src/internal/dehum_reference_spectral_peaks.hpp"
#include "../../../dsp/src/internal/dehum_reference_frequency.hpp"
#include "../../../dsp/src/internal/dehum_reference_plan.hpp"
#include "../../../dsp/src/internal/dehum_reference_kernel.hpp"
#include "../../../dsp/src/internal/dehum_reference_transfer.hpp"
#include "../../../dsp/src/internal/dehum_reference_impact_geometry.hpp"
#include "../../../dsp/src/internal/dehum_reference_impact.hpp"
#include "../../../dsp/src/internal/dehum_reference_orchestration.hpp"
#include "../../../dsp/src/internal/dehum_reference_qo_search.hpp"
#include "../../../dsp/src/internal/dehum_reference_qo_bound.hpp"
#include "../../../dsp/src/internal/dehum_reference_search_budget.hpp"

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
    std::size_t channel_count{};
    std::size_t channel{};
    Id first{};
    Id end{};
    Planes pcm;
    Planes after;
    std::uint64_t fs{};
    // Explicit shape parameters (no implicit preset/default).
    double frequency_hz{};
    double q{};
    double depth_db{};
    std::size_t section_cap{};
    std::size_t plan_cap{};
    std::vector<double> probes;
    std::vector<double> amplitudes;
    std::vector<double> radii;
    std::vector<dspi::DehumReferenceFrequencyBand> bands;
    std::vector<std::uint64_t> assignment;
    dspi::DehumReferenceFrequencyBand fundamental{};
    dspi::DehumReferenceFrequency nyquist{};
    std::vector<dspi::DehumReferenceSearchBand> search_bands;
    std::vector<std::size_t> weights;
    // DH-06 explicit routing and DH-07 explicit T1 geometry.
    rgsml::dsp::EqRouting routing{rgsml::dsp::EqRouting::STEREO};
    std::int64_t region_begin{};
    std::int64_t region_end{};
    std::int64_t left_ramp{};
    std::int64_t right_ramp{};
    // DH-08/DH-15 explicit QO study inputs/premises (no hardcoded constants).
    double qo_a{};
    double qo_b{};
    double qo_pivot{};
    double qo_target_norm_upper{};
    double qo_factor_sum_upper{};
    bool qo_transfer_premises_ok{};
    double shifted_norm_lower{};
    double delta_norm_lower{};
    double hum_norm_upper{};
    double radius_lower{};
    double epsilon_upper{};
    bool qo_score_premises_ok{};
    std::vector<double> candidate_scores; // explicit ordinal -> upper score
    std::size_t search_count{};
    std::size_t evaluation_cap{};
    bool qo_search_premises_ok{};
    // DH-09/DH-16 explicit series geometry and seven-counter budget.
    std::size_t search_supports{};
    std::size_t search_channels{};
    std::size_t set_cardinality{};
    dspi::DehumReferenceSearchBudget budget{};
    // DH-10 explicit transfer parameters and premises.
    double transfer_k{};
    double transfer_rho{};
    double transfer_eta{};
    bool transfer_premises_ok{};
    // DH-11 explicit caps.
    std::size_t disjoint_cardinality_cap{};
    std::size_t disjoint_cell_cap{};
    std::size_t disjoint_set_cap{};
    // DH-12 explicit independent-grid geometry/options/caps.
    std::uint64_t divisions{};
    std::vector<dspi::DehumReferenceShapeOption> shape_options;
    std::vector<rgsml::dsp::EqRouting> routes;
    std::vector<rgsml::dsp::DehumT1Geometry> scopes;
    std::size_t band_cap{};
    std::size_t grid_cap{};
    // DH-13 explicit AP1 scales/limits/caps.
    std::vector<dspi::DehumReferenceImpactScale> impact_scales;
    double global_peak_limit{};
    std::size_t window_cap{};
    std::size_t sample_cap{};
    // DH-14 explicit bank count parameters.
    std::size_t bank_section_cap{};
    std::size_t bank_routes{};
    std::size_t bank_scopes{};
    std::size_t bank_plan_cap{};
    // DH-18 explicit crop bounds.
    std::int64_t crop_begin{};
    std::int64_t crop_end{};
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
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.fs == 0 || in.probes.size() < 3 || in.probes.size() != in.amplitudes.size() ||
        in.radii.size() != in.probes.size()) return std::nullopt;
    const auto peaks = dspi::dehum_reference_conditional_peaks(in.probes, in.amplitudes,
        in.radii, in.fs, in.probes.size(), cancel);
    if (!peaks) return std::nullopt;
    const auto it = std::find_if(peaks->begin(), peaks->end(), [](const auto& r) {
        return r.kind == dspi::DehumConditionalPeakKind::strict;});
    // A strict sampled maximum is required; do not present an unassessed edge
    // or unresolved row as a conditional peak.
    if (it == peaks->end()) return std::nullopt;
    return build_single_channel("DH-02", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("probe_frequency", it->frequency, ParameterUnit::hertz),
         param("probe_amplitude", it->amplitude, ParameterUnit::dimensionless)},
        "HE1/HE2 sampled spectral observation only - no product policy", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh03_diagnostic(
    const DehumDiagnosticInput& in) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.bands.empty() || in.bands.size() != in.assignment.size()) return std::nullopt;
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
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.fs == 0 || in.first >= in.end || in.end > in.pcm.front().size() ||
        !std::isfinite(in.frequency_hz) || in.frequency_hz <= 0.0 ||
        !std::isfinite(in.q) || in.q <= 0.0 || !std::isfinite(in.depth_db) ||
        in.section_cap == 0 || in.plan_cap == 0) return std::nullopt;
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
        frames, options, routes, scopes, in.section_cap, in.plan_cap, cancel)) return std::nullopt;
    const auto sections = rgsml::dsp::DehumSectionPreflight{shape, in.frequency_hz, in.q,
        option.depth_db, true};
    const std::array<rgsml::dsp::DehumSectionPreflight, 1> section_array{sections};
    const auto spans = const_spans(in.pcm);
    const auto out = dspi::dehum_reference_crop(span_of(spans), static_cast<double>(in.fs),
        rgsml::dsp::EqRouting::STEREO, section_array, scopes.front(), 0, frames, cancel);
    if (!out || out->size() != in.pcm.size()) return std::nullopt;
    return build_single_channel("DH-04", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("center_hz", in.frequency_hz, ParameterUnit::hertz),
         param("q_factor", in.q, ParameterUnit::dimensionless),
         param("depth_db", option.depth_db.value_or(0.0), ParameterUnit::decibel)},
        "Private reference shape response only - illustrative, not preset or measure", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh05_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.fs == 0 || in.first >= in.end || in.end > in.pcm.front().size() ||
        !std::isfinite(in.frequency_hz) || in.frequency_hz <= 0.0 ||
        !std::isfinite(in.q) || in.q <= 0.0 || in.section_cap == 0 || in.plan_cap == 0)
        return std::nullopt;
    const std::vector<std::vector<dspi::DehumReferenceFrequency>> lines{
        dehum_diag_detail::one_line(in.frequency_hz)};
    const std::array<dspi::DehumReferenceShapeOption, 1> options{{
        {rgsml::dsp::EqFilterType::NOTCH, in.q, std::nullopt}}};
    const std::array<rgsml::dsp::EqRouting, 1> routes{rgsml::dsp::EqRouting::STEREO};
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const std::array<rgsml::dsp::DehumT1Geometry, 1> scopes{{
        rgsml::dsp::DehumT1Geometry{frames, 0, frames, 0, 0}}};
    const auto plans = dspi::dehum_reference_materialize_group(lines, in.fs,
        dehum_diag_detail::layout(in.channel_count), frames, options, routes, scopes,
        in.section_cap, in.plan_cap, cancel);
    if (!plans || plans->empty()) return std::nullopt;
    return build_single_channel("DH-05", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("section_count", static_cast<double>(plans->front().sections.size()), ParameterUnit::count),
         param("plan_count", static_cast<double>(plans->size()), ParameterUnit::count)},
        "Private ordered serial filter bank reference only - full-origin state", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh06_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.channel_count != 2 || in.pcm.size() != 2 || in.fs == 0 ||
        in.first >= in.end || in.end > in.pcm.front().size() ||
        !std::isfinite(in.frequency_hz) || in.frequency_hz <= 0.0 ||
        !std::isfinite(in.q) || in.q <= 0.0 || !std::isfinite(in.depth_db) ||
        (in.routing != rgsml::dsp::EqRouting::LEFT &&
         in.routing != rgsml::dsp::EqRouting::RIGHT)) return std::nullopt;
    const auto sections = dehum_diag_detail::one_section(in.frequency_hz, in.q, in.depth_db);
    const auto spans = const_spans(in.pcm);
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const rgsml::dsp::DehumT1Geometry region{frames, 0, frames, 0, 0};
    const auto out = dspi::dehum_reference_crop(span_of(spans), static_cast<double>(in.fs),
        in.routing, sections, region, 0, frames, cancel);
    if (!out || out->size() != 2) return std::nullopt;
    const std::size_t preserved_channel = in.routing == rgsml::dsp::EqRouting::LEFT ? 1U : 0U;
    for (std::size_t i = 0; i < in.pcm[preserved_channel].size(); ++i)
        if (in.pcm[preserved_channel][i] != (*out)[preserved_channel][i]) return std::nullopt;
    return build_single_channel("DH-06", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("routing_code", static_cast<double>(static_cast<int>(in.routing)),
             ParameterUnit::count),
         param("channels", static_cast<double>(in.pcm.size()), ParameterUnit::count)},
        "Private explicit routing reference only - non-target channel bits preserved", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh07_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.fs == 0 || in.first >= in.end || in.end > in.pcm.front().size() ||
        !std::isfinite(in.frequency_hz) || in.frequency_hz <= 0.0 ||
        !std::isfinite(in.q) || in.q <= 0.0 || !std::isfinite(in.depth_db) ||
        in.region_begin < 0 || in.region_end <= in.region_begin ||
        in.region_end > static_cast<std::int64_t>(in.pcm.front().size()) ||
        in.left_ramp < 0 || in.right_ramp < 0) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const rgsml::dsp::DehumT1Geometry region{frames, in.region_begin, in.region_end,
        in.left_ramp, in.right_ramp};
    if (!rgsml::dsp::dehum_t1_geometry_valid(region)) return std::nullopt;
    const auto sections = dehum_diag_detail::one_section(in.frequency_hz, in.q, in.depth_db);
    const auto spans = const_spans(in.pcm);
    const auto out = dspi::dehum_reference_crop(span_of(spans), static_cast<double>(in.fs),
        rgsml::dsp::EqRouting::STEREO, sections, region, in.region_begin, in.region_end, cancel);
    if (!out || out->size() != in.pcm.size()) return std::nullopt;
    return build_single_channel("DH-07", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("region_begin", static_cast<double>(in.region_begin), ParameterUnit::frames),
         param("region_end", static_cast<double>(in.region_end), ParameterUnit::frames),
         param("ramp_frames", static_cast<double>(in.left_ramp + in.right_ramp),
             ParameterUnit::frames)},
        "Private T1 full-origin raised-cosine scope geometry only", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh08_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        !in.qo_transfer_premises_ok || !in.qo_score_premises_ok) return std::nullopt;
    const dspi::DehumQOTransferPremises tp{true, true, true, true, true};
    const auto epsilon = dspi::dehum_qo_reference_epsilon(in.qo_a, in.qo_b, in.qo_pivot,
        in.qo_target_norm_upper, in.qo_factor_sum_upper, tp);
    const dspi::DehumQOScorePremises sp{true, true, true, true, true};
    const auto lower = dspi::dehum_qo_reference_score_lower(in.shifted_norm_lower,
        in.delta_norm_lower, in.hum_norm_upper, in.radius_lower, in.epsilon_upper, sp);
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
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.fs == 0 || in.probes.size() < 3 || in.amplitudes.size() != in.probes.size() ||
        in.radii.size() != in.probes.size() || in.search_supports == 0 ||
        in.search_channels == 0 || in.set_cardinality == 0) return std::nullopt;
    std::vector<std::span<const double>> amps;
    std::vector<std::span<const double>> radii;
    amps.emplace_back(in.amplitudes.data(), in.probes.size());
    radii.emplace_back(in.radii.data(), in.probes.size());
    const std::array<dspi::DehumReferenceSeriesInput, 1> series{{
        {amps.front(), radii.front()}}};
    const auto search = dspi::dehum_reference_compose_he2(in.probes, series,
        in.search_supports, in.search_channels, in.fs, in.set_cardinality, in.budget, cancel);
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
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        !in.transfer_premises_ok) return std::nullopt;
    const dspi::DehumReferenceTransferPremises premises{true, true, true, true, true};
    const auto bound = dspi::dehum_reference_transfer_bound(in.transfer_k,
        in.transfer_rho, in.transfer_eta, premises);
    if (!bound || !bound->finite_upper) return std::nullopt;
    const auto exact = exact_ratio_units_to_double(bound->exact_units, false, 1, -2148);
    if (!exact) return std::nullopt;
    return build_single_channel("DH-10", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("transfer_energy", *exact, ParameterUnit::energy),
         param("transfer_upper", *bound->finite_upper, ParameterUnit::energy)},
        "TR1 conditional transferred disturbance bound only - schematic L2 ball", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh11_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.search_bands.empty() || in.disjoint_cardinality_cap == 0 ||
        in.disjoint_cell_cap == 0 || in.disjoint_set_cap == 0) return std::nullopt;
    const auto sets = dspi::dehum_reference_disjoint_sets(in.search_bands,
        in.disjoint_cardinality_cap, in.disjoint_cell_cap, in.disjoint_set_cap, cancel);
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
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.fs == 0 || !finite_planes(in.pcm) || in.pcm.size() != in.channel_count ||
        in.channel >= in.pcm.size() || in.bands.empty() || in.shape_options.empty() ||
        in.routes.empty() || in.scopes.empty() || in.section_cap == 0 ||
        in.band_cap == 0 || in.grid_cap == 0 || in.plan_cap == 0 || in.divisions == 0)
        return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const auto result = dspi::dehum_reference_materialize_independent(in.bands,
        in.fs, dehum_diag_detail::layout(in.channel_count), frames, in.divisions,
        in.shape_options, in.routes, in.scopes, in.section_cap, in.band_cap,
        in.grid_cap, in.plan_cap, cancel);
    if (!result || result->plans.empty()) return std::nullopt;
    // Report an actually materialized section centre/frequency from the first
    // plan rather than substituting the input band lower endpoint.
    const auto& first_plan = result->plans.front();
    if (first_plan.sections.empty()) return std::nullopt;
    const double centre = first_plan.sections.front().frequency_hz;
    return build_single_channel("DH-12", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("line_centre_hz", centre, ParameterUnit::hertz),
         param("plan_count", static_cast<double>(result->plans.size()), ParameterUnit::count)},
        "GH1 private independent line-centre grid only - no common fundamental", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh13_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.pcm.size() != in.after.size() || in.after.front().size() != in.pcm.front().size() ||
        in.first >= in.end || in.end > in.pcm.front().size() ||
        in.impact_scales.empty() || in.window_cap == 0 || in.sample_cap == 0 ||
        !std::isfinite(in.global_peak_limit) || in.global_peak_limit < 0.0)
        return std::nullopt;
    // Impact is evaluated on the explicit [first,end) support by passing
    // private local copies; no hidden default scale is introduced.
    Planes x, y;
    for (std::size_t c = 0; c < in.pcm.size(); ++c) {
        x.emplace_back(in.pcm[c].begin() + static_cast<std::ptrdiff_t>(in.first),
            in.pcm[c].begin() + static_cast<std::ptrdiff_t>(in.end));
        y.emplace_back(in.after[c].begin() + static_cast<std::ptrdiff_t>(in.first),
            in.after[c].begin() + static_cast<std::ptrdiff_t>(in.end));
    }
    const auto xs = const_spans(x);
    const auto ys = const_spans(y);
    const auto result = dspi::dehum_reference_impact(span_of(xs), span_of(ys),
        in.impact_scales, in.global_peak_limit, in.window_cap, in.sample_cap, cancel);
    if (!result || result->rows.empty()) return std::nullopt;
    const auto row_it = std::find_if(result->rows.begin(), result->rows.end(),
        [&](const auto& row) { return row.channel == in.channel; });
    if (row_it == result->rows.end()) return std::nullopt;
    const auto& row = *row_it;
    const auto length = row.window.end - row.window.begin;
    if (length == 0) return std::nullopt;
    const auto peak = exact_ratio_units_to_double(row.peak_units, false, 1, -1074);
    // square_sum_units is a SUM in units 2^-2148; divide by the actual window
    // length to report the documented mean-square.
    const auto mean_square = exact_ratio_units_to_double(row.square_sum_units, false,
        static_cast<std::uint64_t>(length), -2148);
    if (!peak || !mean_square) return std::nullopt;
    return build_single_channel("DH-13", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("window_peak", *peak, ParameterUnit::normalized_fs),
         param("window_mean_square", *mean_square, ParameterUnit::energy)},
        "AP1 private multiscale window impact diagnostic only - no production limit", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh14_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.weights.empty() || in.bank_section_cap == 0 || in.bank_routes == 0 ||
        in.bank_scopes == 0 || in.bank_plan_cap == 0) return std::nullopt;
    const auto count = dspi::dehum_reference_bank_count(in.weights, in.bank_section_cap,
        in.bank_routes, in.bank_scopes, in.bank_plan_cap);
    const auto ordinals = dspi::dehum_reference_bank_ordinals(in.weights,
        in.bank_section_cap, in.bank_routes, in.bank_scopes, in.bank_plan_cap, cancel);
    if (!count || !ordinals || ordinals->size() != *count) return std::nullopt;
    return build_single_channel("DH-14", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("bank_count", static_cast<double>(*count), ParameterUnit::count),
         param("ordinal_count", static_cast<double>(ordinals->size()), ParameterUnit::count)},
        "GH2 exact pre-count and canonical ordinals only - no truncation", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh15_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        !in.qo_search_premises_ok || in.search_count == 0 || in.evaluation_cap == 0 ||
        in.candidate_scores.size() != in.search_count) return std::nullopt;
    const dspi::DehumQOReferencePremises premises{true, true, true, true, true, true};
    const auto evaluate = [&in](std::size_t ordinal) -> std::optional<double> {
        if (ordinal >= in.candidate_scores.size()) return std::nullopt;
        const double score = in.candidate_scores[ordinal];
        return std::isfinite(score) ? std::optional<double>{score} : std::nullopt;
    };
    // No lower-bound callback is supplied in this isolated carrier: every
    // pivot is evaluated unless the explicit evaluation cap is reached.
    const auto lower = [](std::size_t, std::size_t) -> std::optional<dspi::DehumQOReferenceBound> {
        return std::nullopt;
    };
    const auto study = dspi::dehum_qo_reference_search(in.search_count,
        in.evaluation_cap, premises, evaluate, lower, cancel);
    if (!study || !study->winner || !study->winner_upper) return std::nullopt;
    return build_single_channel("DH-15", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("winner_upper", *study->winner_upper, ParameterUnit::dimensionless),
         param("pruned_count", static_cast<double>(study->pruned.size()), ParameterUnit::count)},
        "QO1/QO2 private common-Q branch-and-bound study only - no certified winner", in.stale);
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dh16_diagnostic(
    const DehumDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.fs == 0 || in.probes.size() < 3 || in.amplitudes.size() != in.probes.size() ||
        in.radii.size() != in.probes.size() || in.search_supports == 0 ||
        in.search_channels == 0 || in.set_cardinality == 0) return std::nullopt;
    std::vector<std::span<const double>> amps;
    std::vector<std::span<const double>> radii;
    amps.emplace_back(in.amplitudes.data(), in.probes.size());
    radii.emplace_back(in.radii.data(), in.probes.size());
    const std::array<dspi::DehumReferenceSeriesInput, 1> series{{
        {amps.front(), radii.front()}}};
    const auto search = dspi::dehum_reference_compose_he2(in.probes, series,
        in.search_supports, in.search_channels, in.fs, in.set_cardinality, in.budget, cancel);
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
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.fs == 0 || in.first >= in.end || in.end > in.pcm.front().size() ||
        !std::isfinite(in.frequency_hz) || in.frequency_hz <= 0.0 ||
        !std::isfinite(in.q) || in.q <= 0.0 || !std::isfinite(in.depth_db))
        return std::nullopt;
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
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.fs == 0 || in.first >= in.end || in.end > in.pcm.front().size() ||
        !std::isfinite(in.frequency_hz) || in.frequency_hz <= 0.0 ||
        !std::isfinite(in.q) || in.q <= 0.0 || !std::isfinite(in.depth_db) ||
        in.crop_begin < 0 || in.crop_end <= in.crop_begin ||
        in.crop_end > static_cast<std::int64_t>(in.pcm.front().size())) return std::nullopt;
    const auto sections = dehum_diag_detail::one_section(in.frequency_hz, in.q, in.depth_db);
    const auto full = dehum_diag_detail::run_crop(in, sections, cancel);
    if (!full) return std::nullopt;
    const auto spans = const_spans(in.pcm);
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const rgsml::dsp::DehumT1Geometry region{frames, 0, frames, 0, 0};
    const auto crop = dspi::dehum_reference_crop(span_of(spans), static_cast<double>(in.fs),
        rgsml::dsp::EqRouting::STEREO, sections, region, in.crop_begin, in.crop_end, cancel);
    if (!crop) return std::nullopt;
    bool exact = true;
    const auto crop_len = static_cast<std::size_t>(in.crop_end - in.crop_begin);
    for (std::size_t c = 0; c < full->size(); ++c) {
        if (crop_len > (*full)[c].size() ||
            (*crop)[c].size() != crop_len ||
            static_cast<std::size_t>(in.crop_begin) > (*full)[c].size() - crop_len) {
            exact = false; break;
        }
        for (std::size_t i = 0; i < crop_len; ++i)
            exact = exact && ((*crop)[c][i] ==
                (*full)[c][static_cast<std::size_t>(in.crop_begin) + i]);
    }
    if (!exact) return std::nullopt;
    return build_single_channel("DH-18", in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end,
        {param("crop_frames", static_cast<double>(crop_len), ParameterUnit::frames),
         param("full_origin_frames", static_cast<double>(frames), ParameterUnit::frames),
         param("exact_match", 1.0, ParameterUnit::flag)},
        "Private full-origin checkpoint compatibility simulation only", in.stale);
}

} // namespace rgsml::app::ah_insight::diagnostic
