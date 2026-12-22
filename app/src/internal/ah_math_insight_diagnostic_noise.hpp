#pragma once
// AH-03 Denoise/Dehiss diagnostic carriers (NO-01..NO-15).
// Isolated private reference primitives only; no profile extraction policy,
// production threshold, candidate publication or PCM mutation.
#include "ah_math_insight_diagnostic_common.hpp"
#include "dsp/src/internal/noise_reference_grid.hpp"
#include "dsp/src/internal/noise_reference_bank.hpp"
#include "dsp/src/internal/noise_reference_gain.hpp"
#include "dsp/src/internal/noise_reference_kernel.hpp"
#include "dsp/src/internal/noise_reference_transfer.hpp"
#include "dsp/src/internal/noise_reference_selection.hpp"
#include "dsp/src/internal/noise_reference_selector.hpp"
#include "dsp/src/internal/noise_reference_impact.hpp"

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
    std::size_t channel_count{1};
    std::size_t channel{0};
    Id first{};
    Id end{};
    Planes pcm;
    Planes after;
    double fs{48000.0};
    std::int64_t window{64};
    std::vector<std::int64_t> profile_starts{0};
    std::vector<double> profile;
    double energy{1.0};
    double profile_value{0.5};
    double minimum_gain{0.1};
    double frequency_weight{1.0};
    double bin_hz{1000.0};
    double band_low{500.0};
    double band_high{4000.0};
    double norm_lower{0.5};
    double norm_upper{1.5};
    double contamination{0.05};
    double gain_lower{0.5};
    double gain_upper{1.5};
    double residual{0.05};
    double alpha{0.5};
    double floor{0.5};
    double block_radius{0.1};
    unsigned k{8};
    bool stale{};
};

namespace noise_diag_detail {
[[nodiscard]] inline std::optional<dspi::NoiseBankResult> bank(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel) {
    if (!finite_planes(in.pcm) || in.window < 4 || in.window % 4 != 0) return std::nullopt;
    const std::array<dspi::NoiseBankSupport, 1> supports{{
        dspi::NoiseBankSupport{0, static_cast<std::int64_t>(in.pcm.front().size())}}};
    const std::array<std::size_t, 1> lengths{1};
    const dspi::NoiseBankBudget caps{1024, 100000, 100000};
    const auto x = const_spans(in.pcm);
    return dspi::noise_nb1_reference(span_of(x), in.fs, in.window, supports, lengths,
        caps, in.window, 100000, cancel);
}
[[nodiscard]] inline std::optional<std::vector<double>> profile(const NoiseDiagnosticInput& in,
    const std::atomic<bool>* cancel) {
    if (!in.profile.empty()) return in.profile;
    if (!finite_planes(in.pcm)) return std::nullopt;
    const auto x = const_spans(in.pcm);
    return dspi::noise_reference_profile(span_of(x), in.fs, in.window,
        0, static_cast<std::int64_t>(in.pcm.front().size()), in.profile_starts,
        in.window, cancel);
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
    if (!finite_planes(in.pcm)) return std::nullopt;
    const auto grid = dspi::NoiseReferenceGrid::create(
        static_cast<std::int64_t>(in.pcm.front().size()), in.window);
    if (!grid) return std::nullopt;
    const auto p = noise_diag_detail::profile(in, cancel);
    if (!p) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-01",
        {param("window_frames", static_cast<double>(in.window), ParameterUnit::frames),
         param("hop_frames", static_cast<double>(grid->hop()), ParameterUnit::frames)},
        "NK1 canonical periodic Hann grid/reference only - no detector or repair");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no02_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm)) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const std::array<dspi::NoiseBankSupport, 1> supports{{dspi::NoiseBankSupport{0, frames}}};
    const std::array<std::size_t, 1> lengths{1};
    const dspi::NoiseBankBudget caps{1024, 100000, 100000};
    const auto plan = dspi::noise_nb1_plan(frames, in.window, supports, lengths, caps, cancel);
    if (!plan) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-02",
        {param("planned_profiles", static_cast<double>(plan->counts.profiles), ParameterUnit::count),
         param("planned_bins", static_cast<double>(plan->counts.bins), ParameterUnit::count)},
        "NK2/NB1 explicit finite reference-frame run plan only - no silence extraction");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no03_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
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
    if (!finite_planes(in.pcm)) return std::nullopt;
    const auto p = noise_diag_detail::profile(in, cancel);
    if (!p) return std::nullopt;
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const auto x = const_spans(in.pcm);
    const auto out = dspi::noise_reference_crop(span_of(x), in.fs, in.window, *p,
        in.minimum_gain, std::nullopt, 0, frames, in.window, cancel);
    if (!out) return std::nullopt;
    std::size_t changed = 0;
    for (std::size_t c = 0; c < in.pcm.size(); ++c)
        for (std::size_t i = 0; i < in.pcm[c].size(); ++i)
            if (std::bit_cast<std::uint64_t>(in.pcm[c][i]) !=
                std::bit_cast<std::uint64_t>((*out)[c][i])) ++changed;
    return noise_diag_detail::build_noise(in, "NO-06",
        {param("crop_samples", static_cast<double>(frames), ParameterUnit::frames),
         param("changed_samples", static_cast<double>(changed), ParameterUnit::count)},
        "NK1 canonical WOLA delta synthesis on private copy only - neutral preserves bits");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no07_diagnostic(
    const NoiseDiagnosticInput& in) {
    const dspi::NoiseNormPremise premise{in.norm_lower, in.norm_upper, in.contamination};
    const auto interval = dspi::noise_nb2_energy_reference(premise, true);
    if (!interval) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-07",
        {param("energy_lower", units32_to_double(interval->lower, false, -2148), ParameterUnit::energy),
         param("energy_upper", units32_to_double(interval->upper, false, -2148), ParameterUnit::energy)},
        "NB2 conditional noise-energy interval only - not measured separation");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no08_diagnostic(
    const NoiseDiagnosticInput& in) {
    const dspi::NoiseNormPremise reference{in.norm_lower, in.norm_upper, in.contamination};
    const dspi::NoiseTransferPremise transfer{in.gain_lower, in.gain_upper, in.residual};
    const auto interval = dspi::noise_nt1_reference(reference, transfer, true, true);
    if (!interval) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-08",
        {param("transfer_lower", units32_to_double(interval->lower, false, -4296), ParameterUnit::energy),
         param("transfer_upper", units32_to_double(interval->upper, false, -4296), ParameterUnit::energy)},
        "NT1 conditional pooled target power interval only - not temporal proof");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no09_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto result = noise_diag_detail::bank(in, cancel);
    if (!result) return std::nullopt;
    const std::array<double, 1> alphas{in.alpha};
    const std::array<double, 1> floors{in.floor};
    const dspi::NoiseCandidateCaps caps{1024, 100000, 100000};
    const auto plan = dspi::noise_nt2_plan(*result, dspi::NoiseCandidateMode::denoise,
        alphas, floors, {}, caps, cancel);
    if (!plan) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-09",
        {param("candidate_count", static_cast<double>(plan->coordinates.size()), ParameterUnit::count),
         param("alpha", in.alpha, ParameterUnit::dimensionless)},
        "NT2 private bounded denoise/dehiss candidate grid only - immutable tap, no smoothing");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no10_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        in.pcm.size() != in.after.size() ||
        in.pcm.front().size() != in.after.front().size()) return std::nullopt;
    const auto frames = static_cast<std::size_t>(in.pcm.front().size());
    std::vector<std::vector<double>> centers(in.pcm.size(), std::vector<double>(frames, 0.0));
    std::vector<dspi::NoiseTemporalBlock> blocks;
    blocks.reserve(in.pcm.size());
    for (std::size_t c = 0; c < in.pcm.size(); ++c)
        blocks.push_back({c, 0, frames, std::span<const double>(centers[c]), in.block_radius, true});
    const auto x = const_spans(in.pcm);
    const auto y = const_spans(in.after);
    const auto score = dspi::noise_ns1_reference(span_of(x), span_of(y),
        blocks, in.k, true, 8, 100000, cancel);
    if (!score) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-10",
        {param("score_lower", units32_to_double(score->global.lower.magnitude,
             score->global.lower.negative, -2148), ParameterUnit::energy),
         param("score_upper", units32_to_double(score->global.upper.magnitude,
             score->global.upper.negative, -2148), ParameterUnit::energy)},
        "NS1 private conditional temporal block score only - not spectral-to-phase inference");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no11_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    const auto scoreSnapshot = make_no10_diagnostic(in, cancel);
    if (!scoreSnapshot) return std::nullopt;
    const auto frames = static_cast<std::size_t>(in.pcm.front().size());
    std::vector<std::vector<double>> centers(in.pcm.size(), std::vector<double>(frames, 0.0));
    std::vector<dspi::NoiseTemporalBlock> blocks;
    for (std::size_t c = 0; c < in.pcm.size(); ++c)
        blocks.push_back({c, 0, frames, std::span<const double>(centers[c]), in.block_radius, true});
    const auto x = const_spans(in.pcm);
    const auto y = const_spans(in.after);
    const auto score = dspi::noise_ns1_reference(span_of(x), span_of(y),
        blocks, in.k, true, 8, 100000, cancel);
    if (!score) return std::nullopt;
    const dspi::NoiseSelectionReceipt receipt{0, true, true, score->no_op,
        dspi::NoiseSelectionGate::pass, dspi::NoiseSelectionGate::pass,
        dspi::NoiseSelectionGate::pass, score->global};
    const std::array<dspi::NoiseSelectionReceipt, 1> receipts{receipt};
    const dspi::NoiseSelectionPremises premises{true, true, true, true};
    const auto selection = dspi::noise_ns2_reference(1, receipts, premises, 4, cancel);
    return noise_diag_detail::build_noise(in, "NO-11",
        {param("selection_status", static_cast<double>(static_cast<int>(selection.status)),
             ParameterUnit::count),
         param("receipt_count", 1.0, ParameterUnit::count)},
        "NS2 private finite conditional selection only - no pointwise confidence claim");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no12_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) ||
        in.pcm.size() != in.after.size()) return std::nullopt;
    const auto frames = static_cast<std::size_t>(in.pcm.front().size());
    const std::array<dspi::NoiseImpactScale, 1> scales{{
        {frames, frames, 4.0, 4.0, 4.0, std::nullopt, std::nullopt}}};
    const auto x = const_spans(in.pcm);
    const auto y = const_spans(in.after);
    const auto result = dspi::noise_nr1_reference(span_of(x), span_of(y),
        scales, 4.0, 8, cancel);
    if (!result) return std::nullopt;
    return noise_diag_detail::build_noise(in, "NO-12",
        {param("global_peak", units32_to_double(result->global_peak, false, -1074),
             ParameterUnit::normalized_fs),
         param("window_count", static_cast<double>(result->windows.size()), ParameterUnit::count)},
        "NR1 private multiscale per-channel delta impact only - no production threshold");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no13_diagnostic(
    const NoiseDiagnosticInput& in, const std::atomic<bool>* cancel = nullptr) {
    if (!finite_planes(in.pcm) || !finite_planes(in.after) || in.pcm.size() != 2 ||
        in.after.size() != 2) return std::nullopt;
    const auto frames = static_cast<std::size_t>(in.pcm.front().size());
    const std::array<dspi::NoiseImpactScale, 1> scales{{
        {frames, frames, 4.0, 4.0, 4.0, std::optional<double>{4.0}, std::optional<double>{4.0}}}};
    const auto x = const_spans(in.pcm);
    const auto y = const_spans(in.after);
    const auto result = dspi::noise_nr1_reference(span_of(x), span_of(y),
        scales, 4.0, 8, cancel);
    if (!result || result->windows.empty() || !result->windows.front().stereo)
        return std::nullopt;
    const auto& st = *result->windows.front().stereo;
    return noise_diag_detail::build_noise(in, "NO-13",
        {param("mid_energy", units32_to_double(st.mid_sum, false, -2148) / 4.0,
             ParameterUnit::energy),
         param("side_energy", units32_to_double(st.side_sum, false, -2148) / 4.0,
             ParameterUnit::energy)},
        "NR1 private M/S edit energy proxy only - not musical noise or stereo width");
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_no14_diagnostic(
    const NoiseDiagnosticInput& in) {
    const auto grid = dspi::NoiseReferenceGrid::create(
        in.pcm.empty() ? 1024 : static_cast<std::int64_t>(in.pcm.front().size()), in.window);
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
    if (!finite_planes(in.pcm)) return std::nullopt;
    const auto bins = static_cast<std::size_t>(in.window / 2) + 1;
    const std::vector<double> zero_profile(bins, 0.0);
    const auto frames = static_cast<std::int64_t>(in.pcm.front().size());
    const auto x = const_spans(in.pcm);
    const auto out = dspi::noise_reference_crop(span_of(x), in.fs, in.window,
        zero_profile, 1.0, std::nullopt, 0, frames, in.window, cancel);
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
