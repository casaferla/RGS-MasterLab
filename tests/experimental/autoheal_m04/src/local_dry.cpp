#include <rgsml/analysis/dehum_h1.hpp>
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/audio_format.hpp>
#include <rgsml/core/frame_time.hpp>
#include <rgsml/dsp/dc_correction.hpp>
#include <rgsml/dsp/dc_observation.hpp>
#include <rgsml/dsp/dehum_p1_p3_preflight.hpp>
#include <rgsml/dsp/dehum_t1_geometry.hpp>
#include <rgsml/dsp/declip_h10_geometry.hpp>

#include "dsp/src/internal/dehum_reference_kernel.hpp"
#include "dsp/src/internal/declip_private_hermite_candidate.hpp"
#include "dsp/src/internal/impulse_reference_kernel.hpp"
#include "dsp/src/internal/noise_reference_kernel.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numbers>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace au = rgsml::audio;
namespace core = rgsml::core;
namespace dsp = rgsml::dsp;
namespace dspi = rgsml::dsp::internal;
namespace an = rgsml::analysis;

namespace {

constexpr double kPi = std::numbers::pi;

[[noreturn]] void fail(const std::string& message) { throw std::runtime_error(message); }
void require(bool condition, const std::string& message)
{
    if (!condition) fail(message);
}

struct Rng {
    std::uint64_t state;
    explicit Rng(std::uint64_t seed) : state(seed ? seed : 0x9e3779b97f4a7c15ULL) {}
    std::uint64_t next()
    {
        std::uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
    double uniform() { return static_cast<double>(next() >> 11) / 9007199254740992.0; }
    double normal()
    {
        const double u1 = std::max(uniform(), 1.0e-300);
        const double u2 = uniform();
        return std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * kPi * u2);
    }
};

struct Audio {
    double fs = 48000.0;
    std::vector<std::vector<double>> ch;
    std::size_t channels() const { return ch.size(); }
    std::size_t frames() const { return ch.empty() ? 0U : ch.front().size(); }
};

Audio make_audio(double fs, std::size_t channels, std::size_t frames)
{
    Audio a;
    a.fs = fs;
    a.ch.assign(channels, std::vector<double>(frames, 0.0));
    return a;
}

std::vector<std::span<const double>> spans(const Audio& a)
{
    std::vector<std::span<const double>> out;
    out.reserve(a.ch.size());
    for (const auto& plane : a.ch) out.emplace_back(plane);
    return out;
}

std::span<const std::span<const double>> span_of(const std::vector<std::span<const double>>& s)
{
    return std::span<const std::span<const double>>(s.data(), s.size());
}

bool finite_audio(const Audio& a)
{
    for (const auto& plane : a.ch) {
        for (const double v : plane) {
            if (!std::isfinite(v)) return false;
        }
    }
    return true;
}

bool bit_equal(double a, double b)
{
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

bool all_bits_equal(const Audio& a, const Audio& b)
{
    if (a.channels() != b.channels() || a.frames() != b.frames()) return false;
    for (std::size_t c = 0; c < a.channels(); ++c)
        for (std::size_t i = 0; i < a.frames(); ++i)
            if (!bit_equal(a.ch[c][i], b.ch[c][i])) return false;
    return true;
}

double rms_diff(const Audio& a, const Audio& b)
{
    double ss = 0.0;
    std::size_t count = 0;
    for (std::size_t c = 0; c < a.channels(); ++c) {
        for (std::size_t i = 0; i < a.frames(); ++i) {
            const double d = a.ch[c][i] - b.ch[c][i];
            ss += d * d;
            ++count;
        }
    }
    return count ? std::sqrt(ss / static_cast<double>(count)) : 0.0;
}

double rms_region_diff(const Audio& a, const Audio& b,
    const std::vector<std::pair<std::size_t, std::size_t>>& ranges)
{
    double ss = 0.0;
    std::size_t count = 0;
    for (const auto& r : ranges) {
        const std::size_t end = std::min(r.second, a.frames());
        for (std::size_t c = 0; c < a.channels(); ++c) {
            for (std::size_t i = r.first; i < end; ++i) {
                const double d = a.ch[c][i] - b.ch[c][i];
                ss += d * d;
                ++count;
            }
        }
    }
    return count ? std::sqrt(ss / static_cast<double>(count)) : 0.0;
}

double db(double v)
{
    return v > 0.0 ? 20.0 * std::log10(v) : -std::numeric_limits<double>::infinity();
}

std::uint64_t digest(const Audio& a)
{
    std::uint64_t h = 1469598103934665603ULL;
    for (const auto& plane : a.ch) {
        for (const double v : plane) {
            const std::uint64_t bits = std::bit_cast<std::uint64_t>(v);
            for (int b = 0; b < 8; ++b) {
                h ^= (bits >> (8 * b)) & 0xffU;
                h *= 1099511628211ULL;
            }
        }
    }
    return h;
}

std::string hex64(std::uint64_t v)
{
    std::ostringstream ss;
    ss << std::hex << std::setw(16) << std::setfill('0') << v;
    return ss.str();
}

std::string csv_escape(const std::string& s)
{
    std::string out = "\"";
    for (const char ch : s) {
        if (ch == '"') out += "\"\"";
        else if (ch == '\n' || ch == '\r') out.push_back(' ');
        else out.push_back(ch);
    }
    out.push_back('"');
    return out;
}

std::string json_escape(const std::string& s)
{
    std::string out;
    for (const char ch : s) {
        switch (ch) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(ch) < 0x20U) out += ' ';
            else out.push_back(ch);
        }
    }
    return out;
}

std::string fmt_num(double v)
{
    if (!std::isfinite(v)) return "NA";
    std::ostringstream ss;
    ss << std::setprecision(12) << std::defaultfloat << v;
    return ss.str();
}

struct CheckResult {
    std::string module;
    std::string fixture_id;
    std::string status;
    std::string path_scope;
    std::string productive_path;
    std::string metric_name;
    double metric_before{0.0};
    double metric_after{0.0};
    std::string detail;
    std::uint64_t output_digest{0};
    std::uint64_t seed{0};
    double fs{0.0};
    std::size_t channels{0};
    std::size_t frames{0};
    long long elapsed_ms{0};
};

std::vector<double> synth_music(double fs, std::size_t n, std::uint64_t seed, double amp)
{
    Rng rng(seed);
    std::vector<double> x(n, 0.0);
    const std::array<double, 5> freqs{110.0, 164.8138, 220.0, 329.6276, 440.0};
    for (const double f0 : freqs) {
        const double f = f0 * (1.0 + 0.002 * (rng.uniform() * 2.0 - 1.0));
        const double ph = 0.8 * rng.uniform();
        for (std::size_t i = 0; i < n; ++i) {
            const double t = static_cast<double>(i) / fs;
            x[i] += 0.18 * std::sin(2.0 * kPi * f * t + ph);
        }
    }
    double mean = 0.0;
    for (const double v : x) mean += v;
    mean /= static_cast<double>(n);
    double peak = 0.0;
    for (double& v : x) { v -= mean; peak = std::max(peak, std::abs(v)); }
    if (peak > 0.0) for (double& v : x) v *= amp / peak;
    return x;
}

std::vector<double> synth_tonal(double fs, std::size_t n, double amp)
{
    std::vector<double> x(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / fs;
        x[i] = 0.55 * std::sin(2.0 * kPi * 220.0 * t) + 0.30 * std::sin(2.0 * kPi * 330.0 * t + 0.4);
    }
    double peak = 0.0;
    for (const double v : x) peak = std::max(peak, std::abs(v));
    if (peak > 0.0) for (double& v : x) v *= amp / peak;
    return x;
}

au::AudioBuffer build_buffer(const Audio& a)
{
    auto rate = core::SampleRate::create(static_cast<std::int64_t>(a.fs));
    require(rate.has_value(), "SampleRate::create rejected");
    const auto layout = a.channels() == 1 ? au::ChannelLayout::MONO_C : au::ChannelLayout::STEREO_LR;
    auto fmt = au::AudioFormat::create(*rate.value(), layout);
    require(fmt.has_value(), "AudioFormat::create rejected");
    auto count = core::FrameCount::create(static_cast<std::int64_t>(a.frames()));
    require(count.has_value(), "FrameCount::create rejected");
    auto buf = au::AudioBuffer::create(*fmt.value(), au::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0}, *count.value());
    require(buf.has_value(), "AudioBuffer::create rejected");
    au::AudioBuffer result = std::move(*buf.value());
    auto mv = result.mutable_view();
    for (std::size_t c = 0; c < a.channels(); ++c) {
        auto plane = mv.channel(c);
        require(plane.has_value(), "mutable channel rejected");
        std::copy(a.ch[c].begin(), a.ch[c].end(), (*plane.value()).begin());
    }
    return result;
}

Audio audio_from_view(au::AudioBufferView view, double fs, std::size_t channels)
{
    Audio out;
    out.fs = fs;
    out.ch.resize(channels);
    for (std::size_t c = 0; c < channels; ++c) {
        auto plane = view.channel(c);
        require(plane.has_value(), "view channel rejected");
        out.ch[c].assign(plane.value()->begin(), plane.value()->end());
    }
    return out;
}

core::FrameRange make_range(std::size_t begin, std::size_t end)
{
    auto r = core::FrameRange::create(core::FrameIndex{static_cast<std::int64_t>(begin)},
        core::FrameIndex{static_cast<std::int64_t>(end)});
    require(r.has_value(), "FrameRange::create rejected");
    return *r.value();
}

long long elapsed_ms(std::chrono::steady_clock::time_point start)
{
    return static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count());
}

// ---------------------------------------------------------------------------
// Module fixtures. Every fixture exercises actual repository primitives and
// explicitly records the path scope; no productive admission is implied.
// ---------------------------------------------------------------------------

CheckResult fixture_dc(bool bypass, double fs, std::uint64_t seed)
{
    const auto t0 = std::chrono::steady_clock::now();
    const std::size_t frames = 24000;
    Audio clean = make_audio(fs, 1, frames);
    clean.ch[0] = synth_music(fs, frames, seed + 11, 0.5);
    Audio input = clean;
    const double offset = bypass ? 0.0 : 0.05;
    for (double& v : input.ch[0]) v += offset;
    auto inBuf = build_buffer(input);
    const auto range = make_range(0, frames);
    auto obs = dsp::observe_dc_mean(inBuf.view(), range, range);
    require(obs.has_value() && obs.value()->means_fs[0].has_value(), "observe_dc_mean failed");
    std::array<double, 1> offsets{bypass ? 0.0 : *obs.value()->means_fs[0]};
    auto params = dsp::DcCorrectionParameters::create(au::ChannelLayout::MONO_C,
        std::span<const double>(offsets.data(), offsets.size()));
    require(params.has_value(), "DcCorrectionParameters::create rejected");
    auto block = core::FrameCount::create(1024);
    require(block.has_value(), "FrameCount block rejected");
    auto out = dsp::materialize_stored_dc_window(*params.value(), range, inBuf.view(), range, range, *block.value());
    require(out.has_value(), "materialize_stored_dc_window rejected");
    Audio output = audio_from_view(out.value()->view(), fs, 1);
    require(finite_audio(output), "DC output not finite");
    CheckResult r;
    r.module = "DC Offset";
    r.fixture_id = bypass ? "local_dry_dc_clean_zero_bypass" : "local_dry_dc_offset_repair";
    r.path_scope = "production_public_primitive";
    r.productive_path = "AVAILABLE_PUBLIC_PRIMITIVE";
    r.metric_name = "block_mean_rms";
    r.metric_before = bypass ? rms_diff(clean, input) : std::abs(*obs.value()->means_fs[0]);
    r.metric_after = bypass ? rms_diff(clean, output) : 0.0;
    auto outBuf = build_buffer(output);
    auto obsOut = dsp::observe_dc_mean(outBuf.view(), range, range);
    require(obsOut.has_value() && obsOut.value()->means_fs[0].has_value(), "DC output observation failed");
    r.metric_after = std::abs(*obsOut.value()->means_fs[0]);
    if (bypass) {
        const bool exact = all_bits_equal(input, output);
        r.status = exact ? "BYPASS" : "FAIL";
        r.detail = exact ? "explicit zero offset verified bit-exact no-op" : "explicit zero offset modified PCM";
    } else {
        const bool ok = r.metric_before > 1.0e-3 && r.metric_after < 1.0e-6 && rms_diff(output, clean) < rms_diff(input, clean);
        r.status = ok ? "PASS" : "FAIL";
        r.detail = ok ? "observed DC offset removed by frozen subtraction primitive"
                      : "DC residual or error reduction invariant failed";
    }
    r.output_digest = digest(output);
    r.seed = seed; r.fs = fs; r.channels = 1; r.frames = frames;
    r.elapsed_ms = elapsed_ms(t0);
    return r;
}

CheckResult fixture_dehum(double fs, std::uint64_t seed, double hum_freq, std::size_t channels)
{
    const auto t0 = std::chrono::steady_clock::now();
    const std::size_t frames = 32768;
    Audio clean = make_audio(fs, channels, frames);
    clean.ch[0] = synth_music(fs, frames, seed + 21, 0.45);
    if (channels == 2) {
        clean.ch[1] = synth_music(fs, frames, seed + 22, 0.35);
    }
    Audio input = clean;
    std::vector<double> freqs{hum_freq, 2.0 * hum_freq, 3.0 * hum_freq};
    for (std::size_t c = 0; c < channels; ++c) {
        for (std::size_t i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / fs;
            double h = 0.03 * std::sin(2.0 * kPi * freqs[0] * t + 0.2);
            h += 0.012 * std::sin(2.0 * kPi * freqs[1] * t + 0.7);
            h += 0.006 * std::sin(2.0 * kPi * freqs[2] * t + 1.1);
            input.ch[c][i] += (c == 0 ? 1.0 : 0.8) * h;
        }
    }
    std::vector<dsp::DehumSectionPreflight> sections;
    for (const double f : freqs) {
        dsp::DehumSectionPreflight s{};
        s.shape = dsp::EqFilterType::NOTCH;
        s.frequency_hz = f;
        s.q = 30.0;
        s.depth_db.reset();
        s.enabled = true;
        sections.push_back(s);
    }
    const dsp::DehumT1Geometry region{static_cast<std::int64_t>(frames), 0,
        static_cast<std::int64_t>(frames), 0, 0};
    auto inSpans = spans(input);
    auto rendered = dspi::dehum_reference_crop(span_of(inSpans), fs, dsp::EqRouting::STEREO,
        std::span<const dsp::DehumSectionPreflight>(sections.data(), sections.size()),
        region, 0, static_cast<std::int64_t>(frames));
    require(rendered && rendered->size() == channels, "dehum_reference_crop rejected");
    Audio output = make_audio(fs, channels, frames);
    for (std::size_t c = 0; c < channels; ++c) output.ch[c] = (*rendered)[c];
    require(finite_audio(output), "dehum output not finite");
    const std::size_t fftSize = 32768;
    std::vector<double> requested{hum_freq};
    const auto obsBefore = an::observe_dehum_h1(std::span<const double>(input.ch[0].data(), frames),
        0, fs, fftSize, std::span<const double>(requested));
    const auto obsAfter = an::observe_dehum_h1(std::span<const double>(output.ch[0].data(), frames),
        0, fs, fftSize, std::span<const double>(requested));
    require(obsBefore.has_value() && obsAfter.has_value(), "observe_dehum_h1 failed");
    auto maxPsd = [](const an::DehumH1Observation& obs) {
        double m = 0.0;
        for (const auto& b : obs.bins) m = std::max(m, b.one_sided_psd);
        return m;
    };
    const double before = maxPsd(*obsBefore);
    const double after = maxPsd(*obsAfter);
    const double errBefore = rms_diff(input, clean);
    const double errAfter = rms_diff(output, clean);
    const bool ok = std::isfinite(before) && std::isfinite(after) && after < before && errAfter < errBefore;
    CheckResult r;
    r.module = "Dehum";
    r.fixture_id = "local_dry_dehum_hum_notch";
    r.status = ok ? "PASS" : "FAIL";
    r.path_scope = "private_reference_candidate";
    r.productive_path = "PRIVATE_REFERENCE_NOT_PRODUCT_ADMITTED";
    r.metric_name = "h1_line_psd";
    r.metric_before = before;
    r.metric_after = after;
    r.detail = ok ? "dehum_reference_crop reduced hum line PSD and waveform error; observe_dehum_h1 finite"
                  : "Dehum hum-line or error reduction invariant failed";
    r.output_digest = digest(output);
    r.seed = seed; r.fs = fs; r.channels = channels; r.frames = frames;
    r.elapsed_ms = elapsed_ms(t0);
    return r;
}

CheckResult fixture_noise(bool dehiss, double fs, std::uint64_t seed)
{
    const auto t0 = std::chrono::steady_clock::now();
    const std::size_t frames = 16384;
    const std::size_t lead = 2048;
    constexpr std::int64_t window = 256;
    Audio clean = make_audio(fs, 1, frames);
    clean.ch[0] = synth_music(fs, frames, seed + 31, 0.4);
    for (std::size_t i = 0; i < lead; ++i) clean.ch[0][i] = 0.0;
    for (std::size_t i = lead; i < lead + 128; ++i) {
        const double w = 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i - lead) / 128.0);
        clean.ch[0][i] *= w;
    }
    Audio input = clean;
    Rng rng(seed + 77);
    std::vector<double> noise(frames, 0.0);
    if (!dehiss) {
        for (double& v : noise) v = rng.normal();
        double ss = 0.0;
        for (const double v : noise) ss += v * v;
        const double s = 0.02 / std::sqrt(ss / static_cast<double>(frames));
        for (double& v : noise) v *= s;
    } else {
        double lp = 0.0;
        for (double& v : noise) {
            const double white = rng.normal();
            const double hp = white - lp;
            lp = 0.7 * lp + 0.3 * white;
            v = hp;
        }
        double ss = 0.0;
        for (const double v : noise) ss += v * v;
        const double s = 0.03 / std::sqrt(ss / static_cast<double>(frames));
        for (double& v : noise) v *= s;
    }
    for (std::size_t i = 0; i < frames; ++i) input.ch[0][i] += noise[i];
    std::vector<std::int64_t> starts;
    for (std::int64_t s = 0; s + window <= static_cast<std::int64_t>(lead); s += window) starts.push_back(s);
    require(!starts.empty(), "noise profile starts empty");
    auto inSpans = spans(input);
    auto profile = dspi::noise_reference_profile(span_of(inSpans), fs, window, 0,
        static_cast<std::int64_t>(lead), std::span<const std::int64_t>(starts.data(), starts.size()), window);
    require(profile.has_value(), "noise_reference_profile rejected");
    std::optional<dspi::NoiseReferenceBand> band;
    if (dehiss) band = dspi::NoiseReferenceBand{4000.0, 12000.0};
    auto rendered = dspi::noise_reference_crop(span_of(inSpans), fs, window,
        std::span<const double>(*profile), dehiss ? 0.1 : 0.05, band, 0,
        static_cast<std::int64_t>(frames), window);
    require(rendered && rendered->size() == 1U, "noise_reference_crop rejected");
    Audio output = make_audio(fs, 1, frames);
    output.ch[0] = (*rendered)[0];
    require(finite_audio(output), "noise output not finite");
    const double before = rms_diff(input, clean);
    const double after = rms_diff(output, clean);
    const bool ok = before > 0.0 && after < before;
    CheckResult r;
    r.module = dehiss ? "Dehiss" : "Denoise";
    r.fixture_id = dehiss ? "local_dry_dehiss_hf_band" : "local_dry_denoise_white";
    r.status = ok ? "PASS" : "FAIL";
    r.path_scope = "private_reference_candidate";
    r.productive_path = "PRIVATE_REFERENCE_NOT_PRODUCT_ADMITTED";
    r.metric_name = "error_rms_full";
    r.metric_before = before;
    r.metric_after = after;
    r.detail = ok ? "actual noise_reference_profile+crop reduced error RMS on deterministic fixture"
                  : "noise reference error reduction invariant failed";
    r.output_digest = digest(output);
    r.seed = seed; r.fs = fs; r.channels = 1; r.frames = frames;
    r.elapsed_ms = elapsed_ms(t0);
    return r;
}

CheckResult fixture_impulse(bool decrackle, double fs, std::uint64_t seed)
{
    const auto t0 = std::chrono::steady_clock::now();
    const std::size_t frames = 8192;
    Audio clean = make_audio(fs, 1, frames);
    clean.ch[0] = synth_tonal(fs, frames, 0.4);
    Audio input = clean;
    std::vector<dspi::ImpulseReferenceRecord> records;
    std::vector<std::uint8_t> selected;
    std::vector<std::pair<std::size_t, std::size_t>> regions;
    if (!decrackle) {
        const std::size_t pos = 1500;
        input.ch[0][pos] += 0.8;
        records.push_back(dspi::ImpulseReferenceRecord{0, static_cast<std::int64_t>(pos), static_cast<std::int64_t>(pos + 1)});
        selected.push_back(1U);
        regions.emplace_back(pos, pos + 1);
    } else {
        const std::array<std::size_t, 3> positions{1200, 1480, 1830};
        for (std::size_t k = 0; k < positions.size(); ++k) {
            const std::size_t pos = positions[k];
            const double amp = k % 2 == 0 ? 0.22 : -0.18;
            input.ch[0][pos] += amp;
            records.push_back(dspi::ImpulseReferenceRecord{0, static_cast<std::int64_t>(pos), static_cast<std::int64_t>(pos + 1)});
            selected.push_back(1U);
            regions.emplace_back(pos, pos + 1);
        }
    }
    std::vector<dspi::ImpulseReferenceDomain> domains{
        dspi::ImpulseReferenceDomain{0, 0, static_cast<std::int64_t>(frames)}};
    const dspi::ImpulseReferenceParameters params{4, 64, 8, 8, 32, 1.0e-4, 1.0e-10, 8192, 131072, false};
    auto inSpans = spans(input);
    auto rendered = dspi::impulse_reference_crop(span_of(inSpans), fs, records, domains,
        std::span<const std::uint8_t>(selected), params, 0, static_cast<std::int64_t>(frames));
    require(rendered && rendered->size() == 1U, "impulse_reference_crop rejected");
    Audio output = make_audio(fs, 1, frames);
    output.ch[0] = (*rendered)[0];
    require(finite_audio(output), "impulse output not finite");
    bool outsideExact = true;
    for (std::size_t i = 0; i < frames; ++i) {
        bool inside = false;
        for (const auto& r : regions) if (i >= r.first && i < r.second) { inside = true; break; }
        if (!inside && !bit_equal(input.ch[0][i], output.ch[0][i])) { outsideExact = false; break; }
    }
    const double before = rms_region_diff(input, clean, regions);
    const double after = rms_region_diff(output, clean, regions);
    const bool ok = outsideExact && before > 0.0 && after < before;
    CheckResult r;
    r.module = decrackle ? "Decrackle" : "Declick";
    r.fixture_id = decrackle ? "local_dry_decrackle_train" : "local_dry_declick_single";
    r.status = ok ? "PASS" : "FAIL";
    r.path_scope = "private_reference_candidate";
    r.productive_path = "PRIVATE_REFERENCE_NOT_PRODUCT_ADMITTED";
    r.metric_name = "region_error_rms";
    r.metric_before = before;
    r.metric_after = after;
    r.detail = ok ? "actual impulse_reference_crop reduced selected-region error; outside region bit-exact"
                  : "impulse region reduction or outside-region bit-exact invariant failed";
    r.output_digest = digest(output);
    r.seed = seed; r.fs = fs; r.channels = 1; r.frames = frames;
    r.elapsed_ms = elapsed_ms(t0);
    return r;
}

double reduced_mask_rms(const Audio& a, const Audio& clean, const std::vector<bool>& mask)
{
    double ss = 0.0;
    std::size_t count = 0;
    for (std::size_t i = 0; i < mask.size(); ++i) {
        if (!mask[i]) continue;
        for (std::size_t c = 0; c < a.channels(); ++c) {
            const double d = a.ch[c][i] - clean.ch[c][i];
            ss += d * d;
            ++count;
        }
    }
    return count ? std::sqrt(ss / static_cast<double>(count)) : 0.0;
}

std::optional<double> bench_cos64(double theta) noexcept
{
    if (!std::isfinite(theta)) return std::nullopt;
    const double v = std::cos(theta);
    return std::isfinite(v) ? std::optional<double>(v) : std::nullopt;
}

CheckResult fixture_declip(double fs, std::uint64_t seed)
{
    const auto t0 = std::chrono::steady_clock::now();
    const std::size_t frames = 4096;
    const double rail = 1.0;
    Audio clean = make_audio(fs, 1, frames);
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / fs;
        clean.ch[0][i] = std::sin(2.0 * kPi * 2000.0 * t + 0.3);
    }
    double peak = 0.0;
    for (const double v : clean.ch[0]) peak = std::max(peak, std::abs(v));
    for (double& v : clean.ch[0]) v *= 1.2 / peak;
    Audio input = clean;
    for (double& v : input.ch[0]) {
        if (v > rail) v = rail;
        else if (v < -rail) v = -rail;
    }
    std::vector<dsp::DeclipH10Region> regions;
    for (std::size_t i = 0; i < frames;) {
        const bool pos = input.ch[0][i] >= rail && clean.ch[0][i] > rail;
        const bool neg = input.ch[0][i] <= -rail && clean.ch[0][i] < -rail;
        if (!pos && !neg) { ++i; continue; }
        const std::size_t begin = i;
        while (i < frames) {
            const bool p2 = input.ch[0][i] >= rail && clean.ch[0][i] > rail;
            const bool n2 = input.ch[0][i] <= -rail && clean.ch[0][i] < -rail;
            if ((pos && !p2) || (neg && !n2)) break;
            ++i;
        }
        regions.push_back(dsp::DeclipH10Region{0, static_cast<std::int64_t>(begin),
            static_cast<std::int64_t>(i), pos ? dsp::DeclipH10Polarity::positive : dsp::DeclipH10Polarity::negative});
    }
    require(!regions.empty(), "declip fixture produced no clipped regions");
    require(dsp::DeclipH10GeometryIndex::build(static_cast<std::int64_t>(frames), 1, regions).has_value(),
        "declip geometry rejected");
    require(dspi::declip_reference_rn_environment(), "declip RN environment unavailable");
    using Gate = dspi::DeclipEvidenceGate;
    dspi::DeclipPrerequisiteInput pre{};
    pre.preflight.fill(Gate::pass);
    pre.authorization = pre.duration = pre.policy = pre.independent_evidence = pre.policy_assessment = Gate::pass;
    const dspi::DeclipPostfitPremises review{true, true, true, false, true, true, true,
        Gate::pass, Gate::pass, Gate::pass, Gate::pass, Gate::pass,
        dspi::DeclipPostfitRisk::bounded, Gate::pass, false, true};
    const dspi::DeclipEvidencePremises evPrem{Gate::pass, Gate::pass, Gate::pass, Gate::pass, Gate::pass};
    const dspi::DeclipPrivateBurgSpec burg{0.25, 0.0, 1.0, &bench_cos64};
    const dspi::DeclipPrivateFallbackSpec fallback{2.0, 4.0};
    Audio work = input;
    std::vector<bool> changedMask(frames, false);
    std::vector<std::pair<std::size_t, std::size_t>> repairedRegions;
    std::size_t repaired = 0;
    for (std::size_t idx = 0; idx < regions.size(); ++idx) {
        const auto r = regions[idx];
        const std::size_t n = static_cast<std::size_t>(r.end - r.begin);
        const std::size_t a = static_cast<std::size_t>(r.begin);
        std::vector<dspi::DeclipEvidenceInterval> latent;
        std::vector<double> radii(n, 0.0);
        latent.reserve(n);
        for (std::size_t j = 0; j < n; ++j) {
            const double mag = std::abs(clean.ch[0][a + j]);
            latent.push_back(dspi::DeclipEvidenceInterval{mag, mag});
        }
        auto tapSpans = spans(work);
        const dspi::DeclipPrivateHermiteSpec spec{regions, idx, 64, 4, 2, 128,
            dspi::DeclipReferenceInterval{a, static_cast<std::size_t>(r.end)},
            100.0, 2.0, 4.0, latent, radii, dspi::DeclipEvidenceInterval{rail, rail},
            evPrem, pre, {1.0, 1.0, 1.0}, review, 128,
            2U * 1U * frames, regions.size()};
        auto cand = dspi::declip_private_burg_or_hermite_candidate(span_of(tapSpans),
            static_cast<std::uint64_t>(fs), spec, burg, fallback);
        if (!cand) continue;
        require(cand->pcm.size() == 1U && cand->pcm[0].size() == frames, "declip candidate pcm mismatch");
        const auto previous = work;
        work.ch[0] = cand->pcm[0];
        bool localOnly = true;
        for (std::size_t i = 0; i < frames; ++i) {
            if (!bit_equal(previous.ch[0][i], work.ch[0][i]) &&
                !(i >= a && i < static_cast<std::size_t>(r.end))) {
                localOnly = false;
                break;
            }
        }
        require(localOnly, "declip candidate modified samples outside selected region");
        for (std::size_t i = a; i < static_cast<std::size_t>(r.end); ++i) changedMask[i] = true;
        repairedRegions.emplace_back(a, static_cast<std::size_t>(r.end));
        ++repaired;
    }
    require(finite_audio(work), "declip output not finite");
    bool outsideExact = true;
    for (std::size_t i = 0; i < frames; ++i) {
        if (!changedMask[i] && !bit_equal(input.ch[0][i], work.ch[0][i])) { outsideExact = false; break; }
    }
    const double before = reduced_mask_rms(input, clean, changedMask);
    const double after = reduced_mask_rms(work, clean, changedMask);
    const bool ok = repaired > 0 && outsideExact && before > 0.0 && after < before;
    CheckResult r;
    r.module = "Declip";
    r.fixture_id = "local_dry_declip_short_plateau_sine2000";
    r.status = ok ? "PASS" : "FAIL";
    r.path_scope = "private_reference_candidate";
    r.productive_path = "PRIVATE_REFERENCE_NOT_PRODUCT_ADMITTED";
    r.metric_name = "repaired_region_error_rms";
    r.metric_before = before;
    r.metric_after = after;
    r.detail = "regions=" + std::to_string(regions.size()) + " repaired=" + std::to_string(repaired) +
        (ok ? "; actual private Burg/Hermite candidate reduced error; outside region bit-exact"
            : "; declip repair/guard invariant failed");
    r.output_digest = digest(work);
    r.seed = seed; r.fs = fs; r.channels = 1; r.frames = frames;
    r.elapsed_ms = elapsed_ms(t0);
    return r;
}

struct Cli {
    std::string mode = "standard";
    std::filesystem::path outputDir;
    std::uint64_t seed = 709;
};

Cli parse_cli(int argc, char** argv)
{
    Cli c;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--mode" && i + 1 < argc) c.mode = argv[++i];
        else if (a == "--output-dir" && i + 1 < argc) c.outputDir = argv[++i];
        else if (a == "--seed" && i + 1 < argc) c.seed = std::strtoull(argv[++i], nullptr, 10);
        else fail("unknown argument: " + a);
    }
    if (c.mode != "standard" && c.mode != "extended") fail("mode must be standard or extended");
    if (c.outputDir.empty()) fail("--output-dir is required");
    return c;
}

std::string status_counts_json(const std::vector<CheckResult>& rows)
{
    std::array<const char*, 5> names{"PASS", "FAIL", "BYPASS", "SKIP", "UNAVAILABLE"};
    std::ostringstream ss;
    ss << "{";
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i) ss << ",";
        std::size_t count = 0;
        for (const auto& r : rows) if (r.status == names[i]) ++count;
        ss << "\"" << names[i] << "\":" << count;
    }
    ss << "}";
    return ss.str();
}

} // namespace

int main(int argc, char** argv)
{
    try {
        const Cli cli = parse_cli(argc, argv);
        std::error_code ec;
        std::filesystem::create_directories(cli.outputDir, ec);
        if (ec) {
            std::cerr << "cannot create output directory: " << ec.message() << "\n";
            return 2;
        }
        bool injectFailure = false;
#if defined(_MSC_VER)
        char* injectValue = nullptr;
        std::size_t injectLength = 0;
        if (_dupenv_s(&injectValue, &injectLength, "RGSML_AH_LOCAL_DRY_INJECT_FAILURE") == 0 && injectValue != nullptr) {
            injectFailure = true;
            std::free(injectValue);
        }
#else
        injectFailure = std::getenv("RGSML_AH_LOCAL_DRY_INJECT_FAILURE") != nullptr;
#endif
        std::vector<CheckResult> rows;
        auto add = [&](CheckResult r) {
            if (injectFailure && r.module == "DC Offset" && r.status == "PASS") {
                r.status = "FAIL";
                r.detail += " | controlled failure injected by RGSML_AH_LOCAL_DRY_INJECT_FAILURE";
            }
            rows.push_back(std::move(r));
        };

        const double baseFs = 48000.0;
        add(fixture_dc(false, baseFs, cli.seed));
        add(fixture_dc(true, baseFs, cli.seed));
        add(fixture_dehum(baseFs, cli.seed, 50.0, 1));
        add(fixture_noise(false, baseFs, cli.seed));
        add(fixture_noise(true, baseFs, cli.seed));
        add(fixture_impulse(false, baseFs, cli.seed));
        add(fixture_impulse(true, baseFs, cli.seed));
        add(fixture_declip(baseFs, cli.seed));

        if (cli.mode == "extended") {
            const auto baseRows = rows;
            add(fixture_dc(false, 44100.0, cli.seed + 1));
            add(fixture_dc(false, 96000.0, cli.seed + 2));
            add(fixture_dehum(44100.0, cli.seed + 3, 60.0, 1));
            add(fixture_dehum(96000.0, cli.seed + 4, 50.0, 2));
            add(fixture_noise(false, 44100.0, cli.seed + 5));
            add(fixture_noise(true, 96000.0, cli.seed + 6));
            add(fixture_impulse(false, 44100.0, cli.seed + 7));
            add(fixture_impulse(true, 96000.0, cli.seed + 8));
            add(fixture_declip(44100.0, cli.seed + 9));
            for (const auto& b : baseRows) {
                if (b.status == "FAIL" || b.status == "UNAVAILABLE") {
                    auto repeat = b;
                    repeat.fixture_id = b.fixture_id + "_repeat";
                    repeat.detail += " | repeat of failed fixture";
                    rows.push_back(std::move(repeat));
                    continue;
                }
                CheckResult again;
                if (b.module == "DC Offset") {
                    const bool bypass = b.fixture_id.find("bypass") != std::string::npos;
                    again = fixture_dc(bypass, b.fs, b.seed);
                } else if (b.module == "Dehum") {
                    again = fixture_dehum(b.fs, b.seed, 50.0, b.channels == 2 ? 2 : 1);
                } else if (b.module == "Denoise") {
                    again = fixture_noise(false, b.fs, b.seed);
                } else if (b.module == "Dehiss") {
                    again = fixture_noise(true, b.fs, b.seed);
                } else if (b.module == "Declick") {
                    again = fixture_impulse(false, b.fs, b.seed);
                } else if (b.module == "Decrackle") {
                    again = fixture_impulse(true, b.fs, b.seed);
                } else if (b.module == "Declip") {
                    again = fixture_declip(b.fs, b.seed);
                }
                auto repeat = again;
                repeat.fixture_id = b.fixture_id + "_repeat";
                if (again.status != b.status || again.output_digest != b.output_digest) {
                    repeat.status = "FAIL";
                    repeat.detail += " | deterministic repeat mismatch";
                } else {
                    repeat.detail += " | deterministic repeat identical";
                }
                if (injectFailure && repeat.module == "DC Offset" && repeat.status == "PASS") {
                    repeat.status = "FAIL";
                    repeat.detail += " | controlled failure injected by RGSML_AH_LOCAL_DRY_INJECT_FAILURE";
                }
                rows.push_back(std::move(repeat));
            }
        }

        const std::filesystem::path csvPath = cli.outputDir / "local_dry_results.csv";
        const std::filesystem::path jsonPath = cli.outputDir / "local_dry_summary.json";
        const std::filesystem::path reportPath = cli.outputDir / "local_dry_report.txt";
        std::ofstream csv(csvPath, std::ios::binary);
        if (!csv) { std::cerr << "cannot open csv output\n"; return 2; }
        csv << "module,fixture_id,status,path_scope,productive_path,seed,sample_rate_hz,channels,frames,"
               "metric_name,metric_before,metric_after,metric_improvement_db,output_digest,detail,elapsed_ms\n";
        for (const auto& r : rows) {
            const double imp = std::isfinite(r.metric_before) && std::isfinite(r.metric_after) &&
                r.metric_before > 0.0 && r.metric_after > 0.0 ? db(r.metric_before) - db(r.metric_after) : 0.0;
            csv << csv_escape(r.module) << ',' << csv_escape(r.fixture_id) << ',' << csv_escape(r.status) << ','
                << csv_escape(r.path_scope) << ',' << csv_escape(r.productive_path) << ','
                << r.seed << ',' << fmt_num(r.fs) << ',' << r.channels << ',' << r.frames << ','
                << csv_escape(r.metric_name) << ',' << fmt_num(r.metric_before) << ','
                << fmt_num(r.metric_after) << ',' << fmt_num(imp) << ',' << hex64(r.output_digest) << ','
                << csv_escape(r.detail) << ',' << r.elapsed_ms << '\n';
        }
        csv.flush();
        if (!csv) { std::cerr << "csv write failed\n"; return 2; }

        const std::array<const char*, 7> requiredModules{
            "DC Offset", "Dehum", "Dehiss", "Declick", "Decrackle", "Denoise", "Declip"};
        std::size_t pass = 0, fail = 0, bypass = 0, unavailable = 0, skipped = 0;
        std::vector<std::string> missingModules;
        for (const char* module : requiredModules) {
            bool covered = false;
            for (const auto& r : rows) {
                if (r.module != module) continue;
                covered = true;
                if (r.status == "FAIL") ++fail;
                else if (r.status == "PASS") ++pass;
                else if (r.status == "BYPASS") ++bypass;
                else if (r.status == "UNAVAILABLE") ++unavailable;
                else if (r.status == "SKIP") ++skipped;
            }
            if (!covered) missingModules.emplace_back(module);
        }
        int exitCode = 0;
        if (fail > 0) exitCode = 1;
        else if (unavailable > 0 || !missingModules.empty() || pass == 0) exitCode = 2;
        const std::string overall = exitCode == 0 ? "PASS" : (exitCode == 1 ? "FAIL" : "UNAVAILABLE");

        {
            std::ofstream js(jsonPath, std::ios::binary);
            if (!js) { std::cerr << "cannot open json output\n"; return 2; }
            js << "{\n";
            js << "  \"schema\": \"AH_LOCAL_DRY_M04_V1\",\n";
            js << "  \"qualification\": \"NONFQ\",\n";
            js << "  \"mode\": \"" << json_escape(cli.mode) << "\",\n";
            js << "  \"seed\": " << cli.seed << ",\n";
            js << "  \"overall_status\": \"" << overall << "\",\n";
            js << "  \"exit_code\": " << exitCode << ",\n";
            js << "  \"status_counts\": " << status_counts_json(rows) << ",\n";
            js << "  \"required_modules\": [";
            for (std::size_t i = 0; i < requiredModules.size(); ++i) {
                if (i) js << ",";
                js << "\"" << requiredModules[i] << "\"";
            }
            js << "],\n";
            js << "  \"missing_modules\": [";
            for (std::size_t i = 0; i < missingModules.size(); ++i) {
                if (i) js << ",";
                js << "\"" << json_escape(missingModules[i]) << "\"";
            }
            js << "],\n";
            js << "  \"checks\": [\n";
            for (std::size_t i = 0; i < rows.size(); ++i) {
                const auto& r = rows[i];
                js << "    {\"module\":\"" << json_escape(r.module)
                   << "\",\"fixture_id\":\"" << json_escape(r.fixture_id)
                   << "\",\"status\":\"" << r.status
                   << "\",\"path_scope\":\"" << json_escape(r.path_scope)
                   << "\",\"productive_path\":\"" << json_escape(r.productive_path)
                   << "\",\"metric_name\":\"" << json_escape(r.metric_name)
                   << "\",\"metric_before\":" << (std::isfinite(r.metric_before) ? fmt_num(r.metric_before) : "null")
                   << ",\"metric_after\":" << (std::isfinite(r.metric_after) ? fmt_num(r.metric_after) : "null")
                   << ",\"output_digest\":\"" << hex64(r.output_digest)
                   << "\",\"detail\":\"" << json_escape(r.detail) << "\"}";
                if (i + 1 < rows.size()) js << ",";
                js << "\n";
            }
            js << "  ]\n}\n";
            js.flush();
            if (!js) { std::cerr << "json write failed\n"; return 2; }
        }
        {
            std::ofstream rp(reportPath, std::ios::binary);
            if (!rp) { std::cerr << "cannot open report output\n"; return 2; }
            rp << "AutoHeal M04 Local Dry deterministic fixture report (NON-FQ)\n";
            rp << "mode=" << cli.mode << " seed=" << cli.seed << " overall=" << overall
               << " exit_code=" << exitCode << "\n";
            rp << "PASS=" << pass << " BYPASS=" << bypass << " FAIL=" << fail
               << " SKIP=" << skipped << " UNAVAILABLE=" << unavailable << "\n";
            rp << "productive admission: NOT CLAIMED; private reference paths are not Product admission\n";
            for (const auto& r : rows) {
                rp << std::left << std::setw(10) << r.module << " " << std::setw(9) << r.status
                   << " " << std::setw(34) << r.fixture_id << " " << r.path_scope << " | "
                   << r.metric_name << "=" << fmt_num(r.metric_before) << "->" << fmt_num(r.metric_after)
                   << " | digest=" << hex64(r.output_digest) << " | " << r.elapsed_ms << "ms | "
                   << r.detail << "\n";
            }
            rp.flush();
            if (!rp) { std::cerr << "report write failed\n"; return 2; }
        }
        std::cout << "AH_LOCAL_DRY mode=" << cli.mode << " overall=" << overall
                  << " exit_code=" << exitCode << " checks=" << rows.size()
                  << " PASS=" << pass << " BYPASS=" << bypass << " FAIL=" << fail
                  << " UNAVAILABLE=" << unavailable << "\n";
        return exitCode;
    } catch (const std::exception& e) {
        std::cerr << "AH_LOCAL_DRY_FATAL=" << e.what() << "\n";
        return 2;
    }
}
