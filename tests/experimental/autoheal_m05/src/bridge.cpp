#include "bridge.hpp"

#include <rgsml/analysis/dehum_h1.hpp>
#include <rgsml/analysis/true_peak_measurement.hpp>
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/audio_format.hpp>
#include <rgsml/core/frame_time.hpp>
#include <rgsml/core/sha256.hpp>
#include <rgsml/dsp/dc_correction.hpp>
#include <rgsml/dsp/dc_observation.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>

#include "rp_raw_shape_observation.hpp"
#include "dsp/src/internal/dehum_reference_kernel.hpp"
#include "dsp/src/internal/noise_reference_kernel.hpp"
#include "dsp/src/internal/impulse_reference_kernel.hpp"
#include "dsp/src/internal/declip_private_hermite_candidate.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace autoheal_m05 {
namespace {

namespace au = rgsml::audio;
namespace core = rgsml::core;
namespace dsp = rgsml::dsp;
namespace dspi = rgsml::dsp::internal;
namespace an = rgsml::analysis;

bool supported_rate(double fs) noexcept {
    return fs == 44100.0 || fs == 48000.0 || fs == 88200.0 || fs == 96000.0 ||
        fs == 176400.0 || fs == 192000.0;
}

bool finite_all(const Pcm& pcm) noexcept {
    if (pcm.ch.empty()) return false;
    const auto n = pcm.ch.front().size();
    if (n == 0) return false;
    for (const auto& plane : pcm.ch) {
        if (plane.size() != n) return false;
        for (double v : plane) if (!std::isfinite(v)) return false;
    }
    return true;
}

auto make_buffer(const Pcm& pcm) -> core::Result<au::AudioBuffer> {
    using R = core::Result<au::AudioBuffer>;
    if (!supported_rate(pcm.fs) || (pcm.ch.size() != 1 && pcm.ch.size() != 2) ||
        pcm.ch.front().empty())
        return R::failure(core::Error{core::ErrorCode::InvalidArgument, "M05 unsupported PCM format"});
    const auto rate = core::SampleRate::create(static_cast<std::int64_t>(pcm.fs));
    if (!rate) return R::failure(*rate.error());
    const auto fmt = au::AudioFormat::create(*rate.value(),
        pcm.ch.size() == 1 ? au::ChannelLayout::MONO_C : au::ChannelLayout::STEREO_LR);
    if (!fmt) return R::failure(*fmt.error());
    const auto frames = core::FrameCount::create(static_cast<std::int64_t>(pcm.frames()));
    if (!frames) return R::failure(*frames.error());
    auto buffer = au::AudioBuffer::create(*fmt.value(), au::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0}, *frames.value());
    if (!buffer) return R::failure(*buffer.error());
    auto view = buffer.value()->mutable_view();
    for (std::size_t c = 0; c < pcm.ch.size(); ++c) {
        auto dst = view.channel(c);
        if (!dst) return R::failure(*dst.error());
        auto span = *dst.value();
        if (span.size() != pcm.frames()) return R::failure(core::Error{core::ErrorCode::InvalidState, "M05 buffer size"});
        std::copy(pcm.ch[c].begin(), pcm.ch[c].end(), span.begin());
    }
    return buffer;
}

Pcm from_view(au::AudioBufferView view, double fs) {
    Pcm out;
    out.fs = fs;
    const auto ch = view.format().channel_count();
    out.ch.resize(ch);
    for (std::size_t c = 0; c < ch; ++c) {
        const auto plane = view.channel(c);
        if (!plane) { out.ch.clear(); return out; }
        const auto s = *plane.value();
        out.ch[c].assign(s.begin(), s.end());
    }
    return out;
}

auto make_range(std::size_t begin, std::size_t end) -> core::Result<core::FrameRange> {
    return core::FrameRange::create(core::FrameIndex{static_cast<std::int64_t>(begin)},
        core::FrameIndex{static_cast<std::int64_t>(end)});
}

std::vector<std::span<const double>> const_spans(const Pcm& pcm) {
    std::vector<std::span<const double>> out;
    out.reserve(pcm.ch.size());
    for (const auto& plane : pcm.ch) out.emplace_back(plane);
    return out;
}

std::vector<std::span<const double>> const_spans(const std::vector<std::vector<double>>& planes) {
    std::vector<std::span<const double>> out;
    out.reserve(planes.size());
    for (const auto& plane : planes) out.emplace_back(plane);
    return out;
}

std::span<const std::span<const double>> spans_of(
    const std::vector<std::span<const double>>& spans) {
    return std::span<const std::span<const double>>(spans.data(), spans.size());
}

std::optional<double> m05_cos64(double theta) noexcept {
    if (!std::isfinite(theta)) return std::nullopt;
    const double v = std::cos(theta);
    return std::isfinite(v) ? std::optional<double>(v) : std::nullopt;
}

std::optional<dspi::DeclipPrivateHermiteCandidate> run_declip_candidate(
    const std::vector<std::vector<double>>& tap_planes, const std::vector<DeclipRegionSpec>& all_regions,
    std::size_t ordinal, const std::vector<double>& latent_lower,
    const std::vector<double>& latent_upper, const std::vector<double>& radii,
    std::size_t region_cap, std::size_t tap_pair_sample_cap, std::size_t record_cap,
    std::size_t order, std::size_t support_ratio, std::size_t max_repair_frames,
    std::size_t context_cap, double fs, double rail_magnitude, double ridge_relative,
    double hermite_peak_ratio, double hermite_energy_ratio,
    double fallback_peak_ratio, double fallback_energy_ratio,
    const std::atomic<bool>* cancel = nullptr) {
    using namespace dspi;
    if (ordinal >= all_regions.size()) return {};
    std::vector<dsp::DeclipH10Region> records;
    records.reserve(all_regions.size());
    for (const auto& r : all_regions) {
        if (r.polarity != 0 && r.polarity != 1) return {};
        records.push_back(dsp::DeclipH10Region{r.channel, r.begin, r.end,
            r.polarity == 0 ? dsp::DeclipH10Polarity::positive : dsp::DeclipH10Polarity::negative});
    }
    const auto& selected = all_regions[ordinal];
    const auto n = static_cast<std::size_t>(selected.end - selected.begin);
    if (latent_lower.size() != n || latent_upper.size() != n || radii.size() != n) return {};
    std::vector<dspi::DeclipEvidenceInterval> latent;
    latent.reserve(n);
    for (std::size_t i = 0; i < n; ++i)
        latent.push_back(DeclipEvidenceInterval{latent_lower[i], latent_upper[i]});
    using Gate = DeclipEvidenceGate;
    DeclipPrerequisiteInput pre{};
    pre.preflight.fill(Gate::pass);
    pre.authorization = pre.duration = pre.policy = pre.independent_evidence = pre.policy_assessment = Gate::pass;
    const DeclipPostfitPremises review{true, true, true, false, true, true, true,
        Gate::pass, Gate::pass, Gate::pass, Gate::pass, Gate::pass,
        DeclipPostfitRisk::bounded, Gate::pass, false, true};
    const DeclipEvidencePremises evidence{Gate::pass, Gate::pass, Gate::pass, Gate::pass, Gate::pass};
    const DeclipPrivateBurgSpec burg{ridge_relative, 0.0, 1.0, &m05_cos64};
    const DeclipPrivateFallbackSpec fallback{fallback_peak_ratio, fallback_energy_ratio};
    const DeclipPrivateHermiteSpec spec{records, ordinal, static_cast<std::int64_t>(context_cap), order, support_ratio,
        max_repair_frames, DeclipReferenceInterval{static_cast<std::size_t>(selected.begin),
            static_cast<std::size_t>(selected.end)}, 100.0, hermite_peak_ratio, hermite_energy_ratio,
        latent, radii, DeclipEvidenceInterval{rail_magnitude, rail_magnitude},
        evidence, pre, DeclipPostfitImpactLimits{1.0, 1.0, 1.0}, review,
        region_cap, tap_pair_sample_cap, record_cap};
    const auto spans = const_spans(tap_planes);
    return declip_private_full_region_candidate(spans_of(spans),
        static_cast<std::uint64_t>(fs), spec, &burg, cancel, &fallback);
}

} // namespace

DcObs bridge_observe_dc_mean(const Pcm& pcm, std::size_t begin, std::size_t end) {
    DcObs out;
    if (!finite_all(pcm) || begin >= end || end > pcm.frames() || !supported_rate(pcm.fs)) {
        out.error = "M05_DC_INVALID_INPUT";
        return out;
    }
    auto buffer = make_buffer(pcm);
    if (!buffer) { out.error = buffer.error()->message(); return out; }
    const auto full = make_range(0, pcm.frames());
    const auto support = make_range(begin, end);
    if (!full || !support) { out.error = "M05_DC_RANGE"; return out; }
    const auto obs = dsp::observe_dc_mean(buffer.value()->view(), *full.value(), *support.value());
    if (!obs) { out.error = obs.error()->message(); return out; }
    out.means.resize(pcm.ch.size(), 0.0);
    for (std::size_t c = 0; c < pcm.ch.size(); ++c) {
        if (!obs.value()->means_fs[c]) { out.error = "M05_DC_MEAN_MISSING"; return out; }
        out.means[c] = *obs.value()->means_fs[c];
    }
    out.ok = true;
    return out;
}

PcmResult bridge_materialize_dc(const Pcm& input, std::size_t scope_begin, std::size_t scope_end,
    const std::vector<double>& offsets) {
    PcmResult out;
    if (!finite_all(input) || scope_begin > scope_end || scope_end > input.frames() ||
        offsets.size() != input.ch.size() || !supported_rate(input.fs)) {
        out.error = "M05_DC_MATERIALIZE_INVALID_INPUT";
        return out;
    }
    auto buffer = make_buffer(input);
    if (!buffer) { out.error = buffer.error()->message(); return out; }
    const auto layout = input.ch.size() == 1 ? au::ChannelLayout::MONO_C : au::ChannelLayout::STEREO_LR;
    const auto params = dsp::DcCorrectionParameters::create(layout,
        std::span<const double>(offsets.data(), offsets.size()));
    if (!params) { out.error = params.error()->message(); return out; }
    const auto full = make_range(0, input.frames());
    const auto scope = make_range(scope_begin, scope_end);
    const auto block = core::FrameCount::create(1024);
    if (!full || !scope || !block) { out.error = "M05_DC_GEOMETRY"; return out; }
    const auto result = dsp::materialize_stored_dc_window(*params.value(), *scope.value(),
        buffer.value()->view(), *full.value(), *full.value(), *block.value());
    if (!result) { out.error = result.error()->message(); return out; }
    out.pcm = from_view(result.value()->view(), input.fs);
    out.ok = out.pcm.ch.size() == input.ch.size() && out.pcm.frames() == input.frames();
    if (!out.ok) out.error = "M05_DC_OUTPUT_SHAPE";
    return out;
}

TruePeakResult bridge_true_peak(const Pcm& pcm) {
    TruePeakResult out;
    if (!finite_all(pcm) || !supported_rate(pcm.fs) ||
        (pcm.ch.size() != 1 && pcm.ch.size() != 2)) {
        out.error = "M05_TRUE_PEAK_INVALID_INPUT";
        return out;
    }
    auto buffer = make_buffer(pcm);
    if (!buffer) { out.error = buffer.error()->message(); return out; }
    const auto measured = an::measure_true_peak_full_resource(*buffer.value());
    if (!measured) { out.error = measured.error()->message(); return out; }
    out.ok = true;
    out.linear_peak = measured.value()->global_linear_peak();
    if (measured.value()->global_db_tp()) {
        out.has_db = true;
        out.db_tp = *measured.value()->global_db_tp();
    }
    return out;
}

H1Obs bridge_observe_h1(const std::vector<double>& channel, std::size_t absolute_begin,
    double fs, std::size_t fft_size, const std::vector<double>& requested_hz) {
    H1Obs out;
    if (channel.empty() || !std::isfinite(fs) || fs <= 0.0 || requested_hz.empty()) {
        out.error = "M05_H1_INVALID_INPUT";
        return out;
    }
    const auto obs = an::observe_dehum_h1(std::span<const double>(channel), absolute_begin,
        fs, fft_size, std::span<const double>(requested_hz));
    if (!obs) { out.error = "M05_H1_REFUSED"; return out; }
    out.ok = true;
    out.begin = obs->absolute_begin;
    out.frames = obs->frame_count;
    out.spacing_hz = obs->bin_spacing_hz;
    out.bins.reserve(obs->bins.size());
    for (const auto& b : obs->bins) out.bins.push_back({b.requested_hz, b.measured_bin_hz, b.one_sided_psd});
    return out;
}

RawShapeObs bridge_observe_raw_shape(const Pcm& pcm) {
    RawShapeObs out;
    if (!finite_all(pcm) || !supported_rate(pcm.fs)) return out;
    auto buffer = make_buffer(pcm);
    if (!buffer) return out;
    const auto obs = rgsml::app::internal::observe_raw_shape(buffer.value()->view(), nullptr);
    if (!obs) return out;
    out.ok = true;
    out.channels = obs->channels;
    out.frames = obs->frames;
    out.ch.resize(obs->channels);
    for (std::size_t c = 0; c < obs->channels; ++c) {
        const auto& src = obs->channel[c];
        auto& dst = out.ch[c];
        dst.ok = true;
        dst.frames = src.frames;
        dst.peak_fs = src.peak_fs;
        dst.peak_frame = src.peak_frame;
        dst.peak_run_length = src.peak_run_length;
        dst.zero_frames = src.zero_frames;
        dst.max_normalized_curvature = src.max_normalized_curvature.value_or(0.0);
        dst.curvature_frame = src.curvature_frame;
        for (std::size_t i = 0; i < src.equal_runs.count; ++i)
            dst.equal_runs.push_back({src.equal_runs.entries[i].begin,
                src.equal_runs.entries[i].length, src.equal_runs.entries[i].value});
        for (std::size_t i = 0; i < src.curvature_peaks.count; ++i)
            dst.curvature_peaks.push_back({src.curvature_peaks.entries[i].frame,
                src.curvature_peaks.entries[i].score});
        for (const auto& w : src.spectral) {
            if (!w.length) continue;
            RawSpectral s;
            s.valid = true;
            s.begin = w.begin;
            s.length = w.length;
            s.flatness = w.flatness.value_or(0.0);
            s.high_fraction = w.high_fraction.value_or(0.0);
            s.curvature_outlier_density = w.curvature_outlier_density.value_or(0.0);
            dst.spectral.push_back(s);
        }
    }
    return out;
}

RawSpectral bridge_observe_spectral_window(const std::vector<double>& channel, std::size_t begin, double fs) {
    const auto w = rgsml::app::internal::observe_raw_spectral_window(
        std::span<const double>(channel), begin, fs);
    RawSpectral out;
    if (!w.length) return out;
    out.valid = true;
    out.begin = w.begin;
    out.length = w.length;
    out.flatness = w.flatness.value_or(0.0);
    out.high_fraction = w.high_fraction.value_or(0.0);
    out.curvature_outlier_density = w.curvature_outlier_density.value_or(0.0);
    return out;
}

NoiseProfileResult bridge_noise_profile(const Pcm& pcm, std::int64_t window,
    std::int64_t support_begin, std::int64_t support_end, const std::vector<std::int64_t>& starts) {
    NoiseProfileResult out;
    if (!finite_all(pcm) || !supported_rate(pcm.fs) || starts.empty()) {
        out.error = "M05_NOISE_PROFILE_INVALID_INPUT";
        return out;
    }
    if (pcm.ch.size() < 1 || pcm.ch.size() > 2) { out.error = "M05_NOISE_CHANNELS"; return out; }
    const auto spans = const_spans(pcm);
    const auto profile = dspi::noise_reference_profile(spans_of(spans), pcm.fs, window,
        support_begin, support_end, std::span<const std::int64_t>(starts), window);
    if (!profile) { out.error = "M05_NOISE_PROFILE_REFUSED"; return out; }
    out.ok = true;
    out.profile = *profile;
    return out;
}

PcmResult bridge_noise_crop(const Pcm& pcm, std::int64_t window, const std::vector<double>& profile,
    double gmin, bool has_band, double band_lo, double band_hi) {
    PcmResult out;
    if (!finite_all(pcm) || !supported_rate(pcm.fs) || profile.empty()) {
        out.error = "M05_NOISE_CROP_INVALID_INPUT";
        return out;
    }
    if (pcm.ch.size() < 1 || pcm.ch.size() > 2) { out.error = "M05_NOISE_CHANNELS"; return out; }
    const auto spans = const_spans(pcm);
    std::optional<dspi::NoiseReferenceBand> band;
    if (has_band) band = dspi::NoiseReferenceBand{band_lo, band_hi};
    const auto rendered = dspi::noise_reference_crop(spans_of(spans), pcm.fs, window,
        std::span<const double>(profile), gmin, band, 0,
        static_cast<std::int64_t>(pcm.frames()), window);
    if (!rendered || rendered->size() != pcm.ch.size()) {
        out.error = "M05_NOISE_CROP_REFUSED";
        return out;
    }
    out.pcm.fs = pcm.fs;
    out.pcm.ch = *rendered;
    out.ok = out.pcm.ch.size() == pcm.ch.size() && out.pcm.frames() == pcm.frames();
    if (!out.ok) out.error = "M05_NOISE_OUTPUT_SHAPE";
    return out;
}

PcmResult bridge_dehum_render(const Pcm& pcm, int routing, const std::vector<double>& freqs,
    double q, std::size_t region_begin, std::size_t region_end,
    std::int64_t left_ramp, std::int64_t right_ramp) {
    PcmResult out;
    if (!finite_all(pcm) || !supported_rate(pcm.fs) || freqs.empty() || freqs.size() > 12U ||
        region_begin >= region_end || region_end > pcm.frames() ||
        pcm.ch.size() < 1 || pcm.ch.size() > 2) {
        out.error = "M05_DEHUM_INVALID_INPUT";
        return out;
    }
    dsp::EqRouting r = dsp::EqRouting::STEREO;
    switch (routing) {
    case 0: r = dsp::EqRouting::STEREO; break;
    case 1: r = dsp::EqRouting::LEFT; break;
    case 2: r = dsp::EqRouting::RIGHT; break;
    case 3: r = dsp::EqRouting::MID; break;
    case 4: r = dsp::EqRouting::SIDE; break;
    default: out.error = "M05_DEHUM_ROUTING"; return out;
    }
    std::vector<dsp::DehumSectionPreflight> sections;
    sections.reserve(freqs.size());
    for (double f : freqs) sections.push_back({dsp::EqFilterType::NOTCH, f, q, std::nullopt, true});
    const dsp::DehumT1Geometry region{static_cast<std::int64_t>(pcm.frames()),
        static_cast<std::int64_t>(region_begin), static_cast<std::int64_t>(region_end),
        left_ramp, right_ramp};
    const auto spans = const_spans(pcm);
    const auto rendered = dspi::dehum_reference_crop(spans_of(spans), pcm.fs, r,
        std::span<const dsp::DehumSectionPreflight>(sections.data(), sections.size()), region,
        0, static_cast<std::int64_t>(pcm.frames()));
    if (!rendered || rendered->size() != pcm.ch.size()) {
        out.error = "M05_DEHUM_CROP_REFUSED";
        return out;
    }
    out.pcm.fs = pcm.fs;
    out.pcm.ch = *rendered;
    out.ok = out.pcm.ch.size() == pcm.ch.size() && out.pcm.frames() == pcm.frames();
    if (!out.ok) out.error = "M05_DEHUM_OUTPUT_SHAPE";
    return out;
}

ImpulseResult bridge_impulse_render(const Pcm& pcm, const std::vector<EventRecord>& records,
    const std::vector<ImpulseDomain>& domains, bool singleton_record, bool decrackle_mode) {
    ImpulseResult out;
    if (!finite_all(pcm) || !supported_rate(pcm.fs) || (pcm.ch.size() != 1 && pcm.ch.size() != 2)) {
        out.error = "M05_IMPULSE_INVALID_INPUT";
        return out;
    }
    std::vector<dspi::ImpulseReferenceRecord> r;
    std::vector<std::uint8_t> selected;
    r.reserve(records.size());
    selected.reserve(records.size());
    for (const auto& e : records) {
        r.push_back({e.channel, e.begin, e.end});
        selected.push_back(e.selected ? 1U : 0U);
    }
    std::vector<dspi::ImpulseReferenceDomain> d;
    d.reserve(domains.size());
    for (const auto& e : domains) d.push_back({e.channel, e.begin, e.end});
    const dspi::ImpulseReferenceParameters params{4, 64, 8, 8, 32,
        decrackle_mode ? 1.0e-4 : 1.0e-4, 1.0e-10, 8192, 131072, singleton_record};
    const auto spans = const_spans(pcm);
    const auto rendered = dspi::impulse_reference_crop(spans_of(spans), pcm.fs, r, d,
        std::span<const std::uint8_t>(selected), params, 0,
        static_cast<std::int64_t>(pcm.frames()));
    if (!rendered || rendered->size() != pcm.ch.size()) {
        out.error = "M05_IMPULSE_CROP_REFUSED";
        return out;
    }
    out.pcm.fs = pcm.fs;
    out.pcm.ch = *rendered;
    out.ok = out.pcm.ch.size() == pcm.ch.size() && out.pcm.frames() == pcm.frames();
    if (!out.ok) out.error = "M05_IMPULSE_OUTPUT_SHAPE";
    return out;
}

DeclipRenderResult bridge_declip_region(const Pcm& current,
    const std::vector<DeclipRegionSpec>& all_regions, std::size_t ordinal,
    const std::vector<double>& latent_lower, const std::vector<double>& latent_upper,
    const std::vector<double>& radii, const std::vector<double>& rail_magnitudes,
    std::size_t context_cap, std::size_t support_ratio, double ridge_relative,
    double hermite_peak_ratio, double hermite_energy_ratio,
    double fallback_peak_ratio, double fallback_energy_ratio) {
    DeclipRenderResult out;
    out.pcm = current;
    if (!finite_all(current) || !supported_rate(current.fs) ||
        (current.ch.size() != 1 && current.ch.size() != 2) ||
        ordinal >= all_regions.size() || ordinal >= rail_magnitudes.size() ||
        rail_magnitudes[ordinal] <= 0.0 || !std::isfinite(rail_magnitudes[ordinal]) ||
        !std::isfinite(ridge_relative) || ridge_relative < 0.0) {
        out.error = "M05_DECLIP_INVALID_INPUT";
        return out;
    }
    const auto& r = all_regions[ordinal];
    if (r.channel >= current.ch.size() || r.begin < 0 || r.end <= r.begin ||
        static_cast<std::size_t>(r.end) > current.frames()) {
        out.error = "M05_DECLIP_REGION";
        return out;
    }
    const std::size_t n = static_cast<std::size_t>(r.end - r.begin);
    const auto all_regions_vec = all_regions;
    const auto tap_planes = current.ch;
    std::size_t max_repair = 0;
    for (const auto& q : all_regions_vec) {
        const auto len = static_cast<std::size_t>(q.end - q.begin);
        max_repair = std::max(max_repair, len);
    }
    max_repair = std::max<std::size_t>(max_repair, 1U);
    const auto tap_pair_cap = 2U * static_cast<std::size_t>(current.ch.size()) * current.frames();
    const auto cand = run_declip_candidate(tap_planes, all_regions_vec, ordinal,
        latent_lower, latent_upper, radii, all_regions_vec.size(), tap_pair_cap,
        all_regions_vec.size(), 4U, support_ratio, max_repair, context_cap, current.fs, rail_magnitudes[ordinal],
        ridge_relative, hermite_peak_ratio, hermite_energy_ratio,
        fallback_peak_ratio, fallback_energy_ratio);
    if (!cand) {
        out.ok = true;
        out.declined = true;
        return out;
    }
    if (cand->pcm.size() != current.ch.size() || cand->pcm[0].size() != current.frames()) {
        out.error = "M05_DECLIP_OUTPUT_SHAPE";
        return out;
    }
    out.pcm.fs = current.fs;
    out.pcm.ch = cand->pcm;
    out.ok = true;
    out.declined = false;
    out.route = static_cast<int>(cand->route);
    (void)n;
    return out;
}

std::string bridge_sha256_hex(const std::string& text) {
    const auto bytes = std::span<const std::byte>(
        reinterpret_cast<const std::byte*>(text.data()), text.size());
    return core::sha256_hex(bytes);
}

std::vector<SelfTestResult> bridge_run_self_tests() {
    std::vector<SelfTestResult> out;
    auto add = [&](const std::string& name, bool pass, const std::string& detail) {
        out.push_back({name, pass, detail});
    };

    Pcm mono; mono.fs = 48000.0;
    mono.ch.assign(1, std::vector<double>(4096, 0.0));
    for (std::size_t i = 0; i < mono.frames(); ++i)
        mono.ch[0][i] = 0.25 * std::sin(2.0 * 3.14159265358979323846 * 440.0 * static_cast<double>(i) / mono.fs);

    // DC observation/materialization: cancellation, nonfinite and exact identity.
    {
        auto buffer = make_buffer(mono);
        bool cancelOk = false, nonfiniteOk = false, identityOk = false, scopeOk = false;
        if (buffer) {
            const auto full = make_range(0, mono.frames());
            std::atomic<bool> cancel{true};
            const auto refused = dsp::observe_dc_mean_cancellable(buffer.value()->view(),
                *full.value(), *full.value(), &cancel);
            cancelOk = !refused;
            auto bad = mono;
            bad.ch[0][17] = std::numeric_limits<double>::quiet_NaN();
            auto badBuf = make_buffer(bad);
            if (badBuf) {
                const auto rr = dsp::observe_dc_mean(badBuf.value()->view(), *full.value(), *full.value());
                nonfiniteOk = !rr;
            }
            const auto zero = bridge_materialize_dc(mono, 0, mono.frames(), {0.0});
            if (zero.ok) {
                identityOk = true;
                for (std::size_t i = 0; i < mono.frames(); ++i)
                    if (std::bit_cast<std::uint64_t>(zero.pcm.ch[0][i]) !=
                        std::bit_cast<std::uint64_t>(mono.ch[0][i])) identityOk = false;
            }
            const auto scoped = bridge_materialize_dc(mono, 100, 200, {0.02});
            if (scoped.ok) {
                scopeOk = true;
                for (std::size_t i = 0; i < mono.frames(); ++i) {
                    const bool inside = i >= 100 && i < 200;
                    const double want = inside ? mono.ch[0][i] - 0.02 : mono.ch[0][i];
                    if (!(scoped.pcm.ch[0][i] == want)) scopeOk = false;
                }
            }
        }
        add("dc_observe_cancellation_refused", cancelOk, cancelOk ? "cancelled observation refused" : "cancellation not refused");
        add("dc_observe_nonfinite_refused", nonfiniteOk, nonfiniteOk ? "NaN refused" : "NaN accepted");
        add("dc_materialize_zero_offset_bit_exact", identityOk, identityOk ? "bit-exact" : "identity mismatch");
        add("dc_materialize_scope_outside_bit_exact", scopeOk, scopeOk ? "inside subtracted, outside bit-exact" : "scope mismatch");
    }

    // Dehum: disabled section bit-exact, LEFT routing preserves right, nonfinite refused.
    {
        const auto bypass = bridge_dehum_render(mono, 0, {}, 30.0, 0, mono.frames(), 0, 0);
        bool bypassOk = !bypass.ok; // empty sections refused by contract (explicit configuration)
        // Disabled section is tested directly through production primitive:
        dsp::DehumSectionPreflight s{dsp::EqFilterType::NOTCH, 50.0, 30.0, std::nullopt, false};
        const auto region = dsp::DehumT1Geometry{static_cast<std::int64_t>(mono.frames()), 0,
            static_cast<std::int64_t>(mono.frames()), 0, 0};
        const auto spans = const_spans(mono);
        const auto rendered = dspi::dehum_reference_crop(spans_of(spans), mono.fs, dsp::EqRouting::STEREO,
            std::span<const dsp::DehumSectionPreflight>(&s, 1), region, 0,
            static_cast<std::int64_t>(mono.frames()));
        bool disabledOk = rendered && rendered->size() == 1;
        if (disabledOk) {
            for (std::size_t i = 0; i < mono.frames(); ++i)
                if (std::bit_cast<std::uint64_t>((*rendered)[0][i]) !=
                    std::bit_cast<std::uint64_t>(mono.ch[0][i])) disabledOk = false;
        }
        Pcm stereo = mono;
        stereo.ch.push_back(std::vector<double>(mono.frames(), 0.0));
        for (std::size_t i = 0; i < mono.frames(); ++i)
            stereo.ch[1][i] = 0.2 * std::sin(2.0 * 3.14159265358979323846 * 311.0 * static_cast<double>(i) / mono.fs);
        const auto left = bridge_dehum_render(stereo, 1, {440.0}, 30.0, 0, stereo.frames(), 0, 0);
        bool routingOk = left.ok;
        if (routingOk) {
            for (std::size_t i = 0; i < stereo.frames(); ++i)
                if (std::bit_cast<std::uint64_t>(left.pcm.ch[1][i]) !=
                    std::bit_cast<std::uint64_t>(stereo.ch[1][i])) routingOk = false;
        }
        Pcm bad = mono;
        bad.ch[0][0] = std::numeric_limits<double>::infinity();
        const auto refused = bridge_dehum_render(bad, 0, {50.0}, 30.0, 0, bad.frames(), 0, 0);
        add("dehum_invalid_section_refused", bypassOk, bypassOk ? "empty section list refused" : "unexpected acceptance");
        add("dehum_disabled_section_bit_exact", disabledOk, disabledOk ? "bit-exact" : "disabled section changed PCM");
        add("dehum_left_routing_right_bit_exact", routingOk, routingOk ? "right channel bit-exact" : "right channel changed");
        add("dehum_nonfinite_refused", !refused.ok, !refused.ok ? "Inf refused" : "Inf accepted");
    }

    // Noise: neutral profile identity bit-exact, nonfinite and cancellation refused.
    {
        Pcm stereo = mono;
        stereo.ch.push_back(mono.ch[0]);
        const std::int64_t window = 256;
        std::vector<std::int64_t> starts;
        for (std::int64_t s = 0; s + window <= stereo.frames(); s += window / 4) starts.push_back(s);
        const auto prof = bridge_noise_profile(stereo, window, 0, stereo.frames(), starts);
        bool neutralOk = false;
        if (prof.ok && !prof.profile.empty()) {
            std::vector<double> zero(prof.profile.size(), 0.0);
            const auto id = bridge_noise_crop(stereo, window, zero, 0.1, false, 0.0, 0.0);
            neutralOk = id.ok;
            if (neutralOk) {
                for (std::size_t c = 0; c < stereo.ch.size(); ++c)
                    for (std::size_t i = 0; i < stereo.frames(); ++i)
                        if (std::bit_cast<std::uint64_t>(id.pcm.ch[c][i]) !=
                            std::bit_cast<std::uint64_t>(stereo.ch[c][i])) neutralOk = false;
            }
        }
        Pcm bad = stereo;
        bad.ch[0][0] = std::numeric_limits<double>::quiet_NaN();
        const auto refused = bridge_noise_crop(bad, window, std::vector<double>(window / 2 + 1, 0.0),
            0.1, false, 0.0, 0.0);
        const auto spans = const_spans(stereo);
        std::atomic<bool> cancel{true};
        const auto cRefused = dspi::noise_reference_profile(spans_of(spans), stereo.fs, window,
            0, stereo.frames(), std::span<const std::int64_t>(starts), window, &cancel);
        add("noise_zero_profile_bit_exact", neutralOk, neutralOk ? "neutral identity" : "identity failed");
        add("noise_nonfinite_refused", !refused.ok, !refused.ok ? "NaN refused" : "NaN accepted");
        add("noise_cancellation_refused", !cRefused, !cRefused ? "cancelled profile refused" : "cancellation ignored");
    }

    // Impulse: empty records bit-exact, nonfinite refused, cancellation refused.
    {
        const auto bypass = bridge_impulse_render(mono, {}, {}, true, false);
        bool bypassOk = bypass.ok;
        if (bypassOk) {
            for (std::size_t i = 0; i < mono.frames(); ++i)
                if (std::bit_cast<std::uint64_t>(bypass.pcm.ch[0][i]) !=
                    std::bit_cast<std::uint64_t>(mono.ch[0][i])) bypassOk = false;
        }
        Pcm bad = mono;
        bad.ch[0][0] = std::numeric_limits<double>::infinity();
        const auto refused = bridge_impulse_render(bad, {}, {}, true, false);
        const auto spans = const_spans(mono);
        std::vector<dspi::ImpulseReferenceRecord> rec{{0, 100, 101}};
        std::vector<dspi::ImpulseReferenceDomain> dom{{0, 0, static_cast<std::int64_t>(mono.frames())}};
        std::vector<std::uint8_t> sel{1};
        const dspi::ImpulseReferenceParameters params{4, 64, 8, 8, 32, 1e-4, 1e-10, 8192, 131072, true};
        std::atomic<bool> cancel{true};
        const auto cRefused = dspi::impulse_reference_crop(spans_of(spans), mono.fs, rec, dom,
            sel, params, 0, static_cast<std::int64_t>(mono.frames()), &cancel);
        add("impulse_empty_records_bit_exact", bypassOk, bypassOk ? "bit-exact" : "identity mismatch");
        add("impulse_nonfinite_refused", !refused.ok, !refused.ok ? "Inf refused" : "Inf accepted");
        add("impulse_cancellation_refused", !cRefused, !cRefused ? "cancelled render refused" : "cancellation ignored");
    }

    // Declip: clean legitimate peak must be withheld by CE2/CC2; nonfinite/cancellation refused.
    {
        const std::size_t n = 2048;
        Pcm clean; clean.fs = 48000.0;
        clean.ch.assign(1, std::vector<double>(n, 0.0));
        for (std::size_t i = 0; i < n; ++i)
            clean.ch[0][i] = 0.5 * std::sin(2.0 * 3.14159265358979323846 * 440.0 * static_cast<double>(i) / clean.fs);
        double peak = 0.0; std::size_t peakIndex = 0;
        for (std::size_t i = 0; i < n; ++i)
            if (std::abs(clean.ch[0][i]) > peak) { peak = std::abs(clean.ch[0][i]); peakIndex = i; }
        const std::size_t begin = peakIndex > 2 ? peakIndex - 2 : 0;
        const std::size_t end = std::min(n, begin + 4);
        const std::vector<DeclipRegionSpec> regions{{0, static_cast<std::int64_t>(begin),
            static_cast<std::int64_t>(end), 0}};
        std::vector<double> lo, hi;
        for (std::size_t i = begin; i < end; ++i) {
            const double m = std::abs(clean.ch[0][i]);
            lo.push_back(m); hi.push_back(m);
        }
        const std::vector<double> radii(end - begin, 0.0);
        const std::vector<double> rails{1.0};
        const auto withheld = bridge_declip_region(clean, regions, 0, lo, hi, radii, rails,
            64U, 2U, 1.0e-4, 2.0, 4.0, 2.0, 4.0);
        bool withheldOk = withheld.ok && withheld.declined;
        Pcm bad = clean;
        bad.ch[0][17] = std::numeric_limits<double>::quiet_NaN();
        const auto refused = bridge_declip_region(bad, regions, 0, lo, hi, radii, rails,
            64U, 2U, 1.0e-4, 2.0, 4.0, 2.0, 4.0);
        const auto tap_planes = clean.ch;
        std::atomic<bool> cancel{true};
        const auto cRefused = run_declip_candidate(tap_planes, regions, 0, lo, hi, radii,
            regions.size(), 2U * n, regions.size(), 4U, 2U, 4U, 64U, clean.fs, 1.0,
            1.0e-4, 2.0, 4.0, 2.0, 4.0, &cancel);
        add("declip_legitimate_peak_withheld", withheldOk, withheldOk ? "CE2/CC2 withheld" : "legitimate peak not withheld");
        add("declip_nonfinite_refused", !refused.ok || refused.declined,
            (!refused.ok || refused.declined) ? "NaN refused/withheld" : "NaN accepted");
        add("declip_cancellation_refused", !cRefused, !cRefused ? "cancelled candidate refused" : "cancellation ignored");
    }

    // Raw shape observation refuses nonfinite and exposes only descriptive fields.
    {
        const auto shape = bridge_observe_raw_shape(mono);
        const bool shapeOk = shape.ok && shape.channels == 1 && shape.frames == mono.frames();
        Pcm bad = mono;
        bad.ch[0][0] = std::numeric_limits<double>::quiet_NaN();
        const auto badShape = bridge_observe_raw_shape(bad);
        add("raw_shape_descriptive_observation", shapeOk, shapeOk ? "observed finite PCM" : "observation failed");
        add("raw_shape_nonfinite_refused", !badShape.ok, !badShape.ok ? "NaN refused" : "NaN accepted");
    }
    return out;
}

} // namespace autoheal_m05
