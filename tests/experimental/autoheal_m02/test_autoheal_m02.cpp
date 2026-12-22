#include <rgsml/analysis/dehum_h1.hpp>
#include "m02_dense_fixture.hpp"
#include "m02_invariants.hpp"
#include "../autoheal_m03/src/candidates.hpp"
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/audio_format.hpp>
#include <rgsml/core/frame_time.hpp>
#include <rgsml/dsp/dc_correction.hpp>
#include <rgsml/dsp/dc_observation.hpp>
#include <rgsml/dsp/dehum_p1_p3_preflight.hpp>
#include <rgsml/dsp/dehum_t1_geometry.hpp>
#include <rgsml/dsp/declip_h10_geometry.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include "../autoheal_common/clip_audit.hpp"

#include "dsp/src/internal/dehum_reference_kernel.hpp"
#include "dsp/src/internal/noise_reference_kernel.hpp"
#include "dsp/src/internal/noise_reference_bank.hpp"
#include "dsp/src/internal/noise_reference_transfer.hpp"
#include "dsp/src/internal/impulse_reference_kernel.hpp"
#include "dsp/src/internal/declip_private_hermite_candidate.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numbers>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#if defined(_MSC_VER)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <crtdbg.h>
#include <cstdio>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#endif

namespace au = rgsml::audio;
namespace core = rgsml::core;
namespace dsp = rgsml::dsp;
namespace dspi = rgsml::dsp::internal;
namespace an = rgsml::analysis;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kTruePi = std::numbers::pi;

[[noreturn]] void fail(const std::string& message)
{
    throw std::runtime_error(message);
}

void require(bool condition, const std::string& message)
{
    if (!condition) {
        fail(message);
    }
}

struct Rng {
    std::mt19937_64 engine;
    explicit Rng(std::uint64_t seed) : engine(seed) {}
    double uniform() { return std::uniform_real_distribution<double>(0.0, 1.0)(engine); }
    double normal()
    {
        const double u1 = std::max(uniform(), 1.0e-300);
        const double u2 = uniform();
        return std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * kTruePi * u2);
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

Audio clone_audio(const Audio& in) { return in; }

std::vector<std::span<const double>> const_spans(const Audio& a)
{
    std::vector<std::span<const double>> out;
    out.reserve(a.ch.size());
    for (const auto& plane : a.ch) {
        out.emplace_back(plane);
    }
    return out;
}

std::vector<std::span<const double>> const_spans(const std::vector<std::vector<double>>& planes)
{
    std::vector<std::span<const double>> out;
    out.reserve(planes.size());
    for (const auto& plane : planes) {
        out.emplace_back(plane);
    }
    return out;
}

std::span<const std::span<const double>> spans_of(const std::vector<std::span<const double>>& s)
{
    return std::span<const std::span<const double>>(s.data(), s.size());
}

bool bit_equal(double a, double b)
{
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

bool all_finite(const Audio& a)
{
    for (const auto& plane : a.ch) {
        for (const double v : plane) {
            if (!std::isfinite(v)) {
                return false;
            }
        }
    }
    return true;
}

void center_vector(std::vector<double>& x)
{
    if (x.empty()) {
        return;
    }
    double sum = 0.0;
    for (const double v : x) {
        sum += v;
    }
    const double mean = sum / static_cast<double>(x.size());
    for (double& v : x) {
        v -= mean;
    }
}

void normalize_peak(std::vector<double>& x, double peak)
{
    double m = 0.0;
    for (const double v : x) {
        m = std::max(m, std::abs(v));
    }
    if (m <= 0.0) {
        return;
    }
    const double scale = peak / m;
    for (double& v : x) {
        v *= scale;
    }
}

void normalize_rms(std::vector<double>& x, double target)
{
    double ss = 0.0;
    for (const double v : x) {
        ss += v * v;
    }
    const double rms = std::sqrt(ss / static_cast<double>(x.size()));
    if (!(rms > 0.0)) {
        return;
    }
    const double scale = target / rms;
    for (double& v : x) {
        v *= scale;
    }
}

void apply_quiet_lead(std::vector<double>& x, std::size_t lead, std::size_t ramp)
{
    const std::size_t n = x.size();
    const std::size_t quiet = std::min(lead, n);
    for (std::size_t i = 0; i < quiet; ++i) {
        x[i] = 0.0;
    }
    const std::size_t end = std::min(n, lead + ramp);
    for (std::size_t i = lead; i < end; ++i) {
        const double t = static_cast<double>(i - lead) / static_cast<double>(std::max<std::size_t>(ramp, 1U));
        const double w = 0.5 - 0.5 * std::cos(kTruePi * t);
        x[i] *= w;
    }
}

std::vector<double> synth_music(double fs, std::size_t n, std::uint64_t seed, double amp, bool bright)
{
    Rng rng(seed);
    std::vector<double> x(n, 0.0);
    const std::array<double, 6> base{110.0, 164.8138, 220.0, 329.6276, 440.0, 659.2551};
    const std::array<double, 3> high{2637.02, 3520.0, 5274.04};
    auto add_partial = [&](double freq, double level, double rate, double phase) {
        const double detune = 1.0 + 0.003 * (rng.uniform() * 2.0 - 1.0);
        const double f = freq * detune;
        for (std::size_t i = 0; i < n; ++i) {
            const double t = static_cast<double>(i) / fs;
            const double env = 0.55 + 0.45 * std::sin(2.0 * kTruePi * rate * t + phase);
            x[i] += level * env * std::sin(2.0 * kTruePi * f * t + phase * 0.73);
        }
    };
    for (const double f : base) {
        add_partial(f, 0.15 + 0.05 * rng.uniform(), 0.6 + 1.1 * rng.uniform(), 0.9 * rng.uniform());
    }
    if (bright) {
        for (const double f : high) {
            add_partial(f, 0.05 + 0.03 * rng.uniform(), 1.5 + 2.0 * rng.uniform(), 1.3 * rng.uniform());
        }
    }
    center_vector(x);
    normalize_peak(x, amp);
    return x;
}

std::vector<double> synth_percussive(double fs, std::size_t n, std::uint64_t seed, double amp,
    std::vector<std::size_t>* attack_frames)
{
    Rng rng(seed);
    std::vector<double> x(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / fs;
        x[i] = 0.10 * std::sin(2.0 * kTruePi * 82.0 * t) + 0.06 * std::sin(2.0 * kTruePi * 164.0 * t + 0.4);
    }
    const std::array<std::size_t, 8> bursts{256, 768, 1280, 1792, 2304, 2816, 3328, 3840};
    for (const std::size_t pos : bursts) {
        if (pos + 8 >= n) {
            continue;
        }
        const std::size_t len = std::min<std::size_t>(128U, n - pos);
        std::size_t best = pos;
        double bestAbs = 0.0;
        for (std::size_t j = 0; j < len; ++j) {
            const double env = std::exp(-static_cast<double>(j) / 18.0);
            const double kick = 0.42 * env * std::sin(2.0 * kTruePi * 95.0 * static_cast<double>(j) / fs);
            const double raw = rng.normal();
            const double snare = 0.30 * env * raw;
            x[pos + j] += kick + snare;
        }
        for (std::size_t j = 0; j < std::min<std::size_t>(16U, len); ++j) {
            const double a = std::abs(x[pos + j]);
            if (a > bestAbs) {
                bestAbs = a;
                best = pos + j;
            }
        }
        if (attack_frames) {
            attack_frames->push_back(best);
        }
    }
    center_vector(x);
    normalize_peak(x, amp);
    return x;
}

std::vector<double> white_noise(std::size_t n, double rms_amp, Rng& rng)
{
    std::vector<double> x(n, 0.0);
    for (double& v : x) {
        v = rms_amp * rng.normal();
    }
    return x;
}

std::vector<double> colored_noise(std::size_t n, double rms_amp, Rng& rng)
{
    std::vector<double> x(n, 0.0);
    double y = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        y = 0.985 * y + 0.015 * rng.normal();
        x[i] = y;
    }
    normalize_rms(x, rms_amp);
    return x;
}

std::vector<double> hf_noise(std::size_t n, double rms_amp, Rng& rng)
{
    std::vector<double> raw(n, 0.0);
    for (double& v : raw) {
        v = rng.normal();
    }
    std::vector<double> x(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double a = raw[i];
        const double b = i >= 1 ? raw[i - 1] : 0.0;
        const double c = i >= 2 ? raw[i - 2] : 0.0;
        x[i] = a - 2.0 * b + c;
    }
    normalize_rms(x, rms_amp);
    return x;
}

std::vector<double> two_tone(double fs, std::size_t n, double f1, double f2, double p1, double p2, double peak)
{
    std::vector<double> x(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / fs;
        x[i] = 0.6 * std::sin(2.0 * kTruePi * f1 * t + p1) +
            0.4 * std::sin(2.0 * kTruePi * f2 * t + p2);
    }
    normalize_peak(x, peak);
    return x;
}

std::vector<double> make_hum(std::size_t n, double fs, const std::vector<double>& freqs,
    const std::vector<double>& amps, const std::vector<double>& phases, bool drift)
{
    std::vector<double> x(n, 0.0);
    for (std::size_t k = 0; k < freqs.size(); ++k) {
        const double f = freqs[k];
        const double amp = k < amps.size() ? amps[k] : amps.back();
        const double ph0 = k < phases.size() ? phases[k] : 0.0;
        if (drift) {
            double phase = ph0;
            for (std::size_t i = 0; i < n; ++i) {
                const double t = static_cast<double>(i) / fs;
                const double fi = f * (1.0 + 0.005 * std::sin(2.0 * kTruePi * 0.35 * t));
                phase += 2.0 * kTruePi * fi / fs;
                x[i] += amp * std::sin(phase);
            }
        } else {
            for (std::size_t i = 0; i < n; ++i) {
                const double t = static_cast<double>(i) / fs;
                x[i] += amp * std::sin(2.0 * kTruePi * f * t + ph0);
            }
        }
    }
    return x;
}

struct CommonMetricValues {
    std::optional<double> rms_before;
    std::optional<double> rms_after;
    std::optional<double> rms_reduction_db;
    std::optional<double> peak_before;
    std::optional<double> peak_after;
    std::optional<long long> clipping_introduced;
    std::optional<long long> legacy_over_unity_added_samples;
    std::optional<long long> clipping_preexisting_runs;
    std::optional<long long> clipping_dc_shifted_runs;
    std::optional<long long> clipping_reconstruction_runs;
    std::optional<long long> clipping_suspicious_runs;
    std::optional<long long> clipping_ambiguous_runs;
    std::optional<long long> clipping_reference_clipping_runs;
    std::optional<bool> bitexact_input;
    std::optional<bool> bitexact_outside;
    std::optional<double> outside_max_abs;
    std::optional<double> spectral_before;
    std::optional<double> spectral_after;
    std::optional<double> spectral_improvement_db;
};

std::optional<double> linear_to_db(double v, double multiplier)
{
    if (!std::isfinite(v) || !(v > 0.0)) {
        return std::nullopt;
    }
    const double d = multiplier * std::log10(v);
    if (!std::isfinite(d)) {
        return std::nullopt;
    }
    return d;
}

std::optional<double> improvement_db(std::optional<double> before_db, std::optional<double> after_db)
{
    if (!before_db || !after_db) {
        return std::nullopt;
    }
    const double v = *before_db - *after_db;
    if (!std::isfinite(v)) {
        return std::nullopt;
    }
    return v;
}

std::optional<double> rms_of_span(std::span<const double> s)
{
    if (s.empty()) {
        return std::nullopt;
    }
    double ss = 0.0;
    for (const double v : s) {
        if (!std::isfinite(v)) {
            return std::nullopt;
        }
        ss += v * v;
    }
    const double ms = ss / static_cast<double>(s.size());
    if (!std::isfinite(ms)) {
        return std::nullopt;
    }
    return std::sqrt(ms);
}

std::optional<double> rms_diff_opt(const Audio& a, const Audio& b)
{
    if (a.channels() != b.channels() || a.frames() != b.frames() || a.channels() == 0) {
        return std::nullopt;
    }
    double ss = 0.0;
    std::size_t count = 0;
    for (std::size_t c = 0; c < a.channels(); ++c) {
        for (std::size_t i = 0; i < a.frames(); ++i) {
            const double d = a.ch[c][i] - b.ch[c][i];
            if (!std::isfinite(d)) {
                return std::nullopt;
            }
            ss += d * d;
            ++count;
        }
    }
    if (count == 0) {
        return std::nullopt;
    }
    const double ms = ss / static_cast<double>(count);
    return std::sqrt(ms);
}

std::optional<double> peak_of(const Audio& a)
{
    double p = 0.0;
    for (const auto& plane : a.ch) {
        for (const double v : plane) {
            if (!std::isfinite(v)) {
                return std::nullopt;
            }
            p = std::max(p, std::abs(v));
        }
    }
    return p;
}

long long clipping_introduced_count(const Audio& before, const Audio& after)
{
    const auto result = rgsml::autoheal_experimental::clip_audit::evaluate(before.ch, after.ch);
    return result.introduced_samples;
}
auto clipping_audit_values(const Audio& before, const Audio& after,
    const Audio* reference = nullptr)
{
    return rgsml::autoheal_experimental::clip_audit::evaluate(before.ch, after.ch,
        reference ? &reference->ch : nullptr);
}

void verify_clipping_metric_contract()
{
    // Restored declip peaks above +1.0 are not clipping; a new flat-top run is.
    std::vector<std::vector<double>> clipped(1, std::vector<double>(512, 0.0));
    std::vector<std::vector<double>> restored(1, std::vector<double>(512, 0.0));
    for (std::size_t i = 0; i < 512U; ++i) {
        restored[0][i] = 1.25 * std::sin(2.0 * kTruePi * 440.0 * static_cast<double>(i) / 48000.0 + 0.13);
        clipped[0][i] = std::max(-1.0, std::min(1.0, restored[0][i]));
    }
    const auto okRestored = rgsml::autoheal_experimental::clip_audit::evaluate(clipped, restored);
    require(okRestored.introduced_samples == 0 && okRestored.introduced_runs == 0 &&
        okRestored.over_unity_added_samples > 0, "M02 clipping metric misclassified restoration");
    std::vector<std::vector<double>> smooth(1, std::vector<double>(512, 0.0));
    std::vector<std::vector<double>> flat(1, std::vector<double>(512, 0.0));
    for (std::size_t i = 0; i < 512U; ++i) {
        smooth[0][i] = 0.6 * std::sin(2.0 * kTruePi * 437.0 * static_cast<double>(i) / 48000.0 + 0.2);
        flat[0][i] = std::max(-0.45, std::min(0.45, smooth[0][i]));
    }
    const auto bad = rgsml::autoheal_experimental::clip_audit::evaluate(smooth, flat);
    require(bad.introduced_samples > 0 && bad.introduced_runs > 0,
        "M02 clipping metric masked new flat-top clipping");
    // Independent low-amplitude plateau below the former 25% relative gate.
    std::vector<std::vector<double>> low_smooth(1, std::vector<double>(512, 0.0));
    std::vector<std::vector<double>> low_flat(1, std::vector<double>(512, 0.0));
    for (std::size_t i = 0; i < 512U; ++i) {
        low_smooth[0][i] = std::sin(2.0 * kTruePi * 211.0 * static_cast<double>(i) / 48000.0);
        low_flat[0][i] = low_smooth[0][i];
        if (low_smooth[0][i] > 0.10) low_flat[0][i] = 0.10;
        else if (low_smooth[0][i] < -0.10) low_flat[0][i] = -0.10;
    }
    const auto low = rgsml::autoheal_experimental::clip_audit::evaluate(low_smooth, low_flat);
    require(low.introduced_samples > 0 && low.introduced_runs > 0,
        "M02 clipping metric hid low-amplitude plateau below relative gate");
    // Preexisting plateau and vertically DC-shifted preexisting plateau.
    std::vector<std::vector<double>> pre_b(1, std::vector<double>(64, 0.0));
    std::vector<std::vector<double>> pre_a(1, std::vector<double>(64, 0.0));
    for (std::size_t i = 0; i < 64U; ++i) {
        pre_b[0][i] = i < 20 || i >= 28 ? 0.2 * std::sin(0.2 * static_cast<double>(i)) : 1.0;
        pre_a[0][i] = pre_b[0][i];
    }
    const auto preexisting = rgsml::autoheal_experimental::clip_audit::evaluate(pre_b, pre_a);
    require(preexisting.introduced_samples == 0 && preexisting.preexisting_runs >= 1,
        "M02 preexisting plateau misclassified");
    auto shifted_a = pre_b;
    for (auto& plane : shifted_a) for (double& v : plane) v += 0.03;
    const auto shifted = rgsml::autoheal_experimental::clip_audit::evaluate(pre_b, shifted_a);
    require(shifted.introduced_samples == 0 && shifted.dc_shifted_runs >= 1,
        "M02 DC-shifted preexisting plateau misclassified");
    // Heterogeneous channel peaks: channel 1 has tiny peak 0.01 with a
    // new 0.001 flat-top below 25% of that channel's own peak.
    std::vector<std::vector<double>> het_b(2, std::vector<double>(512, 0.0));
    std::vector<std::vector<double>> het_a(2, std::vector<double>(512, 0.0));
    for (std::size_t i = 0; i < 512U; ++i) {
        het_b[0][i] = std::sin(2.0 * kTruePi * 311.0 * static_cast<double>(i) / 48000.0);
        het_b[1][i] = 0.01 * std::sin(2.0 * kTruePi * 419.0 * static_cast<double>(i) / 48000.0);
        het_a[0][i] = het_b[0][i];
        het_a[1][i] = het_b[1][i];
        if (i >= 100 && i < 103) het_a[1][i] = 0.001;
    }
    const auto heterogeneous = rgsml::autoheal_experimental::clip_audit::evaluate(het_b, het_a);
    require(heterogeneous.introduced_samples >= 3 && heterogeneous.introduced_runs >= 1,
        "M02 heterogeneous channel low-amplitude plateau hidden");
    // Legitimate short correction to an existing constant background is
    // classified as reconstruction, not as a new clipping plateau.
    std::vector<std::vector<double>> reb_b(1, std::vector<double>(64, 0.00020556347885604344));
    std::vector<std::vector<double>> reb_a = reb_b;
    reb_b[0][20] = 0.25; reb_b[0][21] = -0.12;
    reb_a[0][20] = 0.00020556347874785616;
    reb_a[0][21] = 0.00020556347874785616;
    Audio reb_ref;
    reb_ref.fs = 48000.0;
    reb_ref.ch.assign(1, std::vector<double>(64, 0.00020556347885604344));
    const auto reconstruction = rgsml::autoheal_experimental::clip_audit::evaluate(reb_b, reb_a,
        &reb_ref.ch);
    require(reconstruction.introduced_samples == 0 &&
        reconstruction.reconstruction_runs >= 1,
        "M02 reference-confirmed reconstruction misclassified as clipping");
    // AH-03R F3: without reference the same background-proximate plateau is
    // suspicious and counted as introduced, never exonerated as reconstruction.
    const auto no_ref = rgsml::autoheal_experimental::clip_audit::evaluate(reb_b, reb_a);
    require(no_ref.introduced_samples > 0 && no_ref.suspicious_runs >= 1 &&
        no_ref.reconstruction_runs == 0,
        "M02 F3 background-proximate plateau exonerated without reference");
    // Reference variable beyond rail, input farther, output saturated rail:
    // reference clipping must remain introduced.
    std::vector<std::vector<double>> in(1, {0.2, 4.0, 5.0, 4.5, 0.2});
    std::vector<std::vector<double>> out(1, {0.2, 1.0, 1.0, 1.0, 0.2});
    std::vector<std::vector<double>> ref(1, {0.2, 2.4, 1.7, 2.9, 0.2});
    const auto f3 = rgsml::autoheal_experimental::clip_audit::evaluate(in, out, &ref);
    require(f3.introduced_samples > 0 && f3.reference_clipping_runs >= 1 &&
        f3.reconstruction_runs == 0,
        "M02 F3 hard-clipping counterexample exonerated");
}

bool all_bits_equal(const Audio& a, const Audio& b)
{
    if (a.channels() != b.channels() || a.frames() != b.frames()) {
        return false;
    }
    for (std::size_t c = 0; c < a.channels(); ++c) {
        for (std::size_t i = 0; i < a.frames(); ++i) {
            if (!bit_equal(a.ch[c][i], b.ch[c][i])) {
                return false;
            }
        }
    }
    return true;
}

void fft_inplace(std::vector<std::complex<double>>& a)
{
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(a[i], a[j]);
        }
    }
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * kTruePi / static_cast<double>(len);
        const std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (std::size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (std::size_t j = 0; j < len / 2; ++j) {
                const std::complex<double> u = a[i + j];
                const std::complex<double> v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

std::size_t pow2_floor(std::size_t v)
{
    std::size_t p = 1;
    while ((p << 1) <= v) {
        p <<= 1;
    }
    return p;
}

std::vector<double> welch_psd_span(std::span<const double> x)
{
    if (x.size() < 16U) {
        return {};
    }
    const std::size_t w = std::min<std::size_t>(512U, pow2_floor(x.size()));
    if (w < 16U) {
        return {};
    }
    const std::size_t hop = w / 2;
    std::vector<double> win(w, 0.0);
    double winSq = 0.0;
    for (std::size_t i = 0; i < w; ++i) {
        win[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(w));
        winSq += win[i] * win[i];
    }
    std::vector<double> psd(w / 2 + 1, 0.0);
    std::size_t segments = 0;
    std::vector<std::complex<double>> buf(w);
    for (std::size_t start = 0; start + w <= x.size(); start += hop) {
        for (std::size_t i = 0; i < w; ++i) {
            buf[i] = std::complex<double>(x[start + i] * win[i], 0.0);
        }
        fft_inplace(buf);
        for (std::size_t k = 0; k <= w / 2; ++k) {
            const double power = std::norm(buf[k]) * 2.0 / (static_cast<double>(w) * winSq);
            psd[k] += power;
        }
        ++segments;
    }
    if (segments == 0) {
        return {};
    }
    for (double& p : psd) {
        p /= static_cast<double>(segments);
    }
    return psd;
}

std::optional<double> spectral_log_error_db(const Audio& a, const Audio& b)
{
    if (a.channels() != b.channels() || a.frames() != b.frames() || a.channels() == 0) {
        return std::nullopt;
    }
    double total = 0.0;
    std::size_t bins = 0;
    for (std::size_t c = 0; c < a.channels(); ++c) {
        const auto pa = welch_psd_span(a.ch[c]);
        const auto pb = welch_psd_span(b.ch[c]);
        if (pa.empty() || pa.size() != pb.size()) {
            continue;
        }
        for (std::size_t k = 1; k < pa.size(); ++k) {
            const double la = 10.0 * std::log10(pa[k] + 1.0e-30);
            const double lb = 10.0 * std::log10(pb[k] + 1.0e-30);
            total += std::abs(la - lb);
            ++bins;
        }
    }
    if (bins == 0) {
        return std::nullopt;
    }
    const double v = total / static_cast<double>(bins);
    if (!std::isfinite(v)) {
        return std::nullopt;
    }
    return v;
}

std::optional<double> side_error_db(const Audio& a, const Audio& clean)
{
    if (a.channels() != 2 || clean.channels() != 2 || a.frames() != clean.frames() || a.frames() == 0) {
        return std::nullopt;
    }
    double ss = 0.0;
    for (std::size_t i = 0; i < a.frames(); ++i) {
        const double sa = a.ch[0][i] - a.ch[1][i];
        const double sc = clean.ch[0][i] - clean.ch[1][i];
        const double d = sa - sc;
        ss += d * d;
    }
    const double rms = std::sqrt(ss / static_cast<double>(a.frames()));
    return linear_to_db(rms, 20.0);
}

std::optional<double> hum_power_db(const Audio& a, const std::vector<double>& freqs)
{
    if (a.channels() == 0 || a.frames() == 0 || freqs.empty()) {
        return std::nullopt;
    }
    double total = 0.0;
    for (const auto& plane : a.ch) {
        double channel = 0.0;
        for (const double f : freqs) {
            if (!(f > 0.0) || f >= a.fs / 2.0) {
                return std::nullopt;
            }
            std::complex<double> sum(0.0, 0.0);
            for (std::size_t i = 0; i < a.frames(); ++i) {
                const double ang = -2.0 * kTruePi * f * static_cast<double>(i) / a.fs;
                sum += plane[i] * std::complex<double>(std::cos(ang), std::sin(ang));
            }
            const double amp = 2.0 * std::abs(sum) / static_cast<double>(a.frames());
            channel += 0.5 * amp * amp;
        }
        total += channel;
    }
    total /= static_cast<double>(a.channels());
    return linear_to_db(total, 10.0);
}

std::optional<double> h1_bin_psd_db(const std::optional<an::DehumH1Observation>& obs)
{
    if (!obs || obs->bins.empty()) {
        return std::nullopt;
    }
    return linear_to_db(obs->bins.front().one_sided_psd, 10.0);
}

std::optional<double> span_mean_square_db(const Audio& a, std::size_t begin, std::size_t end)
{
    if (begin >= end || end > a.frames() || a.channels() == 0) {
        return std::nullopt;
    }
    double ss = 0.0;
    std::size_t count = 0;
    for (const auto& plane : a.ch) {
        for (std::size_t i = begin; i < end; ++i) {
            ss += plane[i] * plane[i];
            ++count;
        }
    }
    if (count == 0) {
        return std::nullopt;
    }
    return linear_to_db(ss / static_cast<double>(count), 10.0);
}

std::optional<double> span_band_power_db(const Audio& a, std::size_t begin, std::size_t end,
    double lo, double hi)
{
    if (begin >= end || end > a.frames() || a.channels() == 0) {
        return std::nullopt;
    }
    double total = 0.0;
    std::size_t used = 0;
    for (const auto& plane : a.ch) {
        const std::span<const double> sub(plane.data() + begin, end - begin);
        const auto psd = welch_psd_span(sub);
        if (psd.empty()) {
            continue;
        }
        const std::size_t w = (psd.size() - 1) * 2;
        double band = 0.0;
        for (std::size_t k = 0; k < psd.size(); ++k) {
            const double f = static_cast<double>(k) * a.fs / static_cast<double>(w);
            if (f >= lo && f < hi) {
                band += psd[k];
            }
        }
        total += band;
        ++used;
    }
    if (used == 0) {
        return std::nullopt;
    }
    return linear_to_db(total / static_cast<double>(used), 10.0);
}

std::optional<double> dc_block_mean_rms_db(const Audio& a)
{
    if (a.channels() == 0 || a.frames() == 0) {
        return std::nullopt;
    }
    constexpr std::size_t block = 1024U;
    double ss = 0.0;
    std::size_t count = 0;
    for (const auto& plane : a.ch) {
        for (std::size_t start = 0; start < a.frames(); start += block) {
            const std::size_t end = std::min(a.frames(), start + block);
            double sum = 0.0;
            for (std::size_t i = start; i < end; ++i) {
                sum += plane[i];
            }
            const double mean = sum / static_cast<double>(end - start);
            ss += mean * mean;
            ++count;
        }
    }
    if (count == 0) {
        return std::nullopt;
    }
    return linear_to_db(ss / static_cast<double>(count), 10.0);
}

std::optional<double> region_error_rms_db(const Audio& a, const Audio& clean,
    const std::vector<std::pair<std::size_t, std::size_t>>& regions)
{
    if (a.channels() != clean.channels() || a.frames() != clean.frames() || regions.empty()) {
        return std::nullopt;
    }
    double ss = 0.0;
    std::size_t count = 0;
    for (const auto& r : regions) {
        if (r.first >= r.second || r.second > a.frames()) {
            return std::nullopt;
        }
        for (std::size_t c = 0; c < a.channels(); ++c) {
            for (std::size_t i = r.first; i < r.second; ++i) {
                const double d = a.ch[c][i] - clean.ch[c][i];
                ss += d * d;
                ++count;
            }
        }
    }
    if (count == 0) {
        return std::nullopt;
    }
    const double rms = std::sqrt(ss / static_cast<double>(count));
    return linear_to_db(rms, 20.0);
}

std::optional<double> outside_region_max_abs(const Audio& input, const Audio& output,
    const std::vector<std::pair<std::size_t, std::size_t>>& regions)
{
    if (input.channels() != output.channels() || input.frames() != output.frames()) {
        return std::nullopt;
    }
    double worst = 0.0;
    for (std::size_t i = 0; i < input.frames(); ++i) {
        bool inside = false;
        for (const auto& r : regions) {
            if (i >= r.first && i < r.second) {
                inside = true;
                break;
            }
        }
        if (inside) {
            continue;
        }
        for (std::size_t c = 0; c < input.channels(); ++c) {
            worst = std::max(worst, std::abs(output.ch[c][i] - input.ch[c][i]));
        }
    }
    return worst;
}

bool bits_equal_outside_region(const Audio& input, const Audio& output,
    const std::vector<std::pair<std::size_t, std::size_t>>& regions)
{
    if (input.channels() != output.channels() || input.frames() != output.frames()) {
        return false;
    }
    for (std::size_t i = 0; i < input.frames(); ++i) {
        bool inside = false;
        for (const auto& r : regions) {
            if (i >= r.first && i < r.second) {
                inside = true;
                break;
            }
        }
        if (inside) {
            continue;
        }
        for (std::size_t c = 0; c < input.channels(); ++c) {
            if (!bit_equal(input.ch[c][i], output.ch[c][i])) {
                return false;
            }
        }
    }
    return true;
}

struct ModuleVals {
    std::string name;
    std::string unit;
    std::optional<double> before;
    std::optional<double> after;
    std::optional<double> improvement_db;
};

struct EvidenceVals {
    std::string name;
    std::optional<double> before;
    std::optional<double> after;
    std::optional<double> improvement_db;
};

struct Flags {
    std::optional<bool> false_positive;
    std::optional<bool> false_negative;
    std::optional<bool> abstained;
    std::optional<bool> repair_success;
};

struct Row {
    std::string id;
    std::string module;
    std::string scenario;
    std::string test_path;
    std::string coverage;
    std::string decision;
    std::string defect_params;
    std::string notes;
    std::uint64_t seed = 0;
    double sample_rate_hz = 0.0;
    std::size_t channels = 0;
    std::size_t frames = 0;
    double duration_s = 0.0;
    CommonMetricValues common;
    ModuleVals module_metric;
    EvidenceVals evidence;
    std::string stereo_metric_name;
    std::optional<double> stereo_before;
    std::optional<double> stereo_after;
    std::optional<double> stereo_improvement_db;
    Flags flags;
    std::size_t undefined_metrics = 0;
    std::optional<double> elapsed_ms;
};

struct CaseMeta {
    std::string id;
    std::string module;
    std::string scenario;
    std::string test_path;
    std::string coverage;
    std::string decision;
    std::string defect_params;
    std::string notes;
    std::uint64_t seed = 0;
};

std::string csv_escape(const std::string& s)
{
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (const char ch : s) {
        if (ch == '"') {
            out += "\"\"";
        } else if (ch == '\n' || ch == '\r') {
            out.push_back(' ');
        } else {
            out.push_back(ch);
        }
    }
    out.push_back('"');
    return out;
}

std::string csv_number(const std::optional<double>& v)
{
    if (!v || !std::isfinite(*v)) {
        return "NA";
    }
    std::ostringstream ss;
    ss << std::setprecision(10) << std::defaultfloat << *v;
    return ss.str();
}

std::string csv_int(const std::optional<long long>& v)
{
    if (!v) {
        return "NA";
    }
    return std::to_string(*v);
}

std::string csv_bool(const std::optional<bool>& v)
{
    if (!v) {
        return "NA";
    }
    return *v ? "1" : "0";
}

class Bench {
public:
    std::vector<Row> rows;

    void add(Row row) { rows.push_back(std::move(row)); }

    void guarded(const std::string& module, const std::string& id, const std::function<void()>& fn)
    {
        try {
            fn();
        } catch (const std::exception& e) {
            Row row;
            row.id = id;
            row.module = module;
            row.scenario = id;
            row.test_path = "harness_exception";
            row.coverage = "bench_error";
            row.decision = "bench_error_harness";
            row.notes = std::string("exception: ") + e.what();
            rows.push_back(std::move(row));
        }
    }
};

void finalize_row(Bench& bench, const CaseMeta& meta, const Audio& clean, const Audio& input,
    const Audio& output, ModuleVals module_vals, EvidenceVals evidence_vals,
    const std::vector<std::pair<std::size_t, std::size_t>>& region, Flags flags,
    std::optional<double> elapsed_ms)
{
    require(clean.channels() == input.channels() && clean.frames() == input.frames(),
        "clean/input mismatch");
    require(input.channels() == output.channels() && input.frames() == output.frames(),
        "input/output mismatch");
    require(all_finite(input) && all_finite(output), "nonfinite PCM");
    Row row;
    row.id = meta.id;
    row.module = meta.module;
    row.scenario = meta.scenario;
    row.test_path = meta.test_path;
    row.coverage = meta.coverage;
    row.decision = meta.decision;
    row.defect_params = meta.defect_params;
    row.notes = meta.notes;
    row.seed = meta.seed;
    row.sample_rate_hz = clean.fs;
    row.channels = clean.channels();
    row.frames = clean.frames();
    row.duration_s = clean.fs > 0.0 ? static_cast<double>(clean.frames()) / clean.fs : 0.0;

    const auto rms_before = rms_diff_opt(input, clean);
    const auto rms_after = rms_diff_opt(output, clean);
    row.common.rms_before = rms_before;
    row.common.rms_after = rms_after;
    if (rms_before && rms_after) {
        row.common.rms_reduction_db = improvement_db(linear_to_db(*rms_before, 20.0),
            linear_to_db(*rms_after, 20.0));
        if (!row.common.rms_reduction_db) {
            if (*rms_before == 0.0 && *rms_after > 0.0) {
                row.notes += " | rms_error_reduction undefined: exact input became degraded";
            }
        }
    }
    row.common.peak_before = peak_of(input);
    row.common.peak_after = peak_of(output);
    const auto clipping = clipping_audit_values(input, output, &clean);
    row.common.clipping_introduced = clipping.introduced_samples;
    row.common.legacy_over_unity_added_samples = clipping.over_unity_added_samples;
    row.common.clipping_preexisting_runs = clipping.preexisting_runs;
    row.common.clipping_dc_shifted_runs = clipping.dc_shifted_runs;
    row.common.clipping_reconstruction_runs = clipping.reconstruction_runs;
    row.common.clipping_suspicious_runs = clipping.suspicious_runs;
    row.common.clipping_ambiguous_runs = clipping.ambiguous_runs;
    row.common.clipping_reference_clipping_runs = clipping.reference_clipping_runs;
    row.common.bitexact_input = all_bits_equal(input, output);
    if (!region.empty()) {
        row.common.bitexact_outside = bits_equal_outside_region(input, output, region);
        row.common.outside_max_abs = outside_region_max_abs(input, output, region);
    }

    const auto spec_before = spectral_log_error_db(input, clean);
    const auto spec_after = spectral_log_error_db(output, clean);
    row.common.spectral_before = spec_before;
    row.common.spectral_after = spec_after;
    row.common.spectral_improvement_db = improvement_db(spec_before, spec_after);

    row.module_metric = std::move(module_vals);
    row.evidence = std::move(evidence_vals);
    row.flags = flags;
    row.elapsed_ms = elapsed_ms;

    if (clean.channels() == 2) {
        row.stereo_metric_name = "side_signal_error_db";
        row.stereo_before = side_error_db(input, clean);
        row.stereo_after = side_error_db(output, clean);
        row.stereo_improvement_db = improvement_db(row.stereo_before, row.stereo_after);
    }

    std::size_t undefined = 0;
    if (!row.common.rms_reduction_db) ++undefined;
    if (!row.common.spectral_before) ++undefined;
    if (!row.common.spectral_after) ++undefined;
    if (!row.common.spectral_improvement_db) ++undefined;
    if (!row.module_metric.before) ++undefined;
    if (!row.module_metric.after) ++undefined;
    if (!row.module_metric.improvement_db) ++undefined;
    if (clean.channels() == 2) {
        if (!row.stereo_before) ++undefined;
        if (!row.stereo_after) ++undefined;
        if (!row.stereo_improvement_db) ++undefined;
    }
    if (!row.evidence.name.empty()) {
        if (!row.evidence.before) ++undefined;
        if (!row.evidence.after) ++undefined;
        if (!row.evidence.improvement_db) ++undefined;
    }
    row.undefined_metrics = undefined;
    bench.add(std::move(row));
}

au::AudioBuffer build_buffer(const Audio& a)
{
    require(a.fs == 44100.0 || a.fs == 48000.0 || a.fs == 96000.0, "unsupported rate for buffer");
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
        auto dst = *plane.value();
        require(dst.size() == a.frames(), "buffer channel size mismatch");
        std::copy(a.ch[c].begin(), a.ch[c].end(), dst.begin());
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
        const auto s = *plane.value();
        out.ch[c].assign(s.begin(), s.end());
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

long long elapsed_ms_since(std::chrono::steady_clock::time_point start)
{
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count();
    return static_cast<long long>(ms);
}

void run_dc_cases(Bench& bench)
{
    struct DcSpec {
        std::string id;
        std::string scenario;
        std::uint64_t seed;
        double fs;
        std::size_t channels;
        std::size_t frames;
        std::string signal;
        bool observed;
        bool step;
        std::array<double, 2> offset;
        std::string decision;
        std::string defect;
        std::string notes;
        std::string expectation;
    };
    const std::vector<DcSpec> specs{
        {"dc_clean_mono_48k", "clean_music_zero_offset", 101, 48000.0, 1, 24000, "music", false, false,
            {0.0, 0.0}, "explicit_zero_bypass", "offset=0", "stored offsets explicitly zero", "clean_bypass"},
        {"dc_clean_stereo_44k", "clean_music_zero_offset_stereo", 102, 44100.0, 2, 22050, "music", false,
            false, {0.0, 0.0}, "explicit_zero_bypass", "offset=0,0", "correlated stereo clean", "clean_bypass"},
        {"dc_pos_weak_mono_48k", "positive_offset_weak", 103, 48000.0, 1, 24000, "music", true, false,
            {0.002, 0.0}, "bench_observed_mean_to_parameters", "offset=+0.002", "bench maps O1 mean directly to stored offsets", "repair"},
        {"dc_neg_med_mono_48k", "negative_offset_medium", 104, 48000.0, 1, 24000, "music", true, false,
            {-0.02, 0.0}, "bench_observed_mean_to_parameters", "offset=-0.02", "bench maps O1 mean directly to stored offsets", "repair"},
        {"dc_pos_strong_stereo_48k", "stereo_different_offsets", 105, 48000.0, 2, 24000, "music", true, false,
            {0.05, -0.03}, "bench_observed_mean_to_parameters", "offsetL=+0.05,offsetR=-0.03", "channel-specific offsets", "repair"},
        {"dc_neg_strong_stereo_44k", "stereo_different_offsets_44k", 106, 44100.0, 2, 22050, "music", true,
            false, {-0.07, 0.04}, "bench_observed_mean_to_parameters", "offsetL=-0.07,offsetR=+0.04", "correlated stereo", "repair"},
        {"dc_clean_asym_bass_bypass_48k", "clean_asymmetric_bass_zero_offset", 107, 48000.0, 1, 24000,
            "asym_bass", false, false, {0.0, 0.0}, "explicit_zero_bypass", "offset=0", "asymmetric bass without DC", "clean_bypass"},
        {"dc_clean_asym_bass_observed_mean_48k", "clean_asymmetric_bass_observed_mean", 108, 48000.0, 1,
            24000, "asym_bass", true, false, {0.0, 0.0}, "bench_observed_mean_to_parameters",
            "offset=observed_mean", "no product detector/threshold; bench applies measured mean to clean input", "clean_observed"},
        {"dc_step_mono_48k", "step_offset_cancellation", 109, 48000.0, 1, 24000, "music", true, true,
            {0.03, 0.0}, "bench_observed_mean_to_parameters", "step=+/-0.03 at half", "whole-file mean cancels a symmetric step; bench still applies single offset", "defect_expected_fail"},
        {"dc_short_boundary_512_48k", "short_buffer_offset", 110, 48000.0, 1, 512, "music", true, false,
            {-0.015, 0.0}, "bench_observed_mean_to_parameters", "offset=-0.015", "short 512-frame buffer boundary", "repair"},
        {"dc_96k_offset_mono_96k", "offset_at_96k", 111, 96000.0, 1, 16384, "music", true, false,
            {0.025, 0.0}, "bench_observed_mean_to_parameters", "offset=+0.025", "sample-rate independent frozen primitive", "repair"},
        {"dc_silence_offset_mono_48k", "silence_with_offset", 112, 48000.0, 1, 4096, "silence", true,
            false, {0.001, 0.0}, "bench_observed_mean_to_parameters", "clean=0,offset=+0.001", "silence denominator handled explicitly", "repair"},
    };
    for (const auto& s : specs) {
        bench.guarded("DC Offset", s.id, [&] {
            const auto t0 = std::chrono::steady_clock::now();
            Audio clean = make_audio(s.fs, s.channels, s.frames);
            if (s.signal == "music") {
                clean.ch[0] = synth_music(s.fs, s.frames, s.seed, 0.5, false);
                if (s.channels == 2) {
                    const auto other = synth_music(s.fs, s.frames, s.seed + 1000, 0.3, false);
                    for (std::size_t i = 0; i < s.frames; ++i) {
                        clean.ch[1][i] = 0.75 * clean.ch[0][i] + 0.25 * other[i];
                    }
                }
            } else if (s.signal == "asym_bass") {
                std::vector<double>& x = clean.ch[0];
                for (std::size_t i = 0; i < s.frames; ++i) {
                    const double t = static_cast<double>(i) / s.fs;
                    x[i] = 0.30 * std::sin(2.0 * kTruePi * 49.0 * t) +
                        0.12 * std::sin(2.0 * kTruePi * 98.0 * t + 0.7) +
                        0.08 * std::cos(2.0 * kTruePi * 147.0 * t + 0.2);
                }
                center_vector(x);
            }
            require(all_finite(clean), "clean not finite");
            Audio input = clone_audio(clean);
            for (std::size_t c = 0; c < s.channels; ++c) {
                for (std::size_t i = 0; i < s.frames; ++i) {
                    if (s.step) {
                        const double sign = i < s.frames / 2 ? 1.0 : -1.0;
                        input.ch[c][i] += sign * s.offset[c];
                    } else {
                        input.ch[c][i] += s.offset[c];
                    }
                }
            }
            auto in_buf = build_buffer(input);
            const auto range = make_range(0, s.frames);
            const auto view = in_buf.view();
            auto obs = dsp::observe_dc_mean(view, range, range);
            require(obs.has_value(), "observe_dc_mean failed");
            std::array<double, 2> offsets{0.0, 0.0};
            double max_obs = 0.0;
            for (std::size_t c = 0; c < s.channels; ++c) {
                require(obs.value()->means_fs[c].has_value(), "observation mean missing");
                offsets[c] = s.observed ? *obs.value()->means_fs[c] : 0.0;
                max_obs = std::max(max_obs, std::abs(*obs.value()->means_fs[c]));
            }
            const auto layout = s.channels == 1 ? au::ChannelLayout::MONO_C : au::ChannelLayout::STEREO_LR;
            auto params = dsp::DcCorrectionParameters::create(layout,
                std::span<const double>(offsets.data(), s.channels));
            require(params.has_value(), "DcCorrectionParameters::create rejected");
            auto block = core::FrameCount::create(1024);
            require(block.has_value(), "FrameCount block rejected");
            auto out = dsp::materialize_stored_dc_window(*params.value(), range, view, range, range,
                *block.value());
            require(out.has_value(), "materialize_stored_dc_window rejected");
            Audio output = audio_from_view(out.value()->view(), s.fs, s.channels);

            auto out_buf = build_buffer(output);
            auto obs_out = dsp::observe_dc_mean(out_buf.view(), range, range);
            std::optional<double> evidence_after;
            if (obs_out) {
                double m = 0.0;
                bool ok = true;
                for (std::size_t c = 0; c < s.channels; ++c) {
                    if (!obs_out.value()->means_fs[c]) {
                        ok = false;
                    } else {
                        m = std::max(m, std::abs(*obs_out.value()->means_fs[c]));
                    }
                }
                if (ok) {
                    evidence_after = linear_to_db(m, 20.0);
                }
            }
            const auto module_before = dc_block_mean_rms_db(input);
            const auto module_after = dc_block_mean_rms_db(output);
            ModuleVals mv{"dc_block_mean_rms_db", "dB", module_before, module_after,
                improvement_db(module_before, module_after)};
            EvidenceVals ev{"observed_dc_mean_maxabs_db", linear_to_db(max_obs, 20.0),
                evidence_after, linear_to_db(max_obs, 20.0) && evidence_after
                    ? improvement_db(linear_to_db(max_obs, 20.0), evidence_after) : std::nullopt};

            const bool modified = !all_bits_equal(input, output);
            Flags flags;
            if (s.expectation == "clean_bypass") {
                flags.false_positive = modified;
                flags.false_negative = false;
                flags.abstained = false;
            } else if (s.expectation == "clean_observed") {
                flags.false_positive = false;
                flags.false_negative = false;
                flags.abstained = false;
            } else if (s.expectation == "defect_expected_fail") {
                const auto be = rms_diff_opt(input, clean);
                const auto af = rms_diff_opt(output, clean);
                const bool improved = be && af && *af < *be;
                flags.repair_success = improved;
                flags.abstained = false;
                flags.false_negative = false;
                flags.false_positive = false;
            } else {
                const auto be = rms_diff_opt(input, clean);
                const auto af = rms_diff_opt(output, clean);
                const bool improved = be && af && *af < *be;
                flags.repair_success = improved;
                flags.abstained = false;
                flags.false_negative = !improved;
                flags.false_positive = false;
            }
            std::string notes = s.notes;
            notes += " | materialize_stored_dc_window(block=1024)";
            if (s.observed) {
                notes += " | offsets=[";
                for (std::size_t c = 0; c < s.channels; ++c) {
                    if (c) notes += ",";
                    notes += std::to_string(offsets[c]);
                }
                notes += "]";
            }
            CaseMeta meta{s.id, "DC Offset", s.scenario, "dsp.observe_dc_mean+materialize_stored_dc_window",
                "end_to_end_measurement_and_frozen_subtraction", s.decision, s.defect, notes, s.seed};
            finalize_row(bench, meta, clean, input, output, mv, ev, {}, flags,
                static_cast<double>(elapsed_ms_since(t0)));
        });
    }
}

dsp::DehumSectionPreflight notch_section(double f, bool enabled = true)
{
    dsp::DehumSectionPreflight s{};
    s.shape = dsp::EqFilterType::NOTCH;
    s.frequency_hz = f;
    s.q = 30.0;
    s.depth_db.reset();
    s.enabled = enabled;
    return s;
}

dsp::DehumSectionPreflight bell_section(double f, double depth_db, bool enabled = true)
{
    dsp::DehumSectionPreflight s{};
    s.shape = dsp::EqFilterType::BELL;
    s.frequency_hz = f;
    s.q = 30.0;
    s.depth_db = depth_db;
    s.enabled = enabled;
    return s;
}

void run_dehum_cases(Bench& bench)
{
    struct DehumSpec {
        std::string id;
        std::string scenario;
        std::uint64_t seed;
        double fs;
        std::size_t channels;
        std::size_t frames;
        std::string clean_kind;
        std::vector<double> hum_freqs;
        std::vector<double> hum_amps;
        bool drift;
        bool hum_on_left_only;
        bool hum_on_right_only;
        std::vector<double> plan_freqs;
        bool bell_only;
        bool disabled_sections;
        dsp::EqRouting routing;
        std::optional<std::pair<std::size_t, std::size_t>> t1_region;
        std::string decision;
        std::string defect;
        std::string notes;
        std::string expectation;
    };
    const std::vector<DehumSpec> specs{
        {"dh_clean_bypass_disabled_mono_48k", "clean_disabled_sections", 201, 48000.0, 1, 32768,
            "music", {50.0, 100.0}, {0.0, 0.0}, false, false, false, {50.0}, false, true,
            dsp::EqRouting::STEREO, std::nullopt, "bypass_disabled_sections", "hum=none,disabled notch",
            "neutral disabled section", "clean_bypass"},
        {"dh_50hz_mono_48k", "hum_50_fundamental", 202, 48000.0, 1, 32768, "music", {50.0, 100.0, 150.0},
            {0.04, 0.0, 0.0}, false, false, false, {50.0}, false, false, dsp::EqRouting::STEREO,
            std::nullopt, "candidate_rendered_reference_crop", "hum=50Hz amp=0.04",
            "single notch 50Hz Q=30", "defect"},
        {"dh_60hz_harmonics_stereo_44k", "hum_60_harmonics_stereo", 203, 44100.0, 2, 32768,
            "music_stereo", {60.0, 120.0, 180.0, 240.0}, {0.02, 0.012, 0.008, 0.005}, false, false, false,
            {60.0, 120.0, 180.0}, false, false, dsp::EqRouting::STEREO, std::nullopt,
            "candidate_rendered_reference_crop", "hum=60/120/180/240", "stereo notches at 60/120/180",
            "defect"},
        {"dh_50hz_weak_mono_44k", "hum_50_weak", 204, 44100.0, 1, 32768, "music", {50.0, 100.0},
            {0.002, 0.0008}, false, false, false, {50.0, 100.0}, false, false, dsp::EqRouting::STEREO,
            std::nullopt, "candidate_rendered_reference_crop", "hum=50Hz amp=0.002,+100Hz 0.0008",
            "weak mains hum near noise floor", "defect"},
        {"dh_50hz_strong_mono_48k", "hum_50_strong_harmonics", 205, 48000.0, 1, 32768, "music",
            {50.0, 100.0, 150.0, 200.0}, {0.08, 0.04, 0.02, 0.01}, false, false, false,
            {50.0, 100.0, 150.0, 200.0}, false, false, dsp::EqRouting::STEREO, std::nullopt,
            "candidate_rendered_reference_crop", "hum=50Hz amp=0.08+harmonics", "strong hum with harmonics",
            "defect"},
        {"dh_drift_mono_48k", "hum_drifting_50", 206, 48000.0, 1, 32768, "music", {50.0, 100.0},
            {0.03, 0.01}, true, false, false, {50.0, 100.0}, false, false, dsp::EqRouting::STEREO,
            std::nullopt, "candidate_rendered_reference_crop", "hum=50Hz drifting +/-0.25Hz",
            "fixed notches against drifting hum", "defect"},
        {"dh_bell_only_mono_48k", "hum_50_bell_instead_of_notch", 207, 48000.0, 1, 32768, "music",
            {50.0, 100.0}, {0.04, 0.02}, false, false, false, {50.0}, true, false,
            dsp::EqRouting::STEREO, std::nullopt, "candidate_rendered_reference_crop",
            "hum=50/100Hz, plan=BELL -18dB @50", "bell shape comparison", "defect"},
        {"dh_region_t1_mono_48k", "hum_region_limited_t1", 208, 48000.0, 1, 32768, "music",
            {50.0, 100.0}, {0.03, 0.01}, false, false, false, {50.0, 100.0}, false, false,
            dsp::EqRouting::STEREO, std::pair<std::size_t, std::size_t>{8192, 24576},
            "candidate_rendered_reference_crop", "hum=50/100Hz,T1=[8192,24576)',ramps=256",
            "region-limited plan; outside must be bit-exact", "defect_region"},
        {"dh_left_routing_stereo_48k", "hum_60_left_only_routing_left", 209, 48000.0, 2, 32768,
            "music_stereo", {60.0, 120.0}, {0.03, 0.01}, false, true, false, {60.0, 120.0}, false, false,
            dsp::EqRouting::LEFT, std::nullopt, "candidate_rendered_reference_crop",
            "hum=60/120 left only, routing=LEFT", "right channel must remain bit-exact", "defect"},
        {"dh_wrong_routing_stereo_48k", "hum_60_right_routing_left", 210, 48000.0, 2, 32768,
            "music_stereo", {60.0, 120.0}, {0.03, 0.01}, false, false, true, {60.0, 120.0}, false, false,
            dsp::EqRouting::LEFT, std::nullopt, "candidate_rendered_reference_crop",
            "hum=60/120 right only, routing=LEFT", "routing mismatch negative case", "defect_expected_fail"},
        {"dh_clean_near_mains_bass_44k", "clean_bass_near_mains_oracle_notch", 211, 44100.0, 1, 32768,
            "bass_near_mains", {50.0, 100.0}, {0.0, 0.0}, false, false, false, {50.0, 100.0}, false, false,
            dsp::EqRouting::STEREO, std::nullopt, "oracle_notch_on_clean_bass",
            "no hum; bass notes 49/51/98Hz", "confounder: oracle plan notches near musical bass",
            "clean_confounder"},
        {"dh_clean_music_notch_oracle_48k", "clean_music_oracle_notch", 212, 48000.0, 1, 32768, "music",
            {50.0}, {0.0}, false, false, false, {50.0}, false, false, dsp::EqRouting::STEREO, std::nullopt,
            "oracle_notch_on_clean_music", "no hum", "confounder: oracle notch applied to clean music",
            "clean_confounder"},
        {"dh_96k_hum_mono_96k", "hum_60_harmonics_96k", 213, 96000.0, 1, 32768, "music",
            {60.0, 120.0, 180.0}, {0.03, 0.015, 0.008}, false, false, false, {60.0, 120.0, 180.0}, false,
            false, dsp::EqRouting::STEREO, std::nullopt, "candidate_rendered_reference_crop",
            "hum=60/120/180 at 96k", "96 kHz supported-rate coverage", "defect"},
    };
    for (const auto& s : specs) {
        bench.guarded("Dehum", s.id, [&] {
            const auto t0 = std::chrono::steady_clock::now();
            Audio clean = make_audio(s.fs, s.channels, s.frames);
            if (s.clean_kind == "music" || s.clean_kind == "music_stereo") {
                clean.ch[0] = synth_music(s.fs, s.frames, s.seed, 0.45, false);
                if (s.channels == 2) {
                    const auto other = synth_music(s.fs, s.frames, s.seed + 1000, 0.3, false);
                    for (std::size_t i = 0; i < s.frames; ++i) {
                        clean.ch[1][i] = 0.7 * clean.ch[0][i] + 0.3 * other[i];
                    }
                }
            } else if (s.clean_kind == "bass_near_mains") {
                std::vector<double>& x = clean.ch[0];
                for (std::size_t i = 0; i < s.frames; ++i) {
                    const double t = static_cast<double>(i) / s.fs;
                    x[i] = 0.32 * std::sin(2.0 * kTruePi * 49.0 * t + 0.2) +
                        0.18 * std::sin(2.0 * kTruePi * 51.0 * t + 1.1) +
                        0.14 * std::sin(2.0 * kTruePi * 98.0 * t + 0.5) +
                        0.08 * std::sin(2.0 * kTruePi * 147.0 * t + 2.0);
                }
                center_vector(x);
                normalize_peak(x, 0.55);
            }
            require(all_finite(clean), "clean not finite");
            Audio input = clone_audio(clean);
            const auto hum = make_hum(s.frames, s.fs, s.hum_freqs, s.hum_amps,
                std::vector<double>(s.hum_freqs.size(), 0.3), s.drift);
            bool anyHum = false;
            for (const double a : s.hum_amps) {
                anyHum = anyHum || a != 0.0;
            }
            if (anyHum) {
                if (s.channels == 1) {
                    for (std::size_t i = 0; i < s.frames; ++i) input.ch[0][i] += hum[i];
                } else {
                    for (std::size_t i = 0; i < s.frames; ++i) {
                        if (s.hum_on_left_only) {
                            input.ch[0][i] += hum[i];
                        } else if (s.hum_on_right_only) {
                            input.ch[1][i] += hum[i];
                        } else {
                            input.ch[0][i] += hum[i];
                            input.ch[1][i] += 0.8 * hum[i];
                        }
                    }
                }
            }
            require(all_finite(input), "input not finite");
            std::vector<dsp::DehumSectionPreflight> sections;
            if (s.bell_only) {
                sections.push_back(bell_section(s.plan_freqs.front(), -18.0));
            } else {
                for (const double f : s.plan_freqs) {
                    sections.push_back(notch_section(f, !s.disabled_sections));
                }
            }
            std::int64_t region_begin = 0;
            std::int64_t region_end = static_cast<std::int64_t>(s.frames);
            std::int64_t left_ramp = 0;
            std::int64_t right_ramp = 0;
            if (s.t1_region) {
                region_begin = static_cast<std::int64_t>(s.t1_region->first);
                region_end = static_cast<std::int64_t>(s.t1_region->second);
                left_ramp = 256;
                right_ramp = 256;
            }
            const dsp::DehumT1Geometry region{static_cast<std::int64_t>(s.frames), region_begin,
                region_end, left_ramp, right_ramp};
            auto in_spans = const_spans(input);
            auto rendered = dspi::dehum_reference_crop(spans_of(in_spans), s.fs, s.routing,
                std::span<const dsp::DehumSectionPreflight>(sections.data(), sections.size()),
                region, 0, static_cast<std::int64_t>(s.frames));
            if (!rendered || rendered->size() != s.channels) {
                throw std::runtime_error("dehum_reference_crop rejected");
            }
            Audio output = make_audio(s.fs, s.channels, s.frames);
            for (std::size_t c = 0; c < s.channels; ++c) {
                require((*rendered)[c].size() == s.frames, "dehum output size mismatch");
                output.ch[c] = (*rendered)[c];
            }

            const std::size_t fft_size = pow2_floor(s.frames);
            const std::size_t h1_n = std::min(s.frames, fft_size);
            std::vector<double> requested = s.hum_freqs;
            const std::size_t h1_channel = s.hum_on_right_only && s.channels == 2 ? 1U : 0U;
            const auto obs_before = an::observe_dehum_h1(
                std::span<const double>(input.ch[h1_channel].data(), h1_n), 0, s.fs, fft_size,
                std::span<const double>(requested));
            const auto obs_after = an::observe_dehum_h1(
                std::span<const double>(output.ch[h1_channel].data(), h1_n), 0, s.fs, fft_size,
                std::span<const double>(requested));
            const auto hum_before = hum_power_db(input, s.hum_freqs);
            const auto hum_after = hum_power_db(output, s.hum_freqs);
            ModuleVals mv{"hum_line_power_db", "dB", hum_before, hum_after,
                improvement_db(hum_before, hum_after)};
            const auto ev_before = h1_bin_psd_db(obs_before);
            const auto ev_after = h1_bin_psd_db(obs_after);
            EvidenceVals ev{"h1_fundamental_bin_psd_db", ev_before, ev_after,
                improvement_db(ev_before, ev_after)};

            std::vector<std::pair<std::size_t, std::size_t>> region_vec;
            if (s.t1_region) {
                region_vec.emplace_back(s.t1_region->first, s.t1_region->second);
            }
            const bool modified = !all_bits_equal(input, output);
            const auto before_rms = rms_diff_opt(input, clean);
            const auto after_rms = rms_diff_opt(output, clean);
            const bool improved = before_rms && after_rms && *after_rms < *before_rms;
            Flags flags;
            if (s.expectation == "clean_bypass") {
                flags.false_positive = modified;
                flags.false_negative = false;
                flags.abstained = false;
            } else if (s.expectation == "clean_confounder") {
                flags.false_positive = modified;
                flags.false_negative = false;
                flags.abstained = false;
            } else if (s.expectation == "defect_expected_fail") {
                flags.repair_success = improved;
                flags.false_negative = false;
                flags.abstained = false;
                flags.false_positive = false;
            } else {
                flags.repair_success = improved;
                flags.false_negative = !improved;
                flags.abstained = false;
                flags.false_positive = false;
            }
            std::string notes = s.notes;
            notes += " | dehum_reference_crop sections=" + std::to_string(sections.size());
            if (obs_before && !obs_before->bins.empty()) {
                notes += ",h1_requested=" + std::to_string(obs_before->bins.front().requested_hz) +
                    ",h1_measured_bin=" + std::to_string(obs_before->bins.front().measured_bin_hz) +
                    ",h1_bin_spacing=" + std::to_string(obs_before->bin_spacing_hz);
            } else {
                notes += ",h1_unavailable";
            }
            if (s.t1_region) {
                notes += ",outside_bitexact=";
                notes += !region_vec.empty() && bits_equal_outside_region(input, output, region_vec)
                    ? "1" : "0";
            }
            if (s.channels == 2 && s.hum_on_left_only) {
                bool rightExact = true;
                for (std::size_t i = 0; i < s.frames; ++i) {
                    if (!bit_equal(input.ch[1][i], output.ch[1][i])) rightExact = false;
                }
                notes += ",right_channel_bitexact=";
                notes += rightExact ? "1" : "0";
            }
            if (s.channels == 2 && s.hum_on_right_only) {
                bool leftExact = true;
                for (std::size_t i = 0; i < s.frames; ++i) {
                    if (!bit_equal(input.ch[0][i], output.ch[0][i])) leftExact = false;
                }
                notes += ",left_channel_bitexact=";
                notes += leftExact ? "1" : "0";
                if (s.expectation == "defect_expected_fail") notes += ",negative_control=1";
            }
            CaseMeta meta{s.id, "Dehum", s.scenario, "dsp.internal.dehum_reference_crop",
                "oracle_assisted_private_reference", s.decision, s.defect, notes, s.seed};
            finalize_row(bench, meta, clean, input, output, mv, ev, region_vec, flags,
                static_cast<double>(elapsed_ms_since(t0)));
        });
    }
}

std::string route_name(dspi::DeclipPrivateRoute r)
{
    switch (r) {
    case dspi::DeclipPrivateRoute::hermite_support: return "hermite_support";
    case dspi::DeclipPrivateRoute::burg_bilateral: return "burg_bilateral";
    case dspi::DeclipPrivateRoute::hermite_local_fit: return "hermite_local_fit";
    case dspi::DeclipPrivateRoute::hermite_lpc_guard: return "hermite_lpc_guard";
    }
    return "unknown";
}

std::string evidence_status_name(dspi::DeclipEvidenceStatus s)
{
    switch (s) {
    case dspi::DeclipEvidenceStatus::invalid: return "invalid";
    case dspi::DeclipEvidenceStatus::withheld: return "withheld";
    case dspi::DeclipEvidenceStatus::inconsistent: return "inconsistent";
    case dspi::DeclipEvidenceStatus::conditional: return "conditional";
    }
    return "unknown";
}

std::string strict_name(const std::optional<dspi::DeclipEvidenceStrict>& s)
{
    if (!s) return "none";
    switch (*s) {
    case dspi::DeclipEvidenceStrict::excluded: return "excluded";
    case dspi::DeclipEvidenceStrict::possible: return "possible";
    case dspi::DeclipEvidenceStrict::forced: return "forced";
    }
    return "unknown";
}

Audio difference_audio(const Audio& a, const Audio& b)
{
    require(a.channels() == b.channels() && a.frames() == b.frames(), "difference size mismatch");
    Audio d = make_audio(a.fs, a.channels(), a.frames());
    for (std::size_t c = 0; c < a.channels(); ++c) {
        for (std::size_t i = 0; i < a.frames(); ++i) {
            d.ch[c][i] = a.ch[c][i] - b.ch[c][i];
        }
    }
    return d;
}

std::vector<std::int64_t> noise_starts_for(std::int64_t begin, std::int64_t end, std::int64_t window)
{
    const std::int64_t hop = window / 4;
    std::vector<std::int64_t> out;
    if (begin < 0 || hop <= 0) return out;
    std::int64_t start = begin;
    const std::int64_t rem = start % hop;
    if (rem != 0) start += hop - rem;
    for (; start + window <= end; start += hop) {
        out.push_back(start);
    }
    return out;
}

void run_noise_cases(Bench& bench)
{
    struct NoiseSpec {
        std::string id;
        std::string module;
        std::string scenario;
        std::uint64_t seed = 1;
        double fs = 48000.0;
        std::size_t channels = 1;
        std::size_t frames = 8192;
        std::size_t lead = 1024;
        std::string signal = "music";
        std::string noise_kind = "none";
        double noise_rms = 0.0;
        std::string mode = "direct";
        double gmin = 0.1;
        bool dehiss = false;
        double band_lo = 4000.0;
        double band_hi = 12000.0;
        double metric_lo = 100.0;
        double metric_hi = 20000.0;
        std::size_t support_begin = 0;
        std::size_t support_end = 1024;
        std::string decision = "oracle_profile_crop";
        std::string defect;
        std::string notes;
        std::string expectation = "defect";
        bool stereo_decorrelated = false;
        bool bright = false;
    };
    constexpr std::int64_t kWindow = 256;
    std::vector<NoiseSpec> specs;
    auto add = [&](NoiseSpec s) { specs.push_back(std::move(s)); };

    {
        NoiseSpec s;
        s.id = "nz_clean_zero_profile_mono_48k";
        s.module = "Denoise";
        s.scenario = "clean_zero_profile_neutral_identity";
        s.seed = 301;
        s.frames = 8192;
        s.lead = 1024;
        s.signal = "music";
        s.noise_kind = "none";
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.decision = "oracle_profile_from_quiet_support_identity";
        s.defect = "noise=none,profile=zeros";
        s.notes = "clean music with silent lead; oracle profile from input lead is exactly zero";
        s.expectation = "clean_bypass";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_white_weak_mono_48k";
        s.module = "Denoise";
        s.scenario = "white_noise_weak";
        s.seed = 302;
        s.signal = "music";
        s.noise_kind = "white";
        s.noise_rms = 0.005;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "white_noise_rms=0.005";
        s.notes = "denoise oracle profile from noisy quiet lead; weak noise near music floor";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_white_med_mono_48k";
        s.module = "Denoise";
        s.scenario = "white_noise_medium";
        s.seed = 303;
        s.signal = "music";
        s.noise_kind = "white";
        s.noise_rms = 0.02;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "white_noise_rms=0.02";
        s.notes = "denoise white noise medium; full-band metric";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_white_strong_mono_48k";
        s.module = "Denoise";
        s.scenario = "white_noise_strong";
        s.seed = 304;
        s.signal = "music";
        s.noise_kind = "white";
        s.noise_rms = 0.06;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "white_noise_rms=0.06";
        s.notes = "denoise white noise strong";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_colored_med_mono_48k";
        s.module = "Denoise";
        s.scenario = "colored_noise_medium";
        s.seed = 305;
        s.signal = "music";
        s.noise_kind = "colored";
        s.noise_rms = 0.03;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "colored_noise_rms=0.03";
        s.notes = "low-passed colored noise; oracle profile from quiet lead";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_variable_med_mono_48k";
        s.module = "Denoise";
        s.scenario = "variable_noise_ramp";
        s.seed = 306;
        s.signal = "music";
        s.noise_kind = "variable";
        s.noise_rms = 0.03;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "white_noise_ramp_rms=0.03";
        s.notes = "nonstationary noise envelope grows from quiet lead to end; stationary profile limit";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_weak_signal_low_sine_48k";
        s.module = "Denoise";
        s.scenario = "weak_low_sine_with_noise";
        s.seed = 307;
        s.signal = "sine_low";
        s.noise_kind = "white";
        s.noise_rms = 0.02;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "white_noise_rms=0.02";
        s.notes = "weak low-frequency non-integer-cycle tones near noise floor";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_silence_white_med_48k";
        s.module = "Denoise";
        s.scenario = "silence_denoise";
        s.seed = 308;
        s.frames = 4096;
        s.lead = 1024;
        s.signal = "silence";
        s.noise_kind = "white";
        s.noise_rms = 0.03;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "white_noise_rms=0.03,clean=zeros";
        s.notes = "silence ground truth; clean error zero denominator handled as NA after";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_96k_mono_96k";
        s.module = "Denoise";
        s.scenario = "white_noise_medium_96k";
        s.seed = 309;
        s.fs = 96000.0;
        s.frames = 8192;
        s.lead = 1024;
        s.signal = "music";
        s.noise_kind = "white";
        s.noise_rms = 0.03;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 43200.0;
        s.defect = "white_noise_rms=0.03";
        s.notes = "96 kHz supported-rate coverage";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_short_boundary_2048_48k";
        s.module = "Denoise";
        s.scenario = "short_buffer_boundary";
        s.seed = 310;
        s.frames = 2048;
        s.lead = 1024;
        s.signal = "music";
        s.noise_kind = "white";
        s.noise_rms = 0.03;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "white_noise_rms=0.03";
        s.notes = "2048-frame short buffer; lead 1024";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_tail_decay_confounder_48k";
        s.module = "Denoise";
        s.scenario = "legitimate_decay_tails_with_noise";
        s.seed = 311;
        s.signal = "decay_tail";
        s.noise_kind = "white";
        s.noise_rms = 0.02;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "white_noise_rms=0.02,legit_decay_tails";
        s.notes = "confounder: legitimate noise-like decaying tails may be attenuated as noise";
        s.expectation = "defect_confounder";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_stereo_uncorrelated_48k";
        s.module = "Denoise";
        s.scenario = "stereo_decorrelated_noise";
        s.seed = 312;
        s.channels = 2;
        s.signal = "music";
        s.noise_kind = "white";
        s.noise_rms = 0.03;
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.defect = "white_noise_rms=0.03,independent_channels";
        s.notes = "stereo correlated music, independent noise per channel";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_denoise_music_profile_confounder_48k";
        s.module = "Denoise";
        s.scenario = "clean_music_profile_confounder";
        s.seed = 313;
        s.frames = 8192;
        s.lead = 0;
        s.signal = "music";
        s.noise_kind = "none";
        s.gmin = 0.25;
        s.support_end = 1024;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.decision = "oracle_profile_from_music_support";
        s.defect = "noise=none,profile_from_clean_music";
        s.notes = "confounder: oracle profile estimated from clean music, not noise; expected to degrade clean";
        s.expectation = "clean_confounder";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_nt2_white_med_mono_48k";
        s.module = "Denoise";
        s.scenario = "nt2_candidate_grid_oracle_best";
        s.seed = 314;
        s.signal = "music";
        s.noise_kind = "white";
        s.noise_rms = 0.03;
        s.mode = "nt2_best";
        s.gmin = 0.1;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.decision = "oracle_nt2_grid_best";
        s.defect = "white_noise_rms=0.03,grid=alphas{1,1.5,2}xfloors{0.1,0.3}";
        s.notes = "NB1+NT2 candidate bank; oracle selects lowest-RMS candidate (no product selector)";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_nt2_neutral_floor_identity_48k";
        s.module = "Denoise";
        s.scenario = "nt2_neutral_floor_clean_identity";
        s.seed = 315;
        s.signal = "music";
        s.noise_kind = "none";
        s.mode = "nt2_neutral";
        s.gmin = 1.0;
        s.metric_lo = 100.0;
        s.metric_hi = 21600.0;
        s.decision = "nt2_neutral_floor_identity";
        s.defect = "noise=none,floor=1.0";
        s.notes = "oracle profile from silent lead is zero; NT2 floor=1.0 must be bit-exact neutral";
        s.expectation = "clean_bypass";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_dehiss_clean_zero_profile_48k";
        s.module = "Dehiss";
        s.scenario = "clean_bright_music_zero_profile";
        s.seed = 316;
        s.signal = "music";
        s.bright = true;
        s.noise_kind = "none";
        s.dehiss = true;
        s.gmin = 0.25;
        s.band_lo = 4000.0;
        s.band_hi = 12000.0;
        s.metric_lo = 4000.0;
        s.metric_hi = 12000.0;
        s.decision = "oracle_profile_from_quiet_support_identity";
        s.defect = "noise=none,profile=zeros,band=4-12k";
        s.notes = "clean bright music (high partials) with silent lead; zero profile must be bit-exact";
        s.expectation = "clean_bypass";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_dehiss_weak_mono_48k";
        s.module = "Dehiss";
        s.scenario = "hf_noise_weak";
        s.seed = 317;
        s.signal = "music";
        s.bright = true;
        s.noise_kind = "hf";
        s.noise_rms = 0.01;
        s.dehiss = true;
        s.gmin = 0.1;
        s.band_lo = 4000.0;
        s.band_hi = 12000.0;
        s.metric_lo = 4000.0;
        s.metric_hi = 12000.0;
        s.defect = "hf_noise_rms=0.01,band=4-12k";
        s.notes = "dehiss oracle profile from noisy quiet lead; band 4-12 kHz";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_dehiss_med_mono_44k";
        s.module = "Dehiss";
        s.scenario = "hf_noise_medium_44k";
        s.seed = 318;
        s.fs = 44100.0;
        s.signal = "music";
        s.bright = true;
        s.noise_kind = "hf";
        s.noise_rms = 0.03;
        s.dehiss = true;
        s.gmin = 0.1;
        s.band_lo = 4000.0;
        s.band_hi = 12000.0;
        s.metric_lo = 4000.0;
        s.metric_hi = 12000.0;
        s.defect = "hf_noise_rms=0.03,band=4-12k";
        s.notes = "dehiss medium at 44.1 kHz";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_dehiss_strong_mono_48k";
        s.module = "Dehiss";
        s.scenario = "hf_noise_strong";
        s.seed = 319;
        s.signal = "music";
        s.noise_kind = "hf";
        s.noise_rms = 0.08;
        s.dehiss = true;
        s.gmin = 0.1;
        s.band_lo = 4000.0;
        s.band_hi = 12000.0;
        s.metric_lo = 4000.0;
        s.metric_hi = 12000.0;
        s.defect = "hf_noise_rms=0.08,band=4-12k";
        s.notes = "dehiss strong high-frequency noise";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_dehiss_96k_mono_96k";
        s.module = "Dehiss";
        s.scenario = "hf_noise_medium_96k";
        s.seed = 320;
        s.fs = 96000.0;
        s.signal = "music";
        s.noise_kind = "hf";
        s.noise_rms = 0.04;
        s.dehiss = true;
        s.gmin = 0.1;
        s.band_lo = 6000.0;
        s.band_hi = 18000.0;
        s.metric_lo = 6000.0;
        s.metric_hi = 18000.0;
        s.defect = "hf_noise_rms=0.04,band=6-18k";
        s.notes = "dehiss at 96 kHz";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_dehiss_variable_mono_48k";
        s.module = "Dehiss";
        s.scenario = "hf_noise_variable_ramp";
        s.seed = 321;
        s.signal = "music";
        s.noise_kind = "variable_hf";
        s.noise_rms = 0.03;
        s.dehiss = true;
        s.gmin = 0.1;
        s.band_lo = 4000.0;
        s.band_hi = 12000.0;
        s.metric_lo = 4000.0;
        s.metric_hi = 12000.0;
        s.defect = "hf_noise_ramp_rms=0.03,band=4-12k";
        s.notes = "nonstationary high-frequency noise; stationary profile limit";
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_dehiss_stereo_48k";
        s.module = "Dehiss";
        s.scenario = "hf_noise_stereo";
        s.seed = 322;
        s.channels = 2;
        s.signal = "music";
        s.bright = true;
        s.noise_kind = "hf";
        s.noise_rms = 0.03;
        s.dehiss = true;
        s.gmin = 0.1;
        s.band_lo = 4000.0;
        s.band_hi = 12000.0;
        s.metric_lo = 4000.0;
        s.metric_hi = 12000.0;
        s.defect = "hf_noise_rms=0.03,band=4-12k";
        s.notes = "stereo correlated music with independent high-frequency noise";
        s.stereo_decorrelated = false;
        add(s);
    }
    {
        NoiseSpec s;
        s.id = "nz_dehiss_plate_transient_confounder_48k";
        s.module = "Dehiss";
        s.scenario = "clean_percussive_profile_confounder";
        s.seed = 323;
        s.frames = 8192;
        s.lead = 0;
        s.signal = "percussive_bright";
        s.noise_kind = "none";
        s.dehiss = true;
        s.gmin = 0.25;
        s.band_lo = 4000.0;
        s.band_hi = 12000.0;
        s.support_end = 1024;
        s.metric_lo = 4000.0;
        s.metric_hi = 12000.0;
        s.decision = "oracle_profile_from_percussive_support";
        s.defect = "noise=none,profile_from_clean_percussion,band=4-12k";
        s.notes = "confounder: profiles/high-frequency clean percussive attacks look like hiss to oracle";
        s.expectation = "clean_confounder";
        add(s);
    }

    for (const auto& s : specs) {
        bench.guarded(s.module, s.id, [&] {
            const auto t0 = std::chrono::steady_clock::now();
            Audio clean = make_audio(s.fs, s.channels, s.frames);
            auto fill_signal = [&](std::size_t ch) {
                Rng rng(s.seed + 41U * ch);
                std::vector<double>& x = clean.ch[ch];
                if (s.signal == "music" || s.signal == "percussive_bright") {
                    if (s.signal == "music") {
                        x = synth_music(s.fs, s.frames, s.seed + 1000U * ch, ch == 0 ? 0.45 : 0.35, s.bright);
                        if (ch > 0 && !s.stereo_decorrelated && s.channels == 2) {
                            const auto other = synth_music(s.fs, s.frames, s.seed + 1000U * ch + 77U, 0.3, false);
                            const auto base = synth_music(s.fs, s.frames, s.seed, 0.45, s.bright);
                            for (std::size_t i = 0; i < s.frames; ++i) {
                                x[i] = 0.75 * base[i] + 0.25 * other[i];
                            }
                        }
                    } else {
                        x = synth_percussive(s.fs, s.frames, s.seed + 1000U * ch, 0.55, nullptr);
                    }
                } else if (s.signal == "sine_low") {
                    const double detune = ch == 0 ? 0.0 : 1.7;
                    for (std::size_t i = 0; i < s.frames; ++i) {
                        const double t = static_cast<double>(i) / s.fs;
                        x[i] = 0.06 * std::sin(2.0 * kTruePi * (55.3 + detune) * t + 0.2 * static_cast<double>(ch)) +
                            0.025 * std::sin(2.0 * kTruePi * (81.7 + detune) * t + 0.4);
                    }
                } else if (s.signal == "silence") {
                    std::fill(x.begin(), x.end(), 0.0);
                } else if (s.signal == "decay_tail") {
                    for (std::size_t i = 0; i < s.frames; ++i) {
                        const double t = static_cast<double>(i) / s.fs;
                        x[i] = 0.05 * std::sin(2.0 * kTruePi * 220.0 * t) +
                            0.04 * std::sin(2.0 * kTruePi * 329.6 * t + 0.6);
                    }
                    double lp = 0.0;
                    const std::array<std::size_t, 6> events{1200, 2400, 3600, 4800, 6000, 7200};
                    for (const std::size_t pos : events) {
                        if (pos + 8 >= s.frames) continue;
                        for (std::size_t j = 0; j < 1024 && pos + j < s.frames; ++j) {
                            const double env = std::exp(-static_cast<double>(j) / 160.0);
                            lp = 0.82 * lp + 0.18 * rng.normal();
                            const double t = static_cast<double>(j) / s.fs;
                            x[pos + j] += env * (0.22 * std::sin(2.0 * kTruePi * 196.0 * t) + 0.12 * lp);
                        }
                    }
                }
            };
            for (std::size_t c = 0; c < s.channels; ++c) fill_signal(c);
            if (s.lead > 0) {
                for (std::size_t c = 0; c < s.channels; ++c) apply_quiet_lead(clean.ch[c], s.lead, 256);
            }
            require(all_finite(clean), "noise clean not finite");

            Audio input = clone_audio(clean);
            if (s.noise_kind != "none") {
                for (std::size_t c = 0; c < s.channels; ++c) {
                    Rng rng(s.seed + 900U + 17U * c);
                    std::vector<double> noise(s.frames, 0.0);
                    if (s.noise_kind == "white") {
                        noise = white_noise(s.frames, s.noise_rms, rng);
                    } else if (s.noise_kind == "colored") {
                        noise = colored_noise(s.frames, s.noise_rms, rng);
                    } else if (s.noise_kind == "hf") {
                        noise = hf_noise(s.frames, s.noise_rms, rng);
                    } else if (s.noise_kind == "variable" || s.noise_kind == "variable_hf") {
                        noise = s.noise_kind == "variable" ? white_noise(s.frames, 1.0, rng)
                                                           : hf_noise(s.frames, 1.0, rng);
                        for (std::size_t i = 0; i < s.frames; ++i) {
                            const double u = s.frames > 1 ? static_cast<double>(i) / static_cast<double>(s.frames - 1) : 0.0;
                            noise[i] *= 0.15 + 0.85 * u * u;
                        }
                        normalize_rms(noise, s.noise_rms);
                    }
                    for (std::size_t i = 0; i < s.frames; ++i) input.ch[c][i] += noise[i];
                }
            }
            require(all_finite(input), "noise input not finite");

            const std::int64_t support_begin = static_cast<std::int64_t>(s.support_begin);
            const std::int64_t support_end = static_cast<std::int64_t>(s.support_end);
            const auto starts = noise_starts_for(support_begin, support_end, kWindow);
            require(!starts.empty(), "no profile starts");
            auto in_spans = const_spans(input);
            auto starts_span = std::span<const std::int64_t>(starts.data(), starts.size());
            std::string notes = s.notes;
            notes += " | window=256,hop=64,starts=" + std::to_string(starts.size()) +
                ",support=[" + std::to_string(s.support_begin) + "," + std::to_string(s.support_end) + ")";

            std::optional<double> max_profile;
            Audio output = make_audio(s.fs, s.channels, s.frames);
            std::string decision = s.decision;
            if (s.mode == "direct" || s.mode == "nt2_neutral" || s.mode == "nt2_best") {
                if (s.mode == "direct") {
                    auto profile = dspi::noise_reference_profile(spans_of(in_spans), s.fs, kWindow,
                        support_begin, support_end, starts_span, kWindow);
                    require(profile.has_value(), "noise_reference_profile rejected");
                    double m = 0.0;
                    for (const double p : *profile) m = std::max(m, std::abs(p));
                    max_profile = m;
                    const std::optional<dspi::NoiseReferenceBand> band = s.dehiss
                        ? std::optional<dspi::NoiseReferenceBand>{dspi::NoiseReferenceBand{s.band_lo, s.band_hi}}
                        : std::nullopt;
                    auto rendered = dspi::noise_reference_crop(spans_of(in_spans), s.fs, kWindow,
                        std::span<const double>(*profile), s.gmin, band, 0, static_cast<std::int64_t>(s.frames),
                        kWindow);
                    require(rendered.has_value() && rendered->size() == s.channels,
                        "noise_reference_crop rejected");
                    for (std::size_t c = 0; c < s.channels; ++c) output.ch[c] = (*rendered)[c];
                    notes += ",mode=direct,gmin=" + std::to_string(s.gmin) + ",profile_maxabs=" + std::to_string(m);
                } else {
                    const std::array<dspi::NoiseBankSupport, 1> supports{{{support_begin, support_end}}};
                    const std::array<std::size_t, 1> lengths{starts.size()};
                    const std::size_t bins = static_cast<std::size_t>(kWindow / 2) + 1;
                    const dspi::NoiseBankBudget bankCaps{1, starts.size(), bins * starts.size()};
                    const std::size_t tapCap = s.frames * s.channels;
                    auto bank = dspi::noise_nb1_reference(spans_of(in_spans), s.fs, kWindow, supports,
                        lengths, bankCaps, kWindow, tapCap);
                    require(bank.has_value() && bank->profiles.size() == 1U, "noise_nb1_reference rejected");
                    double m = 0.0;
                    for (const double p : bank->profiles.front()) m = std::max(m, std::abs(p));
                    max_profile = m;
                    const std::array<double, 1> alphasNeutral{1.0};
                    const std::array<double, 1> floorsNeutral{1.0};
                    const std::array<double, 3> alphasBest{1.0, 1.5, 2.0};
                    const std::array<double, 2> floorsBest{0.1, 0.3};
                    const auto alphas = s.mode == "nt2_neutral"
                        ? std::span<const double>(alphasNeutral)
                        : std::span<const double>(alphasBest);
                    const auto floors = s.mode == "nt2_neutral"
                        ? std::span<const double>(floorsNeutral)
                        : std::span<const double>(floorsBest);
                    const std::array<dspi::NoiseReferenceBand, 1> bands{{dspi::NoiseReferenceBand{s.band_lo, s.band_hi}}};
                    const auto bandsSpan = s.dehiss ? std::span<const dspi::NoiseReferenceBand>(bands)
                                                    : std::span<const dspi::NoiseReferenceBand>();
                    const std::size_t candidates = alphas.size() * floors.size();
                    const dspi::NoiseCandidateCaps caps{candidates, candidates * bins, candidates * s.frames * s.channels};
                    auto bankResult = dspi::noise_nt2_reference(spans_of(in_spans), s.fs, kWindow, *bank,
                        dspi::NoiseCandidateMode::denoise, alphas, floors, bandsSpan, caps, kWindow, tapCap);
                    require(bankResult.has_value() && bankResult->candidates.size() == candidates,
                        "noise_nt2_reference rejected");
                    if (s.mode == "nt2_neutral") {
                        const auto& cand = bankResult->candidates.front();
                        require(cand.validated_neutral && cand.bitwise_identity,
                            "nt2 neutral candidate is not bitwise identity");
                        for (std::size_t c = 0; c < s.channels; ++c) output.ch[c] = cand.pcm[c];
                        notes += ",mode=nt2_neutral,neutral=1,identity=1";
                    } else {
                        double bestRms = std::numeric_limits<double>::infinity();
                        std::size_t bestOrdinal = 0;
                        for (std::size_t k = 0; k < bankResult->candidates.size(); ++k) {
                            const auto& cand = bankResult->candidates[k];
                            Audio ca = make_audio(s.fs, s.channels, s.frames);
                            ca.ch = cand.pcm;
                            const auto e = rms_diff_opt(ca, clean);
                            if (e && *e < bestRms) {
                                bestRms = *e;
                                bestOrdinal = k;
                            }
                        }
                        require(std::isfinite(bestRms), "nt2 best candidate undefined");
                        const auto& best = bankResult->candidates[bestOrdinal];
                        for (std::size_t c = 0; c < s.channels; ++c) output.ch[c] = best.pcm[c];
                        notes += ",mode=nt2_best,candidates=" + std::to_string(bankResult->candidates.size()) +
                            ",best_ordinal=" + std::to_string(bestOrdinal) +
                            ",best_alpha_index=" + std::to_string(best.coordinate.alpha) +
                            ",best_floor_index=" + std::to_string(best.coordinate.floor);
                        decision = s.decision;
                    }
                }
                if (max_profile) {
                    notes += ",profile_maxabs=" + std::to_string(*max_profile);
                }
            }
            if (s.dehiss) {
                notes += ",band=[" + std::to_string(s.band_lo) + "," + std::to_string(s.band_hi) + ")";
            }
            require(all_finite(output), "noise output not finite");

            const std::size_t analysis_begin = s.lead < s.frames ? s.lead : 0U;
            const auto module_before = span_band_power_db(input, analysis_begin, s.frames, s.metric_lo, s.metric_hi);
            const auto module_after = span_band_power_db(output, analysis_begin, s.frames, s.metric_lo, s.metric_hi);
            ModuleVals mv{"noise_band_power_db", "dB", module_before, module_after,
                improvement_db(module_before, module_after)};
            const Audio errBefore = difference_audio(input, clean);
            const Audio errAfter = difference_audio(output, clean);
            const auto ev_before = span_band_power_db(errBefore, analysis_begin, s.frames, s.metric_lo, s.metric_hi);
            const auto ev_after = span_band_power_db(errAfter, analysis_begin, s.frames, s.metric_lo, s.metric_hi);
            EvidenceVals ev{"noise_band_residual_error_power_db", ev_before, ev_after,
                improvement_db(ev_before, ev_after)};

            const bool modified = !all_bits_equal(input, output);
            const auto before_rms = rms_diff_opt(input, clean);
            const auto after_rms = rms_diff_opt(output, clean);
            const bool improved = before_rms && after_rms && *after_rms < *before_rms;
            Flags flags;
            if (s.expectation == "clean_bypass") {
                flags.false_positive = modified;
                flags.false_negative = false;
                flags.abstained = false;
            } else if (s.expectation == "clean_confounder") {
                flags.false_positive = modified;
                flags.false_negative = false;
                flags.abstained = false;
            } else {
                flags.repair_success = improved;
                flags.false_negative = !improved;
                flags.false_positive = false;
                flags.abstained = false;
            }
            CaseMeta meta{s.id, s.module, s.scenario, "dsp.internal.noise_reference_profile+crop",
                s.mode == "nt2_best" || s.mode == "nt2_neutral"
                    ? "oracle_assisted_private_reference_bank"
                    : "oracle_assisted_private_reference",
                decision, s.defect, notes, s.seed};
            finalize_row(bench, meta, clean, input, output, mv, ev, {}, flags,
                static_cast<double>(elapsed_ms_since(t0)));
        });
    }
}

std::vector<std::pair<std::size_t, std::size_t>> merge_intervals(
    std::vector<std::pair<std::size_t, std::size_t>> v)
{
    std::sort(v.begin(), v.end());
    std::vector<std::pair<std::size_t, std::size_t>> out;
    for (const auto& r : v) {
        if (r.first >= r.second) continue;
        if (!out.empty() && r.first <= out.back().second) {
            out.back().second = std::max(out.back().second, r.second);
        } else {
            out.push_back(r);
        }
    }
    return out;
}

std::vector<double> tonal_clean(double fs, std::size_t n, std::uint64_t seed, double peak)
{
    Rng rng(seed);
    const double f1 = 173.0 + 47.0 * rng.uniform();
    const double f2 = 311.0 + 61.0 * rng.uniform();
    const double p1 = 2.0 * kTruePi * rng.uniform();
    const double p2 = 2.0 * kTruePi * rng.uniform();
    std::vector<double> x(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / fs;
        x[i] = 0.6 * std::sin(2.0 * kTruePi * f1 * t + p1) +
            0.4 * std::sin(2.0 * kTruePi * f2 * t + p2);
    }
    center_vector(x);
    normalize_peak(x, peak);
    return x;
}

void run_impulse_cases(Bench& bench)
{
    struct ClickDef {
        std::size_t ch = 0;
        std::size_t pos = 0;
        std::size_t len = 1;
        double amp = 0.0;
        int polarity = 1;
        bool selected = true;
    };
    struct ImpulseSpec {
        std::string id;
        std::string module = "Declick";
        std::string scenario;
        std::uint64_t seed = 1;
        double fs = 48000.0;
        std::size_t channels = 1;
        std::size_t frames = 4096;
        std::string clean_kind = "tonal";
        double clean_peak = 0.4;
        std::vector<ClickDef> clicks;
        std::string gen = "explicit";
        std::size_t gen_count = 0;
        double gen_amp_min = 0.05;
        double gen_amp_max = 0.25;
        std::size_t gen_start = 400;
        std::size_t gen_step_min = 35;
        std::size_t gen_step_max = 60;
        std::string decision = "oracle_selected_record_repair";
        std::string defect;
        std::string notes;
        std::string expectation = "defect";
    };
    std::vector<ImpulseSpec> specs;
    auto add = [&](ImpulseSpec s) { specs.push_back(std::move(s)); };

    {
        ImpulseSpec s;
        s.id = "dc_clean_no_click_bypass_48k";
        s.scenario = "clean_no_records_bitwise_bypass";
        s.seed = 401;
        s.clean_kind = "tonal";
        s.decision = "no_proposal_bitwise_bypass";
        s.defect = "click=none,records=empty";
        s.notes = "clean two-tone; no records/selected; reference must return bit-exact copy";
        s.expectation = "clean_bypass";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_positive_single_48k";
        s.scenario = "isolated_positive_click_len1";
        s.seed = 402;
        s.clicks = {ClickDef{0, 1500, 1, 0.8, 1, true}};
        s.defect = "click_pos=1500,len=1,amp=+0.8";
        s.notes = "oracle-selected isolated positive click";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_negative_single_48k";
        s.scenario = "isolated_negative_click_len1";
        s.seed = 403;
        s.clicks = {ClickDef{0, 1800, 1, 0.8, -1, true}};
        s.defect = "click_pos=1800,len=1,amp=-0.8";
        s.notes = "oracle-selected isolated negative click";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_multisample_4_48k";
        s.scenario = "multi_sample_click_len4";
        s.seed = 404;
        s.clicks = {ClickDef{0, 1500, 4, 0.6, 1, true}};
        s.defect = "click_pos=1500,len=4,amp=+0.6";
        s.notes = "oracle-selected 4-sample click";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_long_7_44k";
        s.scenario = "long_click_len7_44k";
        s.seed = 405;
        s.fs = 44100.0;
        s.frames = 4096;
        s.clicks = {ClickDef{0, 2000, 7, 0.5, -1, true}};
        s.defect = "click_pos=2000,len=7,amp=-0.5";
        s.notes = "oracle-selected 7-sample click at 44.1 kHz";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_weak_48k";
        s.scenario = "weak_click";
        s.seed = 406;
        s.clicks = {ClickDef{0, 1600, 1, 0.12, 1, true}};
        s.defect = "click_pos=1600,len=1,amp=+0.12";
        s.notes = "weak isolated click";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_96k_96k";
        s.scenario = "isolated_click_96k";
        s.seed = 407;
        s.fs = 96000.0;
        s.frames = 8192;
        s.clicks = {ClickDef{0, 3000, 2, 0.7, 1, true}};
        s.defect = "click_pos=3000,len=2,amp=+0.7";
        s.notes = "96 kHz supported-rate coverage";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_two_one_selected_48k";
        s.scenario = "two_clicks_one_selected";
        s.seed = 408;
        s.clicks = {ClickDef{0, 1200, 1, 0.7, 1, true}, ClickDef{0, 2600, 1, 0.6, -1, false}};
        s.defect = "clicks@1200(sel),2600(unselected)";
        s.notes = "unselected click must remain bit-exact; selected region repaired";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_two_both_selected_48k";
        s.scenario = "two_clicks_both_selected";
        s.seed = 409;
        s.clicks = {ClickDef{0, 1200, 1, 0.7, 1, true}, ClickDef{0, 2600, 1, 0.6, -1, true}};
        s.defect = "clicks@1200,2600 both selected";
        s.notes = "two separate oracle-selected clicks";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_stereo_left_only_48k";
        s.scenario = "stereo_click_left_only";
        s.seed = 410;
        s.channels = 2;
        s.clean_peak = 0.35;
        s.clicks = {ClickDef{0, 1500, 1, 0.7, 1, true}};
        s.defect = "click_left@1500,amp=+0.7";
        s.notes = "stereo; right channel must remain bit-exact";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_stereo_both_48k";
        s.scenario = "stereo_click_both_channels";
        s.seed = 411;
        s.channels = 2;
        s.clean_peak = 0.35;
        s.clicks = {ClickDef{0, 1400, 1, 0.7, 1, true}, ClickDef{1, 2300, 1, 0.6, -1, true}};
        s.defect = "click_L@1400,click_R@2300";
        s.notes = "stereo independent clicks, channel-major records";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_legit_attack_confounder_48k";
        s.scenario = "clean_attack_marked_as_click";
        s.seed = 412;
        s.clean_kind = "percussive";
        s.clean_peak = 0.55;
        s.gen = "percussive_texture";
        s.decision = "oracle_marks_legit_attack";
        s.defect = "clean percussive attack,record amp=0";
        s.notes = "confounder: legit percussive attack marked as record; reconstruction expected to alter clean";
        s.expectation = "clean_confounder";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_near_edge_rejected_48k";
        s.scenario = "click_too_close_to_boundary";
        s.seed = 413;
        s.clicks = {ClickDef{0, 1, 1, 0.7, 1, true}};
        s.decision = "reference_rejected_boundary";
        s.defect = "click_pos=1,len=1,amp=+0.7";
        s.notes = "min flank 8; domain begins at 0; boundary record must be rejected by geometry";
        s.expectation = "defect_expected_reject";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_boundary_feasible_2048_48k";
        s.scenario = "short_buffer_feasible_click";
        s.seed = 414;
        s.frames = 2048;
        s.clicks = {ClickDef{0, 1000, 1, 0.7, 1, true}};
        s.defect = "click_pos=1000,len=1,amp=+0.7,N=2048";
        s.notes = "short 2048-frame buffer; feasible flanks";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dc_click_music_multitone_48k";
        s.scenario = "click_on_multitone_music";
        s.seed = 415;
        s.clean_kind = "music";
        s.clean_peak = 0.4;
        s.clicks = {ClickDef{0, 1500, 1, 0.7, 1, true}};
        s.defect = "click_pos=1500,len=1,amp=+0.7,clean=multitone";
        s.notes = "order-4 AR model against six-partial synthetic music; diagnostic limit";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dk_crackle_irregular_train_48k";
        s.module = "Decrackle";
        s.scenario = "irregular_crackle_train";
        s.seed = 430;
        s.frames = 8192;
        s.clean_peak = 0.4;
        s.gen = "irregular";
        s.gen_count = 24;
        s.gen_amp_min = 0.08;
        s.gen_amp_max = 0.3;
        s.gen_step_min = 45;
        s.gen_step_max = 180;
        s.defect = "24 irregular microimpulses len1-2 amp0.08-0.3";
        s.notes = "oracle-selected irregular crackle train";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dk_crackle_dense_48k";
        s.module = "Decrackle";
        s.scenario = "dense_regular_crackle_train";
        s.seed = 431;
        s.frames = 8192;
        s.clean_peak = 0.4;
        s.gen = "even";
        s.gen_count = 48;
        s.gen_amp_min = 0.1;
        s.gen_amp_max = 0.25;
        s.gen_start = 400;
        s.gen_step_min = 24;
        s.gen_step_max = 24;
        s.defect = "48 microimpulses spacing=24 amp0.1-0.25";
        s.notes = "dense crackle train, one record per microimpulse";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dk_crackle_weak_micro_48k";
        s.module = "Decrackle";
        s.scenario = "weak_micro_crackle";
        s.seed = 432;
        s.frames = 8192;
        s.clean_peak = 0.35;
        s.gen = "irregular";
        s.gen_count = 20;
        s.gen_amp_min = 0.04;
        s.gen_amp_max = 0.12;
        s.gen_step_min = 60;
        s.gen_step_max = 200;
        s.defect = "20 weak microimpulses amp0.04-0.12";
        s.notes = "weak micro-crackle near signal level";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dk_crackle_stereo_48k";
        s.module = "Decrackle";
        s.scenario = "stereo_independent_crackle";
        s.seed = 433;
        s.channels = 2;
        s.frames = 8192;
        s.clean_peak = 0.35;
        s.gen = "irregular";
        s.gen_count = 14;
        s.gen_amp_min = 0.08;
        s.gen_amp_max = 0.25;
        s.gen_step_min = 70;
        s.gen_step_max = 230;
        s.defect = "14 microimpulses per channel";
        s.notes = "stereo; independent trains per channel";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dk_crackle_96k_96k";
        s.module = "Decrackle";
        s.scenario = "irregular_crackle_96k";
        s.seed = 435;
        s.fs = 96000.0;
        s.frames = 8192;
        s.clean_peak = 0.4;
        s.gen = "irregular";
        s.gen_count = 20;
        s.gen_amp_min = 0.08;
        s.gen_amp_max = 0.28;
        s.gen_step_min = 90;
        s.gen_step_max = 260;
        s.defect = "20 microimpulses at 96k";
        s.notes = "96 kHz supported-rate coverage";
        add(s);
    }
    {
        ImpulseSpec s;
        s.id = "dk_crackle_percussive_texture_confounder_48k";
        s.module = "Decrackle";
        s.scenario = "clean_percussive_texture_marked";
        s.seed = 434;
        s.frames = 8192;
        s.clean_kind = "percussive";
        s.clean_peak = 0.55;
        s.gen = "percussive_texture";
        s.decision = "oracle_marks_percussive_texture";
        s.defect = "clean percussive onsets marked as records,amp=0";
        s.notes = "confounder: legit percussive texture marked as crackle; expected clean degradation";
        s.expectation = "clean_confounder";
        add(s);
    }

    const dspi::ImpulseReferenceParameters params{4, 64, 8, 8, 32, 1.0e-4, 1.0e-10, 8192, 131072, false};

    for (const auto& s : specs) {
        bench.guarded(s.module, s.id, [&] {
            const auto t0 = std::chrono::steady_clock::now();
            Audio clean = make_audio(s.fs, s.channels, s.frames);
            std::vector<std::size_t> attacks;
            for (std::size_t c = 0; c < s.channels; ++c) {
                if (s.clean_kind == "tonal") {
                    clean.ch[c] = tonal_clean(s.fs, s.frames, s.seed + 100U * c, s.clean_peak);
                } else if (s.clean_kind == "music") {
                    clean.ch[c] = synth_music(s.fs, s.frames, s.seed + 100U * c, s.clean_peak, false);
                } else if (s.clean_kind == "percussive") {
                    clean.ch[c] = synth_percussive(s.fs, s.frames, s.seed + 100U * c, s.clean_peak,
                        c == 0 ? &attacks : nullptr);
                }
            }
            require(all_finite(clean), "impulse clean not finite");

            std::vector<ClickDef> defs = s.clicks;
            if (s.gen == "irregular" || s.gen == "even") {
                for (std::size_t ch = 0; ch < s.channels; ++ch) {
                    Rng rng(s.seed + 501U + 97U * ch);
                    std::size_t pos = s.gen_start;
                    for (std::size_t k = 0; k < s.gen_count; ++k) {
                        if (k > 0) {
                            const std::size_t step = s.gen_step_min +
                                static_cast<std::size_t>(rng.uniform() *
                                    static_cast<double>(s.gen_step_max - s.gen_step_min + 1));
                            pos += std::min(step, s.gen_step_max);
                        }
                        if (pos + 4 >= s.frames) break;
                        const std::size_t len = s.gen == "even" ? 1U : (rng.uniform() < 0.3 ? 2U : 1U);
                        const double amp = s.gen_amp_min +
                            (s.gen_amp_max - s.gen_amp_min) * rng.uniform();
                        const int pol = rng.uniform() < 0.5 ? 1 : -1;
                        defs.push_back(ClickDef{ch, pos, len, amp, pol, true});
                    }
                }
            } else if (s.gen == "percussive_texture") {
                for (std::size_t k = 0; k < attacks.size(); ++k) {
                    const std::size_t pos = attacks[k] >= 2 ? attacks[k] - 1 : attacks[k];
                    if (pos + 4 < s.frames) {
                        defs.push_back(ClickDef{0, pos, 4, 0.0, 1, true});
                    }
                }
            }
            std::sort(defs.begin(), defs.end(), [](const ClickDef& a, const ClickDef& b) {
                return a.ch != b.ch ? a.ch < b.ch : a.pos < b.pos;
            });
            for (std::size_t k = 1; k < defs.size(); ++k) {
                if (defs[k].ch == defs[k - 1].ch && defs[k - 1].pos + defs[k - 1].len > defs[k].pos) {
                    throw std::runtime_error("overlapping click definitions");
                }
            }

            Audio input = clone_audio(clean);
            for (const auto& d : defs) {
                if (d.amp == 0.0) continue;
                for (std::size_t j = 0; j < d.len && d.pos + j < s.frames; ++j) {
                    const double env = d.len == 1 ? 1.0 : std::exp(-static_cast<double>(j) / 1.4);
                    const double sign = (j % 2 == 0) ? 1.0 : -1.0;
                    input.ch[d.ch][d.pos + j] += static_cast<double>(d.polarity) * d.amp * env * sign;
                }
            }
            require(all_finite(input), "impulse input not finite");

            std::vector<dspi::ImpulseReferenceRecord> records;
            std::vector<std::uint8_t> selected;
            std::vector<dspi::ImpulseReferenceDomain> domains;
            for (std::size_t c = 0; c < s.channels; ++c) {
                domains.push_back(dspi::ImpulseReferenceDomain{c, 0, static_cast<std::int64_t>(s.frames)});
            }
            std::vector<std::pair<std::size_t, std::size_t>> selectedRegions;
            for (const auto& d : defs) {
                records.push_back(dspi::ImpulseReferenceRecord{d.ch, static_cast<std::int64_t>(d.pos),
                    static_cast<std::int64_t>(d.pos + d.len)});
                selected.push_back(d.selected ? 1U : 0U);
                if (d.selected) selectedRegions.emplace_back(d.pos, d.pos + d.len);
            }
            const auto regionVec = merge_intervals(selectedRegions);
            auto in_spans = const_spans(input);
            auto rendered = dspi::impulse_reference_crop(spans_of(in_spans), s.fs, records, domains,
                std::span<const std::uint8_t>(selected), params, 0, static_cast<std::int64_t>(s.frames));
            const bool rejected = !rendered;
            Audio output = make_audio(s.fs, s.channels, s.frames);
            if (rejected) {
                output = clone_audio(input);
            } else {
                require(rendered->size() == s.channels, "impulse output channels mismatch");
                for (std::size_t c = 0; c < s.channels; ++c) {
                    require((*rendered)[c].size() == s.frames, "impulse output size mismatch");
                    output.ch[c] = (*rendered)[c];
                }
            }
            require(all_finite(output), "impulse output not finite");

            bool unselectedExact = true;
            std::size_t selectedCount = 0;
            for (std::size_t k = 0; k < defs.size(); ++k) {
                if (defs[k].selected) {
                    ++selectedCount;
                    continue;
                }
                for (std::size_t j = 0; j < defs[k].len; ++j) {
                    if (!bit_equal(output.ch[defs[k].ch][defs[k].pos + j],
                            input.ch[defs[k].ch][defs[k].pos + j])) {
                        unselectedExact = false;
                    }
                }
            }
            bool rightExact = true;
            if (s.channels == 2 && defs.size() == 1 && defs.front().ch == 0) {
                for (std::size_t i = 0; i < s.frames; ++i) {
                    if (!bit_equal(output.ch[1][i], input.ch[1][i])) rightExact = false;
                }
            }

            auto metricRegions = regionVec;
            if (metricRegions.empty()) {
                for (const auto& d : defs) metricRegions.emplace_back(d.pos, d.pos + d.len);
                metricRegions = merge_intervals(metricRegions);
                if (metricRegions.empty()) metricRegions.emplace_back(0U, s.frames);
            }
            const auto module_before = region_error_rms_db(input, clean, metricRegions);
            const auto module_after = region_error_rms_db(output, clean, metricRegions);
            ModuleVals mv{"click_region_error_rms_db", "dB", module_before, module_after,
                improvement_db(module_before, module_after)};
            const auto inputRms = rms_diff_opt(input, clean);
            const auto outputRms = rms_diff_opt(output, clean);
            const auto ev_before = inputRms ? linear_to_db(*inputRms, 20.0) : std::nullopt;
            const auto ev_after = outputRms ? linear_to_db(*outputRms, 20.0) : std::nullopt;
            EvidenceVals ev{"full_file_error_rms_db", ev_before, ev_after,
                improvement_db(ev_before, ev_after)};

            const bool modified = !all_bits_equal(input, output);
            const auto before_rms = rms_diff_opt(input, clean);
            const auto after_rms = rms_diff_opt(output, clean);
            const bool improved = before_rms && after_rms && *after_rms < *before_rms;
            Flags flags;
            if (s.expectation == "clean_bypass") {
                flags.false_positive = modified;
                flags.false_negative = false;
                flags.abstained = false;
            } else if (s.expectation == "clean_confounder") {
                flags.false_positive = modified;
                flags.false_negative = false;
                flags.abstained = false;
            } else if (s.expectation == "defect_expected_reject") {
                flags.repair_success = rejected ? false : improved;
                flags.abstained = rejected;
                flags.false_negative = true;
                flags.false_positive = false;
            } else {
                flags.repair_success = !rejected && improved;
                flags.abstained = rejected;
                flags.false_negative = !improved;
                flags.false_positive = false;
            }
            const std::string decision = rejected ? "reference_rejected" : s.decision;
            std::string notes = s.notes;
            notes += " | order=4,min_training_rows=64,min_flank=8,max_record=8,max_component=32";
            notes += ",records=" + std::to_string(records.size()) +
                ",selected=" + std::to_string(selectedCount) +
                ",unselected_records_bitexact=" + (unselectedExact ? "1" : "0");
            if (s.channels == 2 && defs.size() == 1 && defs.front().ch == 0) {
                notes += ",right_channel_bitexact=" + std::string(rightExact ? "1" : "0");
            }
            if (rejected) {
                notes += ",reference_returned_nullopt";
            }
            CaseMeta meta{s.id, s.module, s.scenario, "dsp.internal.impulse_reference_crop",
                "oracle_assisted_private_reference", decision, s.defect, notes, s.seed};
            finalize_row(bench, meta, clean, input, output, mv, ev, regionVec, flags,
                static_cast<double>(elapsed_ms_since(t0)));
        });
    }
}

std::optional<double> bench_cos64(double theta) noexcept
{
    if (!std::isfinite(theta)) return std::nullopt;
    const double v = std::cos(theta);
    return std::isfinite(v) ? std::optional<double>(v) : std::nullopt;
}

std::vector<dsp::DeclipH10Region> find_clip_regions(const Audio& clean, const Audio& input, double rail)
{
    std::vector<dsp::DeclipH10Region> out;
    for (std::size_t c = 0; c < clean.channels(); ++c) {
        std::size_t i = 0;
        while (i < clean.frames()) {
            const bool pos = input.ch[c][i] >= rail && clean.ch[c][i] > rail;
            const bool neg = input.ch[c][i] <= -rail && clean.ch[c][i] < -rail;
            if (!pos && !neg) {
                ++i;
                continue;
            }
            const std::size_t begin = i;
            while (i < clean.frames()) {
                const bool p2 = input.ch[c][i] >= rail && clean.ch[c][i] > rail;
                const bool n2 = input.ch[c][i] <= -rail && clean.ch[c][i] < -rail;
                if ((pos && !p2) || (neg && !n2)) break;
                ++i;
            }
            out.push_back(dsp::DeclipH10Region{c, static_cast<std::int64_t>(begin),
                static_cast<std::int64_t>(i), pos ? dsp::DeclipH10Polarity::positive
                                                   : dsp::DeclipH10Polarity::negative});
        }
    }
    return out;
}


void run_declip_cases(Bench& bench)
{
    struct DeclipSpec {
        std::string id;
        std::string scenario;
        std::uint64_t seed = 1;
        double fs = 48000.0;
        std::size_t channels = 1;
        std::size_t frames = 8192;
        std::string signal = "music";
        double sine_freq = 440.0;
        double clean_peak = 1.3;
        double rail = 1.0;
        bool clip = true;
        bool proposal_only = false;
        bool left_only = false;
        std::int64_t context_cap = 64;
        std::size_t order = 4;
        std::size_t support_ratio = 2;
        std::size_t max_repair_frames = 128;
        std::size_t region_cap = 128;
        double peak_ratio = 2.0;
        double energy_ratio = 4.0;
        double burg_ridge = 0.25;
        std::string decision = "oracle_evidence_candidate_sequential";
        std::string defect;
        std::string notes;
        std::string expectation = "defect";
    };
    std::vector<DeclipSpec> specs;
    auto add = [&](DeclipSpec s) { specs.push_back(std::move(s)); };
    {
        DeclipSpec s;
        s.id = "declip_clean_legit_peak_rejected_48k";
        s.scenario = "clean_legitimate_peak_proposal_rejected";
        s.seed = 501;
        s.frames = 4096;
        s.signal = "music";
        s.clean_peak = 0.85;
        s.clip = false;
        s.proposal_only = true;
        s.decision = "proposal_rejected_evidence";
        s.defect = "clean_peak=0.85,rail=1.0,proposal_on_peak";
        s.notes = "picchi legittimi non clippati: oracle proposal with rail 1.0 must be withheld by CE2/CC2";
        s.expectation = "clean_rejected";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_sym_music_48k";
        s.scenario = "symmetric_hard_clip_music";
        s.seed = 502;
        s.signal = "music";
        s.clean_peak = 1.35;
        s.defect = "hard_clip=+/-1.0,symmetric,multitone_music";
        s.notes = "oracle ground-truth latent and rail; sequential Burg/Hermite reference";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_sym_music_44k";
        s.scenario = "symmetric_hard_clip_music_44k";
        s.seed = 503;
        s.fs = 44100.0;
        s.signal = "music";
        s.clean_peak = 1.35;
        s.defect = "hard_clip=+/-1.0,symmetric";
        s.notes = "44.1 kHz coverage";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_sym_music_96k";
        s.scenario = "symmetric_hard_clip_music_96k";
        s.seed = 504;
        s.fs = 96000.0;
        s.signal = "music";
        s.clean_peak = 1.35;
        s.defect = "hard_clip=+/-1.0,symmetric";
        s.notes = "96 kHz coverage";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_asym_positive_48k";
        s.scenario = "asymmetric_positive_only_clip";
        s.seed = 505;
        s.signal = "asymmetric";
        s.clean_peak = 1.35;
        s.defect = "hard_clip=+/-1.0,positive-only clipping";
        s.notes = "asymmetric waveform with positive bias; positive records only";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_long_plateau_sine440_48k";
        s.scenario = "long_plateau_sine";
        s.seed = 506;
        s.frames = 4096;
        s.signal = "sine";
        s.sine_freq = 440.0;
        s.clean_peak = 1.25;
        s.defect = "sine440_peak=1.25,clip=1.0,long_plateau";
        s.notes = "clipped runs around each sine peak (long plateau)";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_short_plateau_sine2000_48k";
        s.scenario = "short_plateau_high_frequency_sine";
        s.seed = 507;
        s.frames = 4096;
        s.signal = "sine";
        s.sine_freq = 2000.0;
        s.clean_peak = 1.2;
        s.defect = "sine2000_peak=1.2,clip=1.0,short_plateau";
        s.notes = "short clipped runs";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_weak_clip_48k";
        s.scenario = "weak_clipping";
        s.seed = 508;
        s.signal = "music";
        s.clean_peak = 1.03;
        s.defect = "hard_clip=+/-1.0,clean_peak=1.03,weak";
        s.notes = "weak clipping; small latent excess";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_stereo_decorrelated_48k";
        s.scenario = "stereo_decorrelated_clipping";
        s.seed = 509;
        s.channels = 2;
        s.signal = "music";
        s.clean_peak = 1.3;
        s.defect = "hard_clip=+/-1.0,both_channels,decorrelated";
        s.notes = "independent clean music per channel";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_stereo_left_only_48k";
        s.scenario = "stereo_left_channel_only_clipping";
        s.seed = 510;
        s.channels = 2;
        s.signal = "music";
        s.clean_peak = 1.3;
        s.left_only = true;
        s.defect = "hard_clip=+/-1.0,left_peak=1.3,right_peak=0.8";
        s.notes = "right channel has no clipped samples and must remain bit-exact";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_tonal_isolated_sym_48k";
        s.scenario = "two_sine_isolated_clipping";
        s.seed = 513;
        s.signal = "tonal";
        s.clean_peak = 1.35;
        s.defect = "hard_clip=+/-1.0,two_sine_clean";
        s.notes = "two-sinusoid clean matches order-4 AR; isolated peaks with wide context";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_tonal_weak_isolated_48k";
        s.scenario = "two_sine_weak_isolated_clipping";
        s.seed = 514;
        s.signal = "tonal";
        s.clean_peak = 1.06;
        s.defect = "hard_clip=+/-1.0,two_sine_clean_peak=1.06";
        s.notes = "weak isolated clipping on two-sinusoid clean";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_tonal_isolated_sym_lowridge_48k";
        s.scenario = "two_sine_isolated_clipping_low_burg_ridge";
        s.seed = 513;
        s.signal = "tonal";
        s.clean_peak = 1.35;
        s.burg_ridge = 1.0e-6;
        s.defect = "hard_clip=+/-1.0,two_sine_clean,burg_ridge=1e-6";
        s.notes = "configuration sensitivity: low Burg ridge versus 0.25 baseline";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_tonal_weak_isolated_lowridge_48k";
        s.scenario = "two_sine_weak_isolated_clipping_low_burg_ridge";
        s.seed = 514;
        s.signal = "tonal";
        s.clean_peak = 1.06;
        s.burg_ridge = 1.0e-6;
        s.defect = "hard_clip=+/-1.0,two_sine_peak=1.06,burg_ridge=1e-6";
        s.notes = "weak isolated clipping with low Burg ridge";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_sym_music_lowridge_48k";
        s.scenario = "symmetric_hard_clip_music_low_burg_ridge";
        s.seed = 502;
        s.signal = "music";
        s.clean_peak = 1.35;
        s.burg_ridge = 1.0e-6;
        s.defect = "hard_clip=+/-1.0,symmetric,burg_ridge=1e-6";
        s.notes = "configuration sensitivity: low Burg ridge versus 0.25 baseline";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_long_plateau_sine440_hermite_48k";
        s.scenario = "long_plateau_hermite_support_route";
        s.seed = 515;
        s.frames = 4096;
        s.signal = "sine";
        s.sine_freq = 440.0;
        s.clean_peak = 1.25;
        s.support_ratio = 4;
        s.defect = "sine440_peak=1.25,clip=1.0,support_ratio=4";
        s.notes = "explicit support_ratio=4 makes truncated flanks insufficient; Hermite-support route";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_long_buffer_music_44k";
        s.scenario = "long_buffer_symmetric_clip";
        s.seed = 511;
        s.fs = 44100.0;
        s.frames = 16384;
        s.signal = "music";
        s.clean_peak = 1.3;
        s.defect = "hard_clip=+/-1.0,N=16384";
        s.notes = "longer synthetic buffer";
        add(s);
    }
    {
        DeclipSpec s;
        s.id = "declip_short_buffer_sine_2048_48k";
        s.scenario = "short_buffer_boundary";
        s.seed = 512;
        s.frames = 2048;
        s.signal = "sine";
        s.sine_freq = 440.0;
        s.clean_peak = 1.25;
        s.defect = "hard_clip=+/-1.0,N=2048";
        s.notes = "short 2048-frame buffer boundary";
        add(s);
    }

    const bool rnOk = dspi::declip_reference_rn_environment();
    const dspi::DeclipPrivateFallbackSpec fallback{2.0, 4.0};

    for (const auto& s : specs) {
        bench.guarded("Declip", s.id, [&] {
            const auto t0 = std::chrono::steady_clock::now();
            const dspi::DeclipPrivateBurgSpec burg{s.burg_ridge, 0.0, 1.0, &bench_cos64};
            Audio clean = make_audio(s.fs, s.channels, s.frames);
            for (std::size_t c = 0; c < s.channels; ++c) {
                const double peak = (s.channels == 2 && c == 1 && s.left_only) ? 0.80 : s.clean_peak;
                if (s.signal == "music") {
                    clean.ch[c] = synth_music(s.fs, s.frames, s.seed + 211U * c, peak, false);
                } else if (s.signal == "tonal") {
                    clean.ch[c] = tonal_clean(s.fs, s.frames, s.seed + 211U * c, peak);
                } else if (s.signal == "sine") {
                    std::vector<double> x(s.frames, 0.0);
                    const double phase = 0.3 + 0.7 * static_cast<double>(c);
                    for (std::size_t i = 0; i < s.frames; ++i) {
                        const double t = static_cast<double>(i) / s.fs;
                        x[i] = std::sin(2.0 * kTruePi * s.sine_freq * t + phase);
                    }
                    normalize_peak(x, peak);
                    clean.ch[c] = std::move(x);
                } else if (s.signal == "asymmetric") {
                    std::vector<double> x(s.frames, 0.0);
                    for (std::size_t i = 0; i < s.frames; ++i) {
                        const double t = static_cast<double>(i) / s.fs;
                        x[i] = 0.75 * std::sin(2.0 * kTruePi * 223.7 * t) +
                            0.20 * std::sin(2.0 * kTruePi * 447.3 * t + 0.5) + 0.42;
                    }
                    normalize_peak(x, peak);
                    clean.ch[c] = std::move(x);
                } else {
                    throw std::runtime_error("unknown declip signal");
                }
            }
            require(all_finite(clean), "declip clean not finite");

            Audio input = clone_audio(clean);
            if (s.clip) {
                for (std::size_t c = 0; c < s.channels; ++c) {
                    for (std::size_t i = 0; i < s.frames; ++i) {
                        if (input.ch[c][i] > s.rail) input.ch[c][i] = s.rail;
                        else if (input.ch[c][i] < -s.rail) input.ch[c][i] = -s.rail;
                    }
                }
            }
            std::vector<dsp::DeclipH10Region> regions;
            if (s.proposal_only) {
                std::size_t peakIndex = 0;
                double best = 0.0;
                for (std::size_t i = 0; i < s.frames; ++i) {
                    if (std::abs(clean.ch[0][i]) > best) {
                        best = std::abs(clean.ch[0][i]);
                        peakIndex = i;
                    }
                }
                const std::size_t begin = peakIndex > 2 ? peakIndex - 2 : 0;
                const std::size_t end = std::min(s.frames, begin + 4);
                regions.push_back(dsp::DeclipH10Region{0, static_cast<std::int64_t>(begin),
                    static_cast<std::int64_t>(end),
                    clean.ch[0][peakIndex] >= 0.0 ? dsp::DeclipH10Polarity::positive
                                                  : dsp::DeclipH10Polarity::negative});
            } else {
                regions = find_clip_regions(clean, input, s.rail);
            }

            using Gate = dspi::DeclipEvidenceGate;
            dspi::DeclipPrerequisiteInput pre{};
            pre.preflight.fill(Gate::pass);
            pre.authorization = pre.duration = pre.policy = pre.independent_evidence = pre.policy_assessment =
                Gate::pass;
            const dspi::DeclipPostfitPremises review{true, true, true, false, true, true, true,
                Gate::pass, Gate::pass, Gate::pass, Gate::pass, Gate::pass,
                dspi::DeclipPostfitRisk::bounded, Gate::pass, false, true};
            const dspi::DeclipEvidencePremises evPrem{Gate::pass, Gate::pass, Gate::pass, Gate::pass, Gate::pass};

            std::string notes = s.notes;
            notes += " | rn_environment=" + std::string(rnOk ? "1" : "0") +
                ",records=" + std::to_string(regions.size());

            if (s.proposal_only) {
                require(regions.size() == 1U, "proposal record missing");
                const auto& r = regions.front();
                const std::size_t n = static_cast<std::size_t>(r.end - r.begin);
                std::vector<dspi::DeclipEvidenceInterval> latent;
                std::vector<double> radii(n, 0.0);
                latent.reserve(n);
                for (std::size_t j = 0; j < n; ++j) {
                    const double mag = std::abs(clean.ch[r.channel][static_cast<std::size_t>(r.begin) + j]);
                    latent.push_back(dspi::DeclipEvidenceInterval{mag, mag});
                }
                auto tapSpans = const_spans(input);
                const auto ce2 = dspi::declip_ce2_native_reference(spans_of(tapSpans),
                    static_cast<std::uint64_t>(s.fs), r, latent, radii,
                    dspi::DeclipEvidenceInterval{s.rail, s.rail}, evPrem, s.region_cap,
                    s.frames * s.channels);
                notes += ",ce2_status=" + evidence_status_name(ce2.status) +
                    ",ce2_full_strict=" + strict_name(ce2.full_strict);
                const dspi::DeclipPrivateHermiteSpec spec{regions, 0, s.context_cap, s.order,
                    s.support_ratio, s.max_repair_frames,
                    dspi::DeclipReferenceInterval{static_cast<std::size_t>(r.begin),
                        static_cast<std::size_t>(r.end)},
                    100.0, s.peak_ratio, s.energy_ratio, latent, radii,
                    dspi::DeclipEvidenceInterval{s.rail, s.rail}, evPrem, pre, {1.0, 1.0, 1.0}, review,
                    s.region_cap, 2U * s.channels * s.frames, regions.size()};
                auto cand = dspi::declip_private_burg_or_hermite_candidate(spans_of(tapSpans),
                    static_cast<std::uint64_t>(s.fs), spec, burg, fallback);
                const bool rejected = !cand;
                Audio output = make_audio(s.fs, s.channels, s.frames);
                if (cand) {
                    require(cand->pcm.size() == s.channels, "declip proposal pcm channels mismatch");
                    for (std::size_t c = 0; c < s.channels; ++c) output.ch[c] = cand->pcm[c];
                    notes += ",route=" + route_name(cand->route);
                } else {
                    output = clone_audio(input);
                }
                notes += ",proposal_rejected=" + std::string(rejected ? "1" : "0");
                const auto regionVec = merge_intervals({{static_cast<std::size_t>(r.begin),
                    static_cast<std::size_t>(r.end)}});
                require(all_finite(output), "declip proposal output not finite");
                const auto module_before = region_error_rms_db(input, clean, regionVec);
                const auto module_after = region_error_rms_db(output, clean, regionVec);
                ModuleVals mv{"clipped_region_error_rms_db", "dB", module_before, module_after,
                    improvement_db(module_before, module_after)};
                const auto inRms = rms_diff_opt(input, clean);
                const auto outRms = rms_diff_opt(output, clean);
                const auto evb = inRms ? linear_to_db(*inRms, 20.0) : std::nullopt;
                const auto eva = outRms ? linear_to_db(*outRms, 20.0) : std::nullopt;
                EvidenceVals ev{"full_file_error_rms_db", evb, eva, improvement_db(evb, eva)};
                const bool modified = !all_bits_equal(input, output);
                Flags flags;
                flags.false_positive = modified;
                flags.false_negative = false;
                flags.abstained = rejected;
                const std::string decision = rejected ? s.decision : "proposal_unexpectedly_repaired";
                CaseMeta meta{s.id, "Declip", s.scenario,
                    "dsp.internal.declip_ce2_native_reference+declip_private_burg_or_hermite_candidate",
                    "oracle_assisted_private_reference_safety", decision, s.defect, notes, s.seed};
                finalize_row(bench, meta, clean, input, output, mv, ev, regionVec, flags,
                    static_cast<double>(elapsed_ms_since(t0)));
                return;
            }

            require(!regions.empty(), "no clipping regions detected");
            require(dsp::DeclipH10GeometryIndex::build(static_cast<std::int64_t>(s.frames),
                s.channels, regions).has_value(), "declip geometry rejected");
            Audio work = clone_audio(input);
            std::array<std::size_t, 4> routeCounts{0, 0, 0, 0};
            std::size_t repaired = 0;
            std::size_t declined = 0;
            for (std::size_t idx = 0; idx < regions.size(); ++idx) {
                if (!rnOk) {
                    ++declined;
                    continue;
                }
                const auto r = regions[idx];
                const std::size_t n = static_cast<std::size_t>(r.end - r.begin);
                const std::size_t a = static_cast<std::size_t>(r.begin);
                std::vector<dspi::DeclipEvidenceInterval> latent;
                std::vector<double> radii(n, 0.0);
                latent.reserve(n);
                for (std::size_t j = 0; j < n; ++j) {
                    const double mag = std::abs(clean.ch[r.channel][a + j]);
                    latent.push_back(dspi::DeclipEvidenceInterval{mag, mag});
                }
                auto tapSpans = const_spans(work);
                const dspi::DeclipPrivateHermiteSpec spec{regions, idx, s.context_cap, s.order,
                    s.support_ratio, s.max_repair_frames,
                    dspi::DeclipReferenceInterval{a, static_cast<std::size_t>(r.end)},
                    100.0, s.peak_ratio, s.energy_ratio, latent, radii,
                    dspi::DeclipEvidenceInterval{s.rail, s.rail}, evPrem, pre, {1.0, 1.0, 1.0}, review,
                    s.region_cap, 2U * s.channels * s.frames, regions.size()};
                auto cand = dspi::declip_private_burg_or_hermite_candidate(spans_of(tapSpans),
                    static_cast<std::uint64_t>(s.fs), spec, burg, fallback);
                if (!cand) {
                    ++declined;
                    continue;
                }
                require(cand->pcm.size() == s.channels, "declip pcm channels mismatch");
                for (std::size_t c = 0; c < s.channels; ++c) work.ch[c] = cand->pcm[c];
                ++repaired;
                routeCounts[static_cast<std::size_t>(cand->route)]++;
            }
            Audio output = work;
            require(all_finite(output), "declip output not finite");

            std::vector<std::pair<std::size_t, std::size_t>> rawRegions;
            for (const auto& r : regions) {
                rawRegions.emplace_back(static_cast<std::size_t>(r.begin),
                    static_cast<std::size_t>(r.end));
            }
            const auto regionVec = merge_intervals(rawRegions);
            bool rightExact = true;
            if (s.channels == 2 && s.left_only) {
                for (std::size_t i = 0; i < s.frames; ++i) {
                    if (!bit_equal(output.ch[1][i], input.ch[1][i])) rightExact = false;
                }
            }
            const auto module_before = region_error_rms_db(input, clean, regionVec);
            const auto module_after = region_error_rms_db(output, clean, regionVec);
            ModuleVals mv{"clipped_region_error_rms_db", "dB", module_before, module_after,
                improvement_db(module_before, module_after)};
            const auto inRms = rms_diff_opt(input, clean);
            const auto outRms = rms_diff_opt(output, clean);
            const auto evb = inRms ? linear_to_db(*inRms, 20.0) : std::nullopt;
            const auto eva = outRms ? linear_to_db(*outRms, 20.0) : std::nullopt;
            EvidenceVals ev{"full_file_error_rms_db", evb, eva, improvement_db(evb, eva)};

            const bool improved = inRms && outRms && *outRms < *inRms;
            Flags flags;
            flags.repair_success = repaired > 0 && improved;
            flags.false_negative = !improved;
            flags.abstained = repaired == 0;
            flags.false_positive = false;

            notes += ",repaired=" + std::to_string(repaired) +
                ",declined=" + std::to_string(declined) +
                ",route_hermite_support=" + std::to_string(routeCounts[0]) +
                ",route_burg_bilateral=" + std::to_string(routeCounts[1]) +
                ",route_hermite_local_fit=" + std::to_string(routeCounts[2]) +
                ",route_hermite_lpc_guard=" + std::to_string(routeCounts[3]);
            notes += " | context_cap=" + std::to_string(s.context_cap) + ",order=" + std::to_string(s.order) +
                ",support_ratio=" + std::to_string(s.support_ratio) + ",amount=100,peak_ratio=" +
                std::to_string(s.peak_ratio) + ",energy_ratio=" + std::to_string(s.energy_ratio) +
                ",burg={ridge" + std::to_string(s.burg_ridge) +
                ",energy_floor0,reflection1},fallback={2,4},cos64=bench_std_cos_wrapper"
                "; clipping_introduced counts new flat-top equal-sample runs (no relative amplitude gate) not matching input flat runs; preexisting/DC-shifted runs and legacy over-unity samples are separate; amplitude>1 restored peaks are not clipping";
            if (s.channels == 2 && s.left_only) {
                notes += ",right_channel_bitexact=" + std::string(rightExact ? "1" : "0");
            }
            CaseMeta meta{s.id, "Declip", s.scenario,
                "dsp.internal.declip_private_burg_or_hermite_candidate",
                "oracle_assisted_private_reference", s.decision, s.defect, notes, s.seed};
            finalize_row(bench, meta, clean, input, output, mv, ev, regionVec, flags,
                static_cast<double>(elapsed_ms_since(t0)));
        });
    }
}

Audio apply_dc_reference(const Audio& in, std::size_t channels, std::size_t frames, double fs,
    std::array<double, 2>* observedOffsets = nullptr)
{
    auto inBuf = build_buffer(in);
    const auto range = make_range(0, frames);
    const auto view = inBuf.view();
    auto obs = dsp::observe_dc_mean(view, range, range);
    require(obs.has_value(), "combined observe_dc_mean failed");
    std::array<double, 2> offsets{0.0, 0.0};
    for (std::size_t c = 0; c < channels; ++c) {
        require(obs.value()->means_fs[c].has_value(), "combined DC mean missing");
        offsets[c] = *obs.value()->means_fs[c];
    }
    if (observedOffsets) *observedOffsets = offsets;
    const auto layout = channels == 1 ? au::ChannelLayout::MONO_C : au::ChannelLayout::STEREO_LR;
    auto params = dsp::DcCorrectionParameters::create(layout,
        std::span<const double>(offsets.data(), channels));
    require(params.has_value(), "combined DC parameters rejected");
    auto block = core::FrameCount::create(1024);
    require(block.has_value(), "combined block rejected");
    auto out = dsp::materialize_stored_dc_window(*params.value(), range, view, range, range,
        *block.value());
    require(out.has_value(), "combined DC materialize rejected");
    Audio result = make_audio(fs, channels, frames);
    for (std::size_t c = 0; c < channels; ++c) {
        auto plane = out.value()->view().channel(c);
        require(plane.has_value(), "combined DC view channel rejected");
        const auto s = *plane.value();
        result.ch[c].assign(s.begin(), s.end());
    }
    return result;
}

Audio apply_dehum_reference(const Audio& in, double fs, std::size_t frames,
    dsp::EqRouting routing, const std::vector<dsp::DehumSectionPreflight>& sections)
{
    const dsp::DehumT1Geometry region{static_cast<std::int64_t>(frames), 0,
        static_cast<std::int64_t>(frames), 0, 0};
    auto spans = const_spans(in);
    auto rendered = dspi::dehum_reference_crop(spans_of(spans), fs, routing,
        std::span<const dsp::DehumSectionPreflight>(sections.data(), sections.size()),
        region, 0, static_cast<std::int64_t>(frames));
    require(rendered.has_value() && rendered->size() == in.channels(), "combined dehum rejected");
    Audio out = make_audio(fs, in.channels(), frames);
    for (std::size_t c = 0; c < in.channels(); ++c) {
        require((*rendered)[c].size() == frames, "combined dehum size mismatch");
        out.ch[c] = (*rendered)[c];
    }
    return out;
}

void run_combined_cases(Bench& bench)
{
    {
        bench.guarded("Combined", "cmb_dc_dehum_mono_48k", [&] {
            const auto t0 = std::chrono::steady_clock::now();
            const double fs = 48000.0;
            const std::size_t frames = 16384;
            Audio clean = make_audio(fs, 1, frames);
            clean.ch[0] = synth_music(fs, frames, 601, 0.45, false);
            Audio input = clone_audio(clean);
            const auto hum = make_hum(frames, fs, {50.0, 100.0}, {0.03, 0.015}, {0.3, 0.3}, false);
            for (std::size_t i = 0; i < frames; ++i) {
                input.ch[0][i] += hum[i] + 0.04;
            }
            Audio dcOut = apply_dc_reference(input, 1, frames, fs);
            const std::vector<dsp::DehumSectionPreflight> sections{notch_section(50.0), notch_section(100.0)};
            Audio output = apply_dehum_reference(dcOut, fs, frames, dsp::EqRouting::STEREO, sections);

            const auto humBefore = hum_power_db(input, {50.0, 100.0});
            const auto humAfter = hum_power_db(output, {50.0, 100.0});
            ModuleVals mv{"hum_line_power_db", "dB", humBefore, humAfter,
                improvement_db(humBefore, humAfter)};
            auto inBuf = build_buffer(input);
            auto outBuf = build_buffer(output);
            const auto range = make_range(0, frames);
            auto obsIn = dsp::observe_dc_mean(inBuf.view(), range, range);
            auto obsOut = dsp::observe_dc_mean(outBuf.view(), range, range);
            std::optional<double> evb, eva;
            if (obsIn && obsIn.value()->means_fs[0]) evb = linear_to_db(std::abs(*obsIn.value()->means_fs[0]), 20.0);
            if (obsOut && obsOut.value()->means_fs[0]) eva = linear_to_db(std::abs(*obsOut.value()->means_fs[0]), 20.0);
            EvidenceVals ev{"observed_dc_mean_maxabs_db", evb, eva, improvement_db(evb, eva)};
            const auto be = rms_diff_opt(input, clean);
            const auto af = rms_diff_opt(output, clean);
            const bool improved = be && af && *af < *be;
            Flags flags;
            flags.repair_success = improved;
            flags.false_negative = !improved;
            flags.abstained = false;
            flags.false_positive = false;
            std::string notes = "bench composition, not an integrated product path: "
                "observe_dc_mean->materialize_stored_dc_window then dehum_reference_crop notches 50/100; "
                "oracle/explicit settings supplied by bench";
            CaseMeta meta{"cmb_dc_dehum_mono_48k", "Combined", "dc_offset_plus_mains_hum",
                "bench_composed:DC_public_primitive->dehum_private_reference",
                "bench_composed_oracle_assisted", "bench_composed_sequential", "offset=+0.04,hum=50/100",
                notes, 601};
            finalize_row(bench, meta, clean, input, output, mv, ev, {}, flags,
                static_cast<double>(elapsed_ms_since(t0)));
        });
    }
    {
        bench.guarded("Combined", "cmb_hiss_hum_stereo_48k", [&] {
            const auto t0 = std::chrono::steady_clock::now();
            const double fs = 48000.0;
            const std::size_t frames = 16384;
            const std::size_t lead = 1024;
            Audio clean = make_audio(fs, 2, frames);
            clean.ch[0] = synth_music(fs, frames, 611, 0.45, true);
            const auto other = synth_music(fs, frames, 711, 0.30, false);
            for (std::size_t i = 0; i < frames; ++i) {
                clean.ch[1][i] = 0.75 * clean.ch[0][i] + 0.25 * other[i];
            }
            for (std::size_t c = 0; c < 2; ++c) apply_quiet_lead(clean.ch[c], lead, 256);
            Audio input = clone_audio(clean);
            const auto hum = make_hum(frames, fs, {60.0, 120.0}, {0.03, 0.01}, {0.3, 0.3}, false);
            for (std::size_t c = 0; c < 2; ++c) {
                Rng rng(611U + 900U + 17U * c);
                const auto noise = hf_noise(frames, 0.03, rng);
                for (std::size_t i = 0; i < frames; ++i) {
                    input.ch[c][i] += noise[i] + (c == 0 ? 1.0 : 0.8) * hum[i];
                }
            }
            const auto starts = noise_starts_for(0, 1024, 256);
            auto inSpans = const_spans(input);
            auto profile = dspi::noise_reference_profile(spans_of(inSpans), fs, 256, 0, 1024,
                std::span<const std::int64_t>(starts.data(), starts.size()), 256);
            require(profile.has_value(), "combined noise profile rejected");
            auto noiseOut = dspi::noise_reference_crop(spans_of(inSpans), fs, 256,
                std::span<const double>(*profile), 0.1,
                dspi::NoiseReferenceBand{4000.0, 12000.0}, 0, static_cast<std::int64_t>(frames), 256);
            require(noiseOut.has_value() && noiseOut->size() == 2, "combined noise crop rejected");
            Audio stage = make_audio(fs, 2, frames);
            for (std::size_t c = 0; c < 2; ++c) stage.ch[c] = (*noiseOut)[c];
            const std::vector<dsp::DehumSectionPreflight> sections{notch_section(60.0), notch_section(120.0)};
            Audio output = apply_dehum_reference(stage, fs, frames, dsp::EqRouting::STEREO, sections);

            const auto noiseBefore = span_band_power_db(input, lead, frames, 4000.0, 12000.0);
            const auto noiseAfter = span_band_power_db(output, lead, frames, 4000.0, 12000.0);
            ModuleVals mv{"noise_band_power_db", "dB", noiseBefore, noiseAfter,
                improvement_db(noiseBefore, noiseAfter)};
            const auto humBefore = hum_power_db(input, {60.0, 120.0});
            const auto humAfter = hum_power_db(output, {60.0, 120.0});
            EvidenceVals ev{"hum_line_power_db", humBefore, humAfter,
                improvement_db(humBefore, humAfter)};
            const auto be = rms_diff_opt(input, clean);
            const auto af = rms_diff_opt(output, clean);
            const bool improved = be && af && *af < *be;
            Flags flags;
            flags.repair_success = improved;
            flags.false_negative = !improved;
            flags.abstained = false;
            flags.false_positive = false;
            std::string notes = "bench composition, not an integrated product path: "
                "oracle profile dehiss crop band 4-12k then dehum_reference_crop notches 60/120 stereo";
            CaseMeta meta{"cmb_hiss_hum_stereo_48k", "Combined", "hf_noise_plus_mains_hum_stereo",
                "bench_composed:noise_private_reference->dehum_private_reference",
                "bench_composed_oracle_assisted", "bench_composed_sequential",
                "hf_noise_rms=0.03,hum=60/120", notes, 611};
            finalize_row(bench, meta, clean, input, output, mv, ev, {}, flags,
                static_cast<double>(elapsed_ms_since(t0)));
        });
    }
}

// Experimental detector -> actual native primitive. The clean counterpart
// is used only AFTER rendering to score synthetic benefit, never for support.
void run_detected_cases(Bench& bench)
{
    namespace det = autoheal_m03;
    bench.guarded("DC Offset","m03_m02_detected_dc_tail",[&] {
        auto clean=make_audio(48000.,2,48001);
        for(std::size_t i=0;i<clean.frames();++i) {
            clean.ch[0][i]=0.1*std::sin(2*kPi*440.*static_cast<double>(i)/clean.fs);
            clean.ch[1][i]=0.1*std::sin(2*kPi*311.*static_cast<double>(i)/clean.fs);
        }
        auto input=clone_audio(clean);
        for(auto& x:input.ch[0]) x+=0.025;
        // A final sample with large opposite signal value is not a full
        // persistence window, and is shared by the clean counterpart.
        clean.ch[0].back()=-0.2;input.ch[0].back()=-0.175;
        det::Case c;c.sample_rate=48000;c.channels=2;c.channels_pcm=input.ch;
        const auto found=det::candidate_dc(c);
        auto output=clone_audio(input);
        bool applied=false;
        if(found.valid && found.score>0.005 && found.events.size()==1U) {
            const auto channel=static_cast<std::size_t>(found.events[0].channel);
            const auto buffer=build_buffer(input);
            const auto range=make_range(0,input.frames());
            const auto view=buffer.view();
            const auto obs=dsp::observe_dc_mean(view,range,range);
            require(obs && channel<2U && obs.value()->means_fs[channel],"detected DC observation");
            std::array<double,2> offsets{};
            offsets[channel]=*obs.value()->means_fs[channel];
            const auto params=dsp::DcCorrectionParameters::create(au::ChannelLayout::STEREO_LR,offsets);
            const auto block=core::FrameCount::create(1024);
            require(params && block,"detected DC parameters");
            const auto out=dsp::materialize_stored_dc_window(*params.value(),range,view,range,range,*block.value());
            require(out.has_value(),"detected DC materialization");
            output=audio_from_view(out.value()->view(),input.fs,2);
            applied=true;
        }
        require(applied,"short-tail DC candidate not rendered");
        require(all_bits_equal(Audio{input.fs,{input.ch[1]}},Audio{output.fs,{output.ch[1]}}),"DC unselected channel");
        const auto before=rms_diff_opt(input,clean),after=rms_diff_opt(output,clean);
        require(before&&after&&*after<*before,"DC synthetic improvement");
        Flags flags;flags.repair_success=true;
        CaseMeta meta{"m03_m02_detected_dc_tail","DC Offset","short_final_block","M03->observe_dc_mean->materialize",
            "experimental_no_oracle","detected_candidate","persistent offset","offline only",708};
        finalize_row(bench,meta,clean,input,output,{}, {},{},flags,{});
    });
    for (const bool dense : {false,true}) {
        const std::string id = dense ? "m03_m02_detected_crackle" : "m03_m02_detected_click";
        bench.guarded(dense ? "Decrackle" : "Declick",id,[&] {
            auto clean=make_audio(48000.,2,96000);
            for (std::size_t i=0;i<clean.frames();++i) {
                clean.ch[0][i]=0.1*std::sin(2*kPi*440.*static_cast<double>(i)/clean.fs);
                clean.ch[1][i]=0.2*std::sin(2*kPi*311.*static_cast<double>(i)/clean.fs);
            }
            auto input=clone_audio(clean);
            if (dense) {
                // Root-cause fix: bounds-checked deterministic positions.
                // Previously the 33-step sequence exceeded 96000 frames
                // (last positions 96795 and 98771), causing Debug vector
                // assertion and Release access violation.
                for (const std::size_t at : autoheal_m02_fixture::dense_crackle_positions(input.frames())) {
                    input.ch[0][at] += 0.12;
                }
            } else input.ch[0][24000]+=0.35;
            det::Case c; c.sample_rate=48000;c.channels=2;c.channels_pcm=input.ch;
            const auto family=dense ? det::Detector::Decrackle : det::Detector::Declick;
            const auto found=det::candidate_detector(family,c);
            std::vector<dspi::ImpulseReferenceRecord> records;
            std::vector<std::pair<std::size_t,std::size_t>> region;
            // Deliberately only one-sample candidates; no widening from oracle.
            if(found.valid && found.score>0.08) for(const auto& e:found.events) {
                const auto frame=std::llround(e.center_s()*c.sample_rate);
                if(e.channel<0 || e.channel>=c.channels || frame<8 ||
                    frame>=static_cast<long long>(input.frames())-8 || e.strength<=0.08) continue;
                records.push_back({static_cast<std::size_t>(e.channel),static_cast<std::int64_t>(frame),static_cast<std::int64_t>(frame+1)});
                region.emplace_back(static_cast<std::size_t>(frame),static_cast<std::size_t>(frame+1));
            }
            const auto inSpans=const_spans(input);
            const std::vector<dspi::ImpulseReferenceDomain> domains{
                {0,0,static_cast<std::int64_t>(input.frames())},{1,0,static_cast<std::int64_t>(input.frames())}};
            const std::vector<std::uint8_t> selected(records.size(),1U);
            const dspi::ImpulseReferenceParameters params{4,64,8,8,32,1.e-4,1.e-10,8192,131072,false};
            auto output=clone_audio(input);
            bool rendered=false;
            if(!records.empty()) {
                const auto pcm=dspi::impulse_reference_crop(spans_of(inSpans),input.fs,records,domains,
                    selected,params,0,static_cast<std::int64_t>(input.frames()));
                if(pcm) { output.ch=*pcm; rendered=true; }
            }
            for(std::size_t ch=0;ch<input.channels();++ch)
                for(std::size_t i=0;i<input.frames();++i) {
                    const bool selectedHere=std::any_of(records.begin(),records.end(),[&](const auto& r){
                        return r.channel==ch && r.begin==static_cast<std::int64_t>(i);
                    });
                    if(!selectedHere) require(bit_equal(input.ch[ch][i],output.ch[ch][i]),"detected impulse leaked outside channel/region");
                }
            const auto before=rms_diff_opt(input,clean),after=rms_diff_opt(output,clean);
            Flags flags; flags.abstained=!rendered;flags.repair_success=rendered&&before&&after&&*after<*before;
            CaseMeta meta{id,dense?"Decrackle":"Declick","detector_selected_native","M03->impulse_reference_crop",
                "experimental_no_oracle","detected_candidate","single-frame candidate","offline only",708};
            finalize_row(bench,meta,clean,input,output,{}, {},merge_intervals(region),flags,{});
        });
    }
}

} // namespace

#if defined(_MSC_VER)
namespace {
void m02_diag_print_trace(const DWORD64* frames, std::size_t count, const char* label)
{
    static bool symbolsInitialized = false;
    if (!symbolsInitialized) {
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        char modulePath[MAX_PATH]{};
        GetModuleFileNameA(nullptr, modulePath, MAX_PATH);
        std::string searchPath(modulePath);
        const auto slash = searchPath.find_last_of("\\/");
        if (slash != std::string::npos) searchPath.resize(slash);
        if (!SymInitialize(GetCurrentProcess(), searchPath.c_str(), TRUE)) {
            SymInitialize(GetCurrentProcess(), nullptr, TRUE);
        }
        symbolsInitialized = true;
    }
    std::fprintf(stderr, "AH_M02_DIAG_TRACE_BEGIN %s\n", label);
    std::fflush(stderr);
    for (std::size_t i = 0; i < count; ++i) {
        if (frames[i] == 0) continue;
        alignas(SYMBOL_INFO) unsigned char symbolStorage[sizeof(SYMBOL_INFO) + 512]{};
        auto* symbol = reinterpret_cast<SYMBOL_INFO*>(symbolStorage);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 511;
        DWORD64 displacement = 0;
        const bool haveSymbol = SymFromAddr(GetCurrentProcess(), frames[i], &displacement, symbol) != FALSE;
        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);
        DWORD lineDisplacement = 0;
        const bool haveLine = SymGetLineFromAddr64(GetCurrentProcess(), frames[i], &lineDisplacement, &line) != FALSE;
        std::fprintf(stderr, "  #%02zu 0x%016llx %s%s%s (line %lu)\n",
            i, static_cast<unsigned long long>(frames[i]),
            haveSymbol ? symbol->Name : "<unknown>",
            haveLine ? " @ " : "",
            haveLine ? line.FileName : "",
            haveLine ? static_cast<unsigned long>(line.LineNumber) : 0UL);
        std::fflush(stderr);
    }
    std::fprintf(stderr, "AH_M02_DIAG_TRACE_END %s\n", label);
    std::fflush(stderr);
}

void m02_diag_walk_context(CONTEXT context, const char* label)
{
    STACKFRAME64 frame{};
    frame.AddrPC.Offset = context.Rip;
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = context.Rbp;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = context.Rsp;
    frame.AddrStack.Mode = AddrModeFlat;
    std::array<DWORD64, 48> frames{};
    std::size_t count = 0;
    for (std::size_t i = 0; i < frames.size(); ++i) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, GetCurrentProcess(), GetCurrentThread(),
                &frame, &context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) {
            break;
        }
        if (frame.AddrPC.Offset == 0) break;
        frames[count++] = frame.AddrPC.Offset;
    }
    m02_diag_print_trace(frames.data(), count, label);
}

LONG WINAPI m02_diag_unhandled_filter(EXCEPTION_POINTERS* info)
{
    if (info != nullptr && info->ExceptionRecord != nullptr && info->ContextRecord != nullptr) {
        char label[96]{};
        std::snprintf(label, sizeof(label), "unhandled_code=0x%08lx rip=0x%016llx",
            static_cast<unsigned long>(info->ExceptionRecord->ExceptionCode),
            static_cast<unsigned long long>(info->ContextRecord->Rip));
        m02_diag_walk_context(*info->ContextRecord, label);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

int __cdecl m02_diag_report_hook(int reportType, char* message, int* returnValue)
{
    (void)returnValue;
    if (reportType == _CRT_ASSERT) {
        std::fprintf(stderr, "AH_M02_DIAG_ASSERT_MESSAGE %s\n", message ? message : "<null>");
        std::fflush(stderr);
        std::array<void*, 48> captured{};
        const USHORT count = CaptureStackBackTrace(0, static_cast<DWORD>(captured.size()), captured.data(), nullptr);
        std::array<DWORD64, 48> frames{};
        for (USHORT i = 0; i < count; ++i) frames[i] = reinterpret_cast<DWORD64>(captured[i]);
        m02_diag_print_trace(frames.data(), count, "crt_assert");
    }
    return FALSE;
}
} // namespace
#endif

int main(int argc, char** argv)
{
#if defined(_MSC_VER)
    SetUnhandledExceptionFilter(&m02_diag_unhandled_filter);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, &m02_diag_report_hook);
#endif
    std::filesystem::path outDir = std::filesystem::current_path();
    if (argc > 1 && argv[1] != nullptr && argv[1][0] != '\0') {
        outDir = std::filesystem::path(argv[1]);
    }
    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    if (ec) { std::cerr << ec.message() << "\n"; return 2; }

    Bench bench;
    verify_clipping_metric_contract();
    run_dc_cases(bench);
    run_dehum_cases(bench);
    run_noise_cases(bench);
    run_impulse_cases(bench);
    run_declip_cases(bench);
    run_combined_cases(bench);
    run_detected_cases(bench);

    const auto csvPath = outDir / "AUTOHEAL_M02_RESULTS.csv";
    std::ofstream csv(csvPath, std::ios::binary);
    if (!csv) {
        std::cerr << "cannot open " << csvPath.string() << "\n";
        return 2;
    }
    csv << "case_id,module,scenario,seed,sample_rate_hz,channels,frames,duration_s,test_path,coverage_class,"
           "decision,defect_params,confidence,rms_error_before,rms_error_after,error_reduction_db,"
           "peak_before,peak_after,clipping_introduced,legacy_over_unity_added_samples,"
           "clipping_preexisting_runs,clipping_dc_shifted_runs,clipping_reconstruction_runs,"
           "clipping_suspicious_runs,clipping_ambiguous_runs,clipping_reference_clipping_runs,"
           "bitexact_vs_input,bitexact_outside_region,"
           "out_of_region_max_abs_error,spectral_log_error_db_before,spectral_log_error_db_after,"
           "spectral_log_error_db_improvement,module_metric_name,module_metric_unit,module_metric_before,"
           "module_metric_after,module_metric_improvement_db,evidence_metric_name,evidence_before,"
           "evidence_after,evidence_improvement_db,stereo_metric_name,stereo_metric_before,"
           "stereo_metric_after,stereo_metric_improvement_db,false_positive,false_negative,abstained,"
           "repair_success,undefined_metric_count,elapsed_ms,notes\n";
    for (const auto& r : bench.rows) {
        csv << csv_escape(r.id) << ',' << csv_escape(r.module) << ',' << csv_escape(r.scenario) << ','
            << r.seed << ',' << csv_number(r.sample_rate_hz) << ',' << r.channels << ',' << r.frames << ','
            << csv_number(r.duration_s) << ',' << csv_escape(r.test_path) << ',' << csv_escape(r.coverage)
            << ',' << csv_escape(r.decision) << ',' << csv_escape(r.defect_params) << ",NA,"
            << csv_number(r.common.rms_before) << ',' << csv_number(r.common.rms_after) << ','
            << csv_number(r.common.rms_reduction_db) << ',' << csv_number(r.common.peak_before) << ','
            << csv_number(r.common.peak_after) << ','
            << csv_int(r.common.clipping_introduced) << ','
            << csv_int(r.common.legacy_over_unity_added_samples) << ','
            << csv_int(r.common.clipping_preexisting_runs) << ','
            << csv_int(r.common.clipping_dc_shifted_runs) << ','
            << csv_int(r.common.clipping_reconstruction_runs) << ','
            << csv_int(r.common.clipping_suspicious_runs) << ','
            << csv_int(r.common.clipping_ambiguous_runs) << ','
            << csv_int(r.common.clipping_reference_clipping_runs) << ','
            << csv_bool(r.common.bitexact_input) << ','
            << csv_bool(r.common.bitexact_outside) << ',' << csv_number(r.common.outside_max_abs) << ','
            << csv_number(r.common.spectral_before) << ',' << csv_number(r.common.spectral_after) << ','
            << csv_number(r.common.spectral_improvement_db) << ','
            << csv_escape(r.module_metric.name) << ',' << csv_escape(r.module_metric.unit) << ','
            << csv_number(r.module_metric.before) << ',' << csv_number(r.module_metric.after) << ','
            << csv_number(r.module_metric.improvement_db) << ',' << csv_escape(r.evidence.name) << ','
            << csv_number(r.evidence.before) << ',' << csv_number(r.evidence.after) << ','
            << csv_number(r.evidence.improvement_db) << ',' << csv_escape(r.stereo_metric_name) << ','
            << csv_number(r.stereo_before) << ',' << csv_number(r.stereo_after) << ','
            << csv_number(r.stereo_improvement_db) << ',' << csv_bool(r.flags.false_positive) << ','
            << csv_bool(r.flags.false_negative) << ',' << csv_bool(r.flags.abstained) << ','
            << csv_bool(r.flags.repair_success) << ',' << r.undefined_metrics << ','
            << csv_number(r.elapsed_ms) << ',' << csv_escape(r.notes) << '\n';
    }
    csv.flush();
    if (!csv) {
        std::cerr << "csv write error\n";
        return 3;
    }

    std::cout << "rows=" << bench.rows.size() << " csv=" << csvPath.string() << "\n";
    std::vector<std::string> moduleOrder;
    for (const auto& r : bench.rows) {
        if (std::find(moduleOrder.begin(), moduleOrder.end(), r.module) == moduleOrder.end()) {
            moduleOrder.push_back(r.module);
        }
    }
    for (const auto& mod : moduleOrder) {
        std::size_t total = 0, errors = 0, fp = 0, fn = 0, abst = 0, repaired = 0, success = 0;
        for (const auto& r : bench.rows) {
            if (r.module != mod) continue;
            ++total;
            if (r.decision == "bench_error_harness") ++errors;
            if (r.flags.false_positive && *r.flags.false_positive) ++fp;
            if (r.flags.false_negative && *r.flags.false_negative) ++fn;
            if (r.flags.abstained && *r.flags.abstained) ++abst;
            if (r.flags.repair_success) {
                ++repaired;
                if (*r.flags.repair_success) ++success;
            }
        }
        std::cout << mod << ": rows=" << total << " harness_errors=" << errors << " fp=" << fp
                  << " fn=" << fn << " abstained=" << abst << " repaired=" << success << "/" << repaired
                  << "\n";
    }
    std::size_t violations = 0;
    for (const auto& r : bench.rows) {
        if (autoheal_m02_invariants::is_violation(r.decision, r.notes,
                r.common.bitexact_outside.has_value(), r.common.bitexact_outside.value_or(false),
                r.flags.abstained.value_or(false),
                r.common.bitexact_input.has_value(), r.common.bitexact_input.value_or(false))) {
            ++violations;
            std::cerr << "mandatory invariant or harness failure: " << r.id << "\n";
        }
    }
    return violations == 0 && !bench.rows.empty() ? 0 : 1;
}
