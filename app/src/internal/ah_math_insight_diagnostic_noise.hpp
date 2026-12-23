#pragma once
// AH-03 Denoise/Dehiss diagnostic carriers (NO-01..NO-15).
// Isolated private reference primitives only; no profile extraction policy,
// production threshold, candidate publication or PCM mutation.
#include "ah_math_insight_diagnostic_common.hpp"
#include "../../../dsp/src/internal/noise_reference_grid.hpp"
#include "../../../dsp/src/internal/noise_reference_bank.hpp"
#include "../../../dsp/src/internal/noise_reference_gain.hpp"
#include "../../../dsp/src/internal/noise_reference_kernel.hpp"
#include "../../../dsp/src/internal/noise_reference_transfer.hpp"
#include "../../../dsp/src/internal/noise_reference_selection.hpp"
#include "../../../dsp/src/internal/noise_reference_selector.hpp"
#include "../../../dsp/src/internal/noise_reference_impact.hpp"

#include <bit>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace rgsml::app::ah_insight::diagnostic {
namespace dspi = rgsml::dsp::internal;

struct NoiseDiagnosticInput final {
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
    std::int64_t window{};
    std::int64_t window_cap{};
    std::size_t tap_sample_cap{};
    std::vector<std::pair<std::int64_t, std::int64_t>> bank_supports;
    std::vector<std::size_t> bank_lengths;
    dspi::NoiseBankBudget bank_caps{};
    std::vector<std::int64_t> profile_starts;
    std::vector<double> profile;
    double energy{};
    double profile_value{};
    double minimum_gain{};
    double frequency_weight{};
    double bin_hz{};
    double band_low{};
    double band_high{};
    double norm_lower{};
    double norm_upper{};
    double contamination{};
    double gain_lower{};
    double gain_upper{};
    double residual{};
    double alpha{};
    double floor{};
    bool norm_premise_justified{};
    bool transfer_premise_justified{};
    // NO-09 explicit candidate caps and dehiss band (empty = denoise mode).
    dspi::NoiseCandidateCaps candidate_caps{};
    std::vector<dspi::NoiseReferenceBand> candidate_bands;
    // NO-10/NO-11 explicit temporal blocks (centers/radii supplied by caller).
    std::vector<std::vector<double>> block_centers;
    std::vector<double> block_radii;
    bool block_centers_justified{};
    unsigned k{};
    // NO-11 explicit receipt gates and selection premises (no true defaults).
    std::array<dspi::NoiseSelectionGate, 3> selection_gates{
        dspi::NoiseSelectionGate::unknown, dspi::NoiseSelectionGate::unknown,
        dspi::NoiseSelectionGate::unknown};
    bool receipt_complete{};
    bool receipt_current{};
    bool selection_complete{};
    bool selection_current{};
    bool selection_policy{};
    bool selection_bound{};
    // NO-12/NO-13 explicit impact scales/limits/caps.
    std::vector<dspi::NoiseImpactScale> impact_scales;
    double impact_global_limit{};
    std::size_t impact_window_cap{};
    bool stale{};
};

namespace noise_diag_detail {
[[nodiscard]] inline std::optional<dspi::NoiseBankResult> bank(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.window < 4 || in.window % 4 != 0 || in.window_cap <= 0 ||
        in.tap_sample_cap == 0 || in.bank_supports.empty() || in.bank_lengths.empty() ||
        in.bank_caps.profiles == 0 || in.bank_caps.contributions == 0 ||
        in.bank_caps.bins == 0) return std::nullopt;
    std::vector<dspi::NoiseBankSupport> supports;
    supports.reserve(in.bank_supports.size());
    for (const auto& s : in.bank_supports)
        supports.push_back({s.first, s.second});
    const auto x = const_spans(in.pcm);
    return dspi::noise_nb1_reference(span_of(x), in.fs, in.window, supports,
        in.bank_lengths, in.bank_caps, in.window_cap, in.tap_sample_cap, cancel);
}
[[nodiscard]] inline std::optional<std::vector<double>> profile(const NoiseDiagnosticInput& in,
    const std::atomic<bool>* cancel) {
    if (!in.profile.empty()) return in.profile;
    if (!finite_planes(in.pcm) || in.window_cap <= 0) return std::nullopt;
    const auto x = const_spans(in.pcm);
    return dspi::noise_reference_profile(span_of(x), in.fs, in.window,
        0, static_cast<std::int64_t>(in.pcm.front().size()), in.profile_starts,
        in.window_cap, cancel);
}
[[nodiscard]] inline std::optional<InsightSnapshot> build_noise(
    const NoiseDiagnosticInput& in, std::string schema, std::vector<InsightParameter> params,
    std::string status) {
    return build_single_channel(std::move(schema), in.owner, in.instance, in.revision,
        in.channel_count, in.channel, in.first, in.end, std::move(params), std::move(status), in.stale);
}
} // namespace noise_diag_detail

[[nodiscard]] inline std::optional<InsightSnapshot> make_no01_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.window < 4 || in.window % 4 != 0 || in.fs == 0.0 || in.window_cap <= 0)
        return std::nullopt;
    const auto grid = dspi::NoiseReferenceGrid::create(
        static_cast<std::int64_t>(in.pcm.front().size()), in.window);
    if (!grid) return std::nullopt;
    const auto p = noise_diag_detail::profile(in, cancel);
    if (!p || p->size() != static_cast<std::size_t>(in.window / 2) + 1) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-01",
        {param("window_frames", static_cast<double>(in.window), ParameterUnit::frames),
         param("hop_frames", static_cast<double>(grid->hop()), ParameterUnit::frames)},
        "NK1 canonical periodic Hann grid/reference only - no detector or repair");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no02_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.window < 4 || in.window % 4 != 0 || in.fs == 0.0 || in.bank_supports.empty() ||
        in.bank_lengths.empty() || in.bank_caps.profiles == 0 ||
        in.bank_caps.contributions == 0 || in.bank_caps.bins == 0) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    std::vector<dspi::NoiseBankSupport> supports;
    supports.reserve(in.bank_supports.size());
    for (const auto& s : in.bank_supports) {
        if (s.first < 0 || s.second <= s.first || s.second > frames) return std::nullopt;
        supports.push_back({s.first, s.second});
    }
    const auto plan = dspi::noise_nb1_plan(frames, in.window, supports,
        in.bank_lengths, in.bank_caps, cancel);
    if (!plan) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-02",
        {param("planned_profiles", static_cast<double>(plan->counts.profiles), ParameterUnit::count),
         param("planned_bins", static_cast<double>(plan->counts.bins), ParameterUnit::count)},
        "NK2/NB1 explicit finite reference-frame run plan only - no silence extraction");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no03_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.window < 4 || in.window % 4 != 0 || in.fs == 0.0) return std::nullopt;
    const auto result = noise_diag_detail::bank(in, cancel);
    if (!result || result->profiles.empty()) return std::nullopt;
    double sum = 0.0;
    for (double v : result->profiles.front()) sum += v;
    return noise_diag_detail::build_noise(in, "NO-03",
        {param("profile_bins", static_cast<double>(result->profiles.front().size()), ParameterUnit::count),
         param("profile_sum", sum, ParameterUnit::dimensionless)},
        "NK2/NB1 channel-pooled mean squared FFT profile only - not PSD or pure noise");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no04_diagnostic(
    const NoiseDiagnosticInput& in) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count)
        return std::nullopt;
    const auto gain = dspi::noise_reference_gain(in.energy, in.profile_value,
        in.minimum_gain, in.frequency_weight);
    if (!gain) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-04",
        {param("amplitude_gain", *gain, ParameterUnit::dimensionless),
         param("bin_energy", in.energy, ParameterUnit::dimensionless)},
        "NK1 shared real amplitude gain only - E=0 unity, no square-root or MMSE guarantee");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no05_diagnostic(
    const NoiseDiagnosticInput& in) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        in.fs <= 0.0 || !std::isfinite(in.bin_hz) || !std::isfinite(in.band_low) ||
        !std::isfinite(in.band_high) || in.band_low >= in.band_high) return std::nullopt;
    const auto weight = dspi::dehiss_reference_weight(in.bin_hz, in.fs,
        in.band_low, in.band_high);
    if (!weight) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-05",
        {param("cosine_weight", *weight, ParameterUnit::dimensionless),
         param("bin_hz", in.bin_hz, ParameterUnit::hertz)},
        "NK1/W[k] cosine frequency selectivity only - no post-WOLA band guarantee");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no06_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.window < 4 || in.window % 4 != 0 || in.fs == 0.0 || in.first >= in.end ||
        in.end > in.pcm.front().size() || in.window_cap <= 0) return std::nullopt;
    const auto p = noise_diag_detail::profile(in, cancel);
    if (!p) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const auto spans = const_spans(in.pcm);
    const auto out = dspi::noise_reference_crop(span_of(spans), in.fs, in.window, *p,
        in.minimum_gain, std::nullopt, static_cast<std::int64_t>(in.first),
        static_cast<std::int64_t>(in.end), in.window_cap, cancel);
    if (!out || out->size() != in.pcm.size()) return std::nullopt;
    std::size_t changed = 0;
    for (std::size_t c = 0; c < in.pcm.size(); ++c) {
        if ((*out)[c].size() != static_cast<std::size_t>(in.end - in.first)) return std::nullopt;
        for (std::size_t i = 0; i < (*out)[c].size(); ++i)
            if (std::bit_cast<std::uint64_t>((*out)[c][i]) !=
                std::bit_cast<std::uint64_t>(in.pcm[c][in.first + i])) ++changed;
    }
    (void)frames;
    return noise_diag_detail::build_noise(in, "NO-06",
        {param("crop_samples", static_cast<double>(in.end - in.first), ParameterUnit::frames),
         param("changed_samples", static_cast<double>(changed), ParameterUnit::count)},
        "NK1 canonical WOLA delta synthesis on private copy only - neutral preserves bits");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no07_diagnostic(
    const NoiseDiagnosticInput& in) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        !in.norm_premise_justified) return std::nullopt;
    const dspi::NoiseNormPremise premise{in.norm_lower, in.norm_upper, in.contamination};
    const auto interval = dspi::noise_nb2_energy_reference(premise, true);
    if (!interval) return std::nullopt;
    const auto lower = exact_ratio_units_to_double(interval->lower, false, 1, -2148);
    const auto upper = exact_ratio_units_to_double(interval->upper, false, 1, -2148);
    if (!lower || !upper) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-07",
        {param("energy_lower", *lower, ParameterUnit::energy),
         param("energy_upper", *upper, ParameterUnit::energy)},
        "NB2 conditional noise-energy interval only - not measured separation");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no08_diagnostic(
    const NoiseDiagnosticInput& in) {
    if ((in.channel_count != 1 && in.channel_count != 2) || in.channel >= in.channel_count ||
        !in.norm_premise_justified || !in.transfer_premise_justified) return std::nullopt;
    const dspi::NoiseNormPremise reference{in.norm_lower, in.norm_upper, in.contamination};
    const dspi::NoiseTransferPremise transfer{in.gain_lower, in.gain_upper, in.residual};
    const auto interval = dspi::noise_nt1_reference(reference, transfer, true, true);
    if (!interval) return std::nullopt;
    const auto lower = exact_ratio_units_to_double(interval->lower, false, 1, -4296);
    const auto upper = exact_ratio_units_to_double(interval->upper, false, 1, -4296);
    if (!lower || !upper) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-08",
        {param("transfer_lower", *lower, ParameterUnit::energy),
         param("transfer_upper", *upper, ParameterUnit::energy)},
        "NT1 conditional pooled target power interval only - not temporal proof");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no09_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.window < 4 || in.window % 4 != 0 || in.fs == 0.0 ||
        in.candidate_caps.candidates == 0 || in.candidate_caps.bins == 0 ||
        in.candidate_caps.output_samples == 0 || !std::isfinite(in.alpha) ||
        !std::isfinite(in.floor)) return std::nullopt;
    const auto result = noise_diag_detail::bank(in, cancel);
    if (!result) return std::nullopt;
    const std::array<double, 1> alphas{in.alpha};
    const std::array<double, 1> floors{in.floor};
    const auto plan = dspi::noise_nt2_plan(*result,
        in.candidate_bands.empty() ? dspi::NoiseCandidateMode::denoise
                                   : dspi::NoiseCandidateMode::dehiss,
        alphas, floors, in.candidate_bands, in.candidate_caps, cancel);
    if (!plan) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-09",
        {param("candidate_count", static_cast<double>(plan->coordinates.size()), ParameterUnit::count),
         param("alpha", in.alpha, ParameterUnit::dimensionless)},
        "NT2 private bounded denoise/dehiss candidate grid only - immutable tap, no smoothing");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no10_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.pcm.size() != in.after.size() ||
        in.pcm.front().size() != in.after.front().size() ||
        !in.block_centers_justified || in.block_centers.size() != in.pcm.size() ||
        in.block_radii.size() != in.pcm.size() || in.k == 0) return std::nullopt;
    const auto frames = static_cast<std::size_t>(in.pcm.front().size());
    if (in.first >= in.end || in.end > frames) return std::nullopt;
    std::vector<dspi::NoiseTemporalBlock> blocks;
    blocks.reserve(in.pcm.size());
    for (std::size_t c = 0; c < in.pcm.size(); ++c) {
        if (in.block_centers[c].size() != frames) return std::nullopt;
        blocks.push_back({c, 0, frames, std::span<const double>(in.block_centers[c]),
            in.block_radii[c], true});
    }
    const auto x = const_spans(in.pcm);
    const auto y = const_spans(in.after);
    const auto score = dspi::noise_ns1_reference(span_of(x), span_of(y),
        blocks, in.k, true, 8, 100000, cancel);
    if (!score) return std::nullopt;
    const auto lower = exact_ratio_units_to_double(score->global.lower.magnitude,
        score->global.lower.negative, 1, -2148);
    const auto upper = exact_ratio_units_to_double(score->global.upper.magnitude,
        score->global.upper.negative, 1, -2148);
    if (!lower || !upper) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-10",
        {param("score_lower", *lower, ParameterUnit::energy),
         param("score_upper", *upper, ParameterUnit::energy)},
        "NS1 private conditional temporal block score only - not spectral-to-phase inference");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no11_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.pcm.size() != in.after.size() ||
        in.pcm.front().size() != in.after.front().size() ||
        !in.block_centers_justified || in.block_centers.size() != in.pcm.size() ||
        in.block_radii.size() != in.pcm.size() || in.k == 0) return std::nullopt;
    const auto frames = static_cast<std::size_t>(in.pcm.front().size());
    if (in.first >= in.end || in.end > frames) return std::nullopt;
    std::vector<dspi::NoiseTemporalBlock> blocks;
    for (std::size_t c = 0; c < in.pcm.size(); ++c) {
        if (in.block_centers[c].size() != frames) return std::nullopt;
        blocks.push_back({c, 0, frames, std::span<const double>(in.block_centers[c]),
            in.block_radii[c], true});
    }
    const auto x = const_spans(in.pcm);
    const auto y = const_spans(in.after);
    const auto score = dspi::noise_ns1_reference(span_of(x), span_of(y),
        blocks, in.k, true, 8, 100000, cancel);
    if (!score) return std::nullopt;
    const dspi::NoiseSelectionReceipt receipt{0, in.receipt_complete, in.receipt_current,
        score->no_op, in.selection_gates[0], in.selection_gates[1], in.selection_gates[2],
        score->global};
    const std::array<dspi::NoiseSelectionReceipt, 1> receipts{receipt};
    const dspi::NoiseSelectionPremises premises{in.selection_complete, in.selection_current,
        in.selection_policy, in.selection_bound};
    const auto selection = dspi::noise_ns2_reference(1, receipts, premises, 4, cancel);
    if (selection.status == dspi::NoiseSelectionStatus::invalid) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-11",
        {param("selection_status", static_cast<double>(static_cast<int>(selection.status)),
             ParameterUnit::count),
         param("receipt_count", 1.0, ParameterUnit::count)},
        "NS2 private finite conditional selection only - no pointwise confidence claim");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no12_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.pcm.size() != in.after.size() || in.after.front().size() != in.pcm.front().size() ||
        in.first >= in.end || in.end > in.pcm.front().size() ||
        in.impact_scales.empty() || in.impact_window_cap == 0 ||
        !std::isfinite(in.impact_global_limit) || in.impact_global_limit < 0.0)
        return std::nullopt;
    Planes x, y;
    for (std::size_t c = 0; c < in.pcm.size(); ++c) {
        x.emplace_back(in.pcm[c].begin() + static_cast<std::ptrdiff_t>(in.first),
            in.pcm[c].begin() + static_cast<std::ptrdiff_t>(in.end));
        y.emplace_back(in.after[c].begin() + static_cast<std::ptrdiff_t>(in.first),
            in.after[c].begin() + static_cast<std::ptrdiff_t>(in.end));
    }
    const auto xs = const_spans(x);
    const auto ys = const_spans(y);
    const auto result = dspi::noise_nr1_reference(span_of(xs), span_of(ys),
        in.impact_scales, in.impact_global_limit, in.impact_window_cap, cancel);
    if (!result) return std::nullopt;
    const auto global_peak = exact_ratio_units_to_double(result->global_peak, false, 1, -1074);
    if (!global_peak) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-12",
        {param("global_peak", *global_peak, ParameterUnit::normalized_fs),
         param("window_count", static_cast<double>(result->windows.size()), ParameterUnit::count)},
        "NR1 private multiscale per-channel delta impact only - no production threshold");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no13_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.channel_count != 2 || in.pcm.size() != 2 || in.after.size() != 2 ||
        in.after.front().size() != in.pcm.front().size() ||
        in.first >= in.end || in.end > in.pcm.front().size() ||
        in.impact_scales.empty() || in.impact_window_cap == 0 ||
        !std::isfinite(in.impact_global_limit) || in.impact_global_limit < 0.0)
        return std::nullopt;
    Planes x, y;
    for (std::size_t c = 0; c < 2; ++c) {
        x.emplace_back(in.pcm[c].begin() + static_cast<std::ptrdiff_t>(in.first),
            in.pcm[c].begin() + static_cast<std::ptrdiff_t>(in.end));
        y.emplace_back(in.after[c].begin() + static_cast<std::ptrdiff_t>(in.first),
            in.after[c].begin() + static_cast<std::ptrdiff_t>(in.end));
    }
    const auto xs = const_spans(x);
    const auto ys = const_spans(y);
    const auto result = dspi::noise_nr1_reference(span_of(xs), span_of(ys),
        in.impact_scales, in.impact_global_limit, in.impact_window_cap, cancel);
    if (!result || result->windows.empty() || !result->windows.front().stereo)
        return std::nullopt;
    const auto& st = *result->windows.front().stereo;
    // Exact M/S normalization: mid=(L+R)/2, side=(L-R)/2 -> /4 on squared sum.
    const auto mid = exact_ratio_units_to_double(st.mid_sum, false, 4, -2148);
    const auto side = exact_ratio_units_to_double(st.side_sum, false, 4, -2148);
    if (!mid || !side) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-13",
        {param("mid_energy", *mid, ParameterUnit::energy),
         param("side_energy", *side, ParameterUnit::energy)},
        "NR1 private M/S edit energy proxy only - not musical noise or stereo width");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no14_diagnostic(
    const NoiseDiagnosticInput& in) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.window < 4 || in.window % 4 != 0) return std::nullopt;
    const auto grid = dspi::NoiseReferenceGrid::create(
        static_cast<std::int64_t>(in.pcm.front().size()), in.window);
    if (!grid) return std::nullopt;
    const auto first = grid->frame(-3);
    if (!first) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-14",
        {param("canonical_hop", static_cast<double>(grid->hop()), ParameterUnit::frames),
         param("last_grid_index", static_cast<double>(grid->last_index()), ParameterUnit::count)},
        "NK1 canonical jH grid starts from j=-3, physical edge zero extension only");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no15_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !valid_channel_planes(in.channel_count, in.channel, in.pcm) ||
        in.window < 4 || in.window % 4 != 0 || in.fs == 0.0 || in.window_cap <= 0)
        return std::nullopt;
    const auto bins = static_cast<std::size_t>(in.window / 2) + 1;
    const std::vector<double> zero_profile(bins, 0.0);
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const auto x = const_spans(in.pcm);
    const auto out = dspi::noise_reference_crop(span_of(x), in.fs, in.window,
        zero_profile, 1.0, std::nullopt, 0, frames, in.window_cap, cancel);
    if (!out || out->size() != in.pcm.size()) return std::nullopt;
    bool identity = true;
    for (std::size_t c = 0; c < in.pcm.size(); ++c) {
        if ((*out)[c].size() != in.pcm[c].size()) { identity = false; break; }
        for (std::size_t i = 0; i < in.pcm[c].size(); ++i)
            identity = identity && (std::bit_cast<std::uint64_t>((*out)[c][i]) ==
                std::bit_cast<std::uint64_t>(in.pcm[c][i]));
    }
    if (!identity) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-15",
        {param("neutral_identity", 1.0, ParameterUnit::flag),
         param("neutral_samples", static_cast<double>(frames), ParameterUnit::frames)},
        "NK1 neutral/copy branch only - bitwise identity, signed zero preserved, no normalization");
}

} // namespace rgsml::app::ah_insight::diagnostic
