#include "m05.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <sstream>
#include <set>
#include <utility>

namespace autoheal_m05 {
namespace {

constexpr std::array<double, 6> kRates{44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};
constexpr double kTwoPi = 2.0 * kPi;

std::uint64_t fnv1a_env(const std::string& s, std::uint64_t basis = 1469598103934665603ULL) noexcept {
    std::uint64_t h = basis;
    for (const unsigned char c : s) {
        h ^= static_cast<std::uint64_t>(c);
        h *= 1099511628211ULL;
    }
    return h;
}

void center(std::vector<double>& x) {
    if (x.empty()) return;
    double s = 0.0;
    for (double v : x) s += v;
    const double m = s / static_cast<double>(x.size());
    for (double& v : x) v -= m;
}

void normalize_peak(std::vector<double>& x, double peak) {
    double m = 0.0;
    for (double v : x) m = std::max(m, std::abs(v));
    if (!(m > 0.0)) return;
    const double g = peak / m;
    for (double& v : x) v *= g;
}

void normalize_rms(std::vector<double>& x, double target) {
    double ss = 0.0;
    for (double v : x) ss += v * v;
    const double r = std::sqrt(ss / static_cast<double>(std::max<std::size_t>(1, x.size())));
    if (!(r > 0.0)) return;
    const double g = target / r;
    for (double& v : x) v *= g;
}

void add_sine(std::vector<double>& x, double fs, double freq, double amp, double start_s,
    double dur_s, double phase, double attack_s = 0.005, double release_s = 0.03,
    double decay_s = 0.0, double vib_hz = 0.0, double vib_rate = 0.0) {
    const auto n0 = static_cast<std::int64_t>(std::llround(start_s * fs));
    const auto n1 = static_cast<std::int64_t>(std::llround((start_s + dur_s) * fs));
    const auto lo = std::max<std::int64_t>(0, n0);
    const auto hi = std::min<std::int64_t>(static_cast<std::int64_t>(x.size()), n1);
    for (std::int64_t n = lo; n < hi; ++n) {
        const double t = static_cast<double>(n - n0) / fs;
        double env = 1.0;
        if (attack_s > 0.0 && t < attack_s) env *= 0.5 - 0.5 * std::cos(kPi * t / attack_s);
        const double remain = dur_s - t;
        if (release_s > 0.0 && remain < release_s)
            env *= 0.5 - 0.5 * std::cos(kPi * std::max(0.0, remain) / release_s);
        if (decay_s > 0.0) env *= std::exp(-t / decay_s);
        double phase_arg = kTwoPi * freq * t + phase;
        if (vib_rate > 0.0)
            phase_arg += kTwoPi * (vib_hz / (kTwoPi * vib_rate)) * (1.0 - std::cos(kTwoPi * vib_rate * t));
        x[static_cast<std::size_t>(n)] += amp * env * std::sin(phase_arg);
    }
}


void apply_quiet_lead(std::vector<double>& x, std::size_t lead, std::size_t ramp = 256) {
    const std::size_t n = x.size();
    const std::size_t quiet = std::min(lead, n);
    for (std::size_t i = 0; i < quiet; ++i) x[i] = 0.0;
    const std::size_t end = std::min(n, lead + ramp);
    for (std::size_t i = lead; i < end; ++i) {
        const double t = static_cast<double>(i - lead) / static_cast<double>(std::max<std::size_t>(ramp, 1U));
        x[i] *= 0.5 - 0.5 * std::cos(kPi * t);
    }
}

std::vector<double> synth_music(double fs, std::size_t n, std::uint64_t seed, double amp, bool bright,
    double decay_scale = 1.0) {
    Rng rng(seed);
    std::vector<double> x(n, 0.0);
    static constexpr double scale[] = {110.0, 130.8128, 146.8324, 164.8138, 196.0, 220.0,
        261.6256, 293.6648, 329.6276, 392.0, 440.0, 523.2511, 659.2551, 783.9909};
    const double dur = static_cast<double>(n) / fs;
    const int notes = std::max(3, static_cast<int>(std::ceil(dur * 2.6)));
    for (int k = 0; k < notes; ++k) {
        const double f = scale[rng.index(sizeof(scale) / sizeof(scale[0]))];
        const double start = rng.range(0.005, std::max(0.02, dur * 0.72));
        const double note_dur = rng.range(std::min(0.12, dur * 0.6),
            std::max(0.12, std::min(0.55, dur * 0.5)));
        const double a = amp * rng.range(0.35, 0.85);
        const double phase = rng.range(0.0, kTwoPi);
        const double decay = (rng.chance(0.35) ? rng.range(0.18, 0.5) : 0.0) * decay_scale;
        const double vib = rng.chance(0.30) ? f * rng.range(0.0004, 0.0022) : 0.0;
        add_sine(x, fs, f, a, start, note_dur, phase, 0.008, 0.05, decay, vib, 5.2);
        add_sine(x, fs, f * 2.0, a * 0.34, start, note_dur, phase * 1.3, 0.009, 0.06, decay, vib * 2.0, 5.2);
        add_sine(x, fs, f * 3.0, a * 0.16, start, note_dur, phase * 0.7, 0.010, 0.07, decay, vib * 3.0, 5.2);
        add_sine(x, fs, f * 4.0, a * 0.08, start, note_dur, phase * 1.9, 0.011, 0.08, decay, vib * 4.0, 5.2);
    }
    if (bright) {
        for (int k = 0; k < 4; ++k) {
            const double f = rng.range(2400.0, 6800.0);
            const double start = rng.range(0.0, std::max(0.01, dur * 0.7));
            add_sine(x, fs, f, amp * rng.range(0.05, 0.14), start,
                std::max(0.08, dur * rng.range(0.2, 0.45)), rng.range(0.0, kTwoPi),
                0.010, 0.06, (rng.chance(0.5) ? 0.2 : 0.0));
        }
    }
    center(x);
    normalize_peak(x, amp);
    return x;
}

std::vector<double> synth_percussive(double fs, std::size_t n, std::uint64_t seed, double amp,
    std::vector<std::size_t>* attack_frames = nullptr) {
    Rng rng(seed);
    std::vector<double> x(n, 0.0);
    const double dur = static_cast<double>(n) / fs;
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / fs;
        x[i] = 0.09 * std::sin(kTwoPi * 82.0 * t) + 0.05 * std::sin(kTwoPi * 164.0 * t + 0.4);
    }
    const std::size_t count = std::max<std::size_t>(3U,
        static_cast<std::size_t>(dur * 11.0));
    const std::size_t step = n / (count + 1U);
    for (std::size_t k = 0; k < count; ++k) {
        const std::size_t pos = step * (k + 1U) > n / 6U ? step * (k + 1U) : n / 8U;
        if (pos + 8U >= n) continue;
        const std::size_t len = std::min<std::size_t>(std::max<std::size_t>(8U, static_cast<std::size_t>(fs * 0.006)), n - pos);
        std::size_t best = pos; double bestAbs = 0.0;
        for (std::size_t j = 0; j < len; ++j) {
            const double e = std::exp(-static_cast<double>(j) / std::max(1.0, fs * 0.0004));
            const double kick = 0.36 * e * std::sin(kTwoPi * 95.0 * static_cast<double>(j) / fs);
            const double snare = 0.22 * e * rng.gaussian();
            x[pos + j] += kick + snare;
            const double a = std::abs(x[pos + j]);
            if (a > bestAbs) { bestAbs = a; best = pos + j; }
        }
        if (attack_frames) attack_frames->push_back(best);
    }
    center(x);
    normalize_peak(x, amp);
    return x;
}

std::vector<double> white_noise(std::size_t n, double rms_amp, Rng& rng) {
    std::vector<double> x(n, 0.0);
    for (double& v : x) v = rms_amp * rng.gaussian();
    return x;
}

std::vector<double> colored_noise(std::size_t n, double rms_amp, Rng& rng, double cutoff_hz, double fs) {
    std::vector<double> y(n, 0.0);
    const double a = 1.0 - std::exp(-kTwoPi * cutoff_hz / fs);
    double s1 = 0.0, s2 = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double v = rng.gaussian();
        s1 += a * (v - s1);
        s2 += a * (s1 - s2);
        y[i] = s2;
    }
    normalize_rms(y, rms_amp);
    return y;
}

std::vector<double> hf_noise(std::size_t n, double rms_amp, Rng& rng) {
    std::vector<double> raw(n, 0.0), x(n, 0.0);
    for (double& v : raw) v = rng.gaussian();
    for (std::size_t i = 0; i < n; ++i) {
        const double a = raw[i];
        const double b = i >= 1 ? raw[i - 1] : 0.0;
        const double c = i >= 2 ? raw[i - 2] : 0.0;
        x[i] = a - 2.0 * b + c;
    }
    normalize_rms(x, rms_amp);
    return x;
}

std::vector<double> make_sine(double fs, std::size_t n, double freq, double amp, double phase = 0.0) {
    std::vector<double> x(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / fs;
        x[i] = amp * std::sin(kTwoPi * freq * t + phase);
    }
    return x;
}

std::vector<double> make_quantized_sine(double fs, std::size_t n, double freq, double amp) {
    auto x = make_sine(fs, n, freq, amp, 0.17);
    const double scale = 32767.0;
    for (double& v : x) v = std::round(v * scale) / scale;
    return x;
}

std::vector<double> make_tonal(double fs, std::size_t n, std::uint64_t seed, double peak) {
    Rng rng(seed);
    const double f1 = 173.0 + 47.0 * rng.uniform();
    const double f2 = 311.0 + 61.0 * rng.uniform();
    const double p1 = rng.range(0.0, kTwoPi);
    const double p2 = rng.range(0.0, kTwoPi);
    std::vector<double> x(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / fs;
        x[i] = 0.6 * std::sin(kTwoPi * f1 * t + p1) + 0.4 * std::sin(kTwoPi * f2 * t + p2);
    }
    center(x);
    normalize_peak(x, peak);
    return x;
}

void add_hum(std::vector<double>& x, double fs, const std::vector<double>& freqs,
    const std::vector<double>& amps, const std::vector<double>& phases, double drift_hz = 0.0,
    std::size_t begin = 0, std::size_t end = 0) {
    const std::size_t n = x.size();
    if (end == 0 || end > n) end = n;
    for (std::size_t k = 0; k < freqs.size(); ++k) {
        const double f = freqs[k];
        const double a = k < amps.size() ? amps[k] : amps.back();
        const double ph0 = k < phases.size() ? phases[k] : 0.0;
        if (drift_hz != 0.0) {
            double phase = ph0;
            for (std::size_t i = begin; i < end; ++i) {
                const double t = static_cast<double>(i) / fs;
                const double fi = f + drift_hz * std::sin(kTwoPi * 0.35 * t);
                phase += kTwoPi * fi / fs;
                x[i] += a * std::sin(phase);
            }
        } else {
            for (std::size_t i = begin; i < end; ++i) {
                const double t = static_cast<double>(i) / fs;
                x[i] += a * std::sin(kTwoPi * f * t + ph0);
            }
        }
    }
}

void add_click(std::vector<double>& x, std::size_t pos, std::size_t len, double amp, int polarity) {
    for (std::size_t j = 0; j < len && pos + j < x.size(); ++j) {
        const double env = len == 1 ? 1.0 : std::exp(-static_cast<double>(j) / 1.4);
        const double sign = (j % 2 == 0) ? 1.0 : -1.0;
        x[pos + j] += static_cast<double>(polarity) * amp * env * sign;
    }
}

std::vector<std::pair<std::size_t, std::size_t>> find_clip_regions(const std::vector<double>& clean,
    const std::vector<double>& input, double rail) {
    std::vector<std::pair<std::size_t, std::size_t>> out;
    std::size_t i = 0;
    while (i < clean.size()) {
        const bool pos = input[i] >= rail && clean[i] > rail;
        const bool neg = input[i] <= -rail && clean[i] < -rail;
        if (!pos && !neg) { ++i; continue; }
        const std::size_t b = i;
        while (i < clean.size()) {
            const bool p2 = input[i] >= rail && clean[i] > rail;
            const bool n2 = input[i] <= -rail && clean[i] < -rail;
            if ((pos && !p2) || (neg && !n2)) break;
            ++i;
        }
        out.emplace_back(b, i);
    }
    return out;
}

double pick_quantized_peak(double fs, std::size_t n, double freq, double amp, std::uint64_t seed,
    double low = 0.42, double high = 0.62) {
    (void)fs; (void)n; (void)freq; (void)amp;
    Rng rng(seed);
    return low + (high - low) * rng.uniform();
}

std::size_t target_frames(const std::string& family, double fs, const std::string& scenario) {
    if (scenario == "offset_short_buffer" || scenario == "click_short_buffer" ||
        scenario == "noise_short_buffer" || scenario == "clip_short_buffer" ||
        scenario == "crackle_short_buffer" || scenario == "hf_short_buffer")
        return 2048U;
    if (scenario == "clip_long_sine440" || scenario == "clip_short_plateau")
        return std::min<std::size_t>(8192U,
            std::max<std::size_t>(2048U, static_cast<std::size_t>(std::llround(fs * 0.10))));
    double dur = 0.4;
    std::size_t cap = 16384U;
    if (family == "Dehum") { dur = 0.6; cap = 65536U; }
    else if (family == "Declip") { dur = 0.35; cap = 24576U; }
    else if (family == "DC Offset") { dur = 0.50; cap = 98304U; }
    else if (family == "Declick" || family == "Decrackle") { dur = 0.25; cap = 16384U; }
    else if (family == "Denoise" || family == "Dehiss") { dur = 0.32; cap = 16384U; }
    else if (family == "Combined") { dur = 0.25; cap = 16384U; }
    std::size_t n = static_cast<std::size_t>(std::llround(fs * dur));
    n = std::max<std::size_t>(n, 2048U);
    n = std::min<std::size_t>(n, cap);
    return n;
}

void make_base_signal(M05Case& c, const std::string& kind, std::uint64_t seed, bool bright = false,
    std::vector<std::size_t>* attacks = nullptr) {
    const std::size_t n = c.frames();
    c.clean.assign(static_cast<std::size_t>(c.channels), std::vector<double>(n, 0.0));
    if (kind == "silence") {
        c.clean.assign(static_cast<std::size_t>(c.channels), std::vector<double>(n, 0.0));
    } else if (kind == "music" || kind == "music_no_lead" || kind == "music_bright") {
        const auto base = synth_music(c.fs, n, seed, 0.42, kind == "music_bright" || bright);
        c.clean[0] = base;
        if (c.channels == 2) {
            const auto other = synth_music(c.fs, n, seed + 1000U, 0.30, bright);
            c.clean[1].resize(n);
            for (std::size_t i = 0; i < n; ++i) c.clean[1][i] = 0.75 * base[i] + 0.25 * other[i];
        }
    } else if (kind == "percussive") {
        c.clean[0] = synth_percussive(c.fs, n, seed, 0.48, attacks);
        if (c.channels == 2) {
            const auto other = synth_percussive(c.fs, n, seed + 2000U, 0.32, nullptr);
            c.clean[1] = other;
        }
    } else if (kind == "tonal") {
        c.clean[0] = make_tonal(c.fs, n, seed, 0.40);
        if (c.channels == 2) c.clean[1] = make_tonal(c.fs, n, seed + 3000U, 0.35);
    } else if (kind == "sine") {
        c.clean[0] = make_sine(c.fs, n, 440.0, 0.40, 0.0);
        if (c.channels == 2) c.clean[1] = make_sine(c.fs, n, 311.0, 0.35, 0.3);
    } else if (kind == "bnear") {
        // Clean musical bass notes close to 50 Hz mains, with natural envelopes/vibrato.
        for (int ch = 0; ch < c.channels; ++ch) {
            auto& x = c.clean[static_cast<std::size_t>(ch)];
            const double det = ch == 0 ? 0.0 : 0.15;
            const double dur = static_cast<double>(n) / c.fs;
            add_sine(x, c.fs, 49.0 + det, 0.30, 0.0, dur * 0.48, 0.2, 0.03, 0.08, 0.32, 0.35, 5.1);
            add_sine(x, c.fs, 51.0 - det * 0.3, 0.24, dur * 0.42, dur * 0.50, 1.1, 0.03, 0.08, 0.28, 0.25, 4.7);
            add_sine(x, c.fs, 98.0 + det, 0.10, 0.0, dur * 0.60, 0.5, 0.02, 0.06, 0.25, 0.0);
            add_sine(x, c.fs, 147.0, 0.06, dur * 0.25, dur * 0.55, 2.0, 0.02, 0.06, 0.25, 0.0);
            center(x);
            normalize_peak(x, 0.55);
        }
    } else {
        c.clean[0] = synth_music(c.fs, n, seed, 0.42, bright);
        if (c.channels == 2) c.clean[1] = synth_music(c.fs, n, seed + 4000U, 0.34, bright);
    }
    for (auto& plane : c.clean) for (double v : plane)
        if (!std::isfinite(v)) throw std::runtime_error("M05 corpus nonfinite clean");
}

M05Case base_case(const std::string& family, const std::string& scenario, const std::string& split,
    double fs, int channels, std::uint64_t seed, const std::string& split_name) {
    M05Case c;
    c.family = family;
    c.scenario = scenario;
    c.split = split_name;
    c.fs = fs;
    c.channels = channels;
    c.seed = seed;
    c.id = family + ":" + split + ":" + scenario + ":" +
        std::to_string(static_cast<long long>(fs)) + ":" + std::to_string(channels) + ":" +
        std::to_string(seed & 0xffffffffULL);
    const auto initial_frames = target_frames(family, fs, scenario);
    c.clean.assign(static_cast<std::size_t>(channels), std::vector<double>(initial_frames, 0.0));
    c.input = c.clean;
    c.expected_scope = "full";
    (void)split;
    return c;
}

std::vector<std::string> generic_scenarios(const std::string& family) {
    if (family == "Dehum") return {"clean_music", "clean_bass_near_mains", "hum_50_harm", "hum_60_harm",
        "hum_weak", "hum_drift", "hum_50_fund_only", "hum_region_local"};
    if (family == "DC Offset") return {"clean_music", "clean_asym_bass", "clean_silence",
        "step_cancel", "offset_weak", "offset_medium", "offset_strong", "offset_stereo_diff"};
    if (family == "Declip") return {"clean_music", "clean_tonal", "clean_quantized_sine",
        "clip_sym_music", "clip_sym_tonal", "clip_asym_pos", "clip_long_sine440", "clip_short_plateau"};
    if (family == "Declick") return {"clean_tonal", "clean_music", "clean_percussion", "clean_silence",
        "click_single_pos", "click_single_neg", "click_weak", "click_len4"};
    if (family == "Decrackle") return {"clean_tonal", "clean_music", "clean_percussion", "clean_silence",
        "crackle_irregular", "crackle_dense", "crackle_weak", "crackle_on_music"};
    if (family == "Denoise") return {"clean_music", "clean_percussive", "clean_silence",
        "clean_decay_tails", "clean_music_no_lead", "white_med", "colored_med", "white_weak"};
    if (family == "Dehiss") return {"clean_bright_music", "clean_percussive", "clean_silence",
        "clean_high_tones", "hf_med", "hf_weak", "hf_strong", "hf_on_music"};
    if (family == "Combined") return {"clean_music", "dc_plus_hum", "hum_plus_hf", "click_plus_dc",
        "clip_plus_click", "dc_plus_noise", "hum_plus_click", "clip_plus_dc"};
    return {"clean_music"};
}

std::vector<std::string> targeted_scenarios(const std::string& family) {
    if (family == "Dehum") return {"clean_pure_50hz", "hum_49_harm", "hum_49_pure",
        "hum_weak_worsening", "hum_left_only", "clean_percussive"};
    if (family == "DC Offset") return {"offset_left_only", "offset_right_only", "offset_short_buffer",
        "offset_short_tail", "offset_global_short_tail_outlier", "clean_single_outlier"};
    if (family == "Declip") return {"clean_quantized_25hz", "clean_square", "clean_dc_constant",
        "clip_stereo_left_only", "clip_weak", "clean_tanh"};
    if (family == "Declick") return {"click_stereo_left_only", "click_stereo_both", "click_two_separated",
        "click_close_2", "click_near_edge", "clean_cymbal"};
    if (family == "Decrackle") return {"crackle_stereo_left_only", "crackle_stereo_both",
        "clean_rhythmic_grains", "clean_cymbal", "crackle_short_buffer", "crackle_very_close"};
    if (family == "Denoise") return {"white_strong", "variable_ramp", "silence_white",
        "stereo_uncorrelated", "localized_half", "low_sine_white"};
    if (family == "Dehiss") return {"clean_cymbal", "clean_decay_tails", "hf_variable", "hf_stereo",
        "hf_silence", "hf_localized"};
    if (family == "Combined") return {"three_defects_dc_hum_hf", "clip_plus_dc", "noise_plus_hum_stereo",
        "clean_music"};
    return {};
}

std::vector<std::string> extended_scenarios(const std::string& family) {
    if (family == "Dehum") return {"hum_strong_harm", "hum_right_only", "hum_60_fund_only",
        "clean_tonal_sweep", "hum_49_2nd_harm", "hum_region_edges"};
    if (family == "DC Offset") return {"offset_negative_weak", "offset_low_level", "offset_silence",
        "offset_sine", "offset_short_tail_17", "offset_global_large"};
    if (family == "Declip") return {"clean_soft_limiter", "clip_stereo_both", "clip_short_buffer",
        "clip_quantized", "clip_long_buffer", "clip_low_amp"};
    if (family == "Declick") return {"clean_sibilant", "click_len7", "click_two_same",
        "click_short_buffer", "click_on_music", "click_low_amp"};
    if (family == "Decrackle") return {"crackle_mixed", "crackle_sparse", "clean_sibilant",
        "crackle_long_buffer", "crackle_two_bursts", "clean_tonal"};
    if (family == "Denoise") return {"clean_bright", "clean_low_tones", "white_on_music_low",
        "colored_strong", "noise_short_buffer", "white_weak_lead"};
    if (family == "Dehiss") return {"clean_sibilant", "hf_short_buffer", "hf_low_level",
        "hf_weak_music", "hf_strong_lead", "clean_white_like_music"};
    if (family == "Combined") return {"click_plus_hum", "clip_plus_noise"};
    return {};
}

// ---------------------------------------------------------------------------
// Dehum builder
// ---------------------------------------------------------------------------
M05Case build_dehum(const std::string& scenario, const std::string& split,
    double fs, int channels, std::uint64_t seed) {
    auto c = base_case("Dehum", scenario, split, fs, channels, seed, split);
    const std::size_t n = c.frames();
    const std::string kind = (scenario == "clean_bass_near_mains") ? "bnear"
        : (scenario == "clean_percussive") ? "percussive" : "music";
    make_base_signal(c, kind, seed, false);
    c.input = c.clean;
    c.true_offset = {0.0, 0.0};
    if (scenario == "hum_49_pure") {
        make_base_signal(c, "silence", seed);
        c.input = c.clean;
    }
    std::vector<double> freqs, amps, phases{0.3, 0.7, 1.1, 1.7};
    if (scenario == "hum_50_harm") { freqs = {50.0, 100.0, 150.0}; amps = {0.04, 0.018, 0.010}; }
    else if (scenario == "hum_60_harm") { freqs = {60.0, 120.0, 180.0}; amps = {0.035, 0.016, 0.009}; }
    else if (scenario == "hum_50_fund_only") { freqs = {50.0}; amps = {0.04}; }
    else if (scenario == "hum_60_fund_only") { freqs = {60.0}; amps = {0.035}; }
    else if (scenario == "hum_strong_harm") { freqs = {50.0, 100.0, 150.0, 200.0}; amps = {0.08, 0.04, 0.02, 0.01}; }
    else if (scenario == "hum_weak" || scenario == "hum_weak_worsening") { freqs = {50.0, 100.0}; amps = {0.002, 0.0008}; }
    else if (scenario == "hum_drift") { freqs = {50.0, 100.0}; amps = {0.03, 0.01}; }
    else if (scenario == "hum_49_harm") { freqs = {49.0, 98.0, 147.0}; amps = {0.04, 0.018, 0.010}; }
    else if (scenario == "hum_49_2nd_harm") { freqs = {49.0, 98.0}; amps = {0.045, 0.02}; }
    else if (scenario == "hum_49_pure") { freqs = {49.0}; amps = {0.08}; }
    else if (scenario == "clean_pure_50hz") { freqs = {50.0}; amps = {0.35}; }
    else if (scenario == "hum_left_only") { freqs = {60.0, 120.0}; amps = {0.03, 0.01}; }
    else if (scenario == "hum_right_only") { freqs = {60.0, 120.0}; amps = {0.03, 0.01}; }
    else if (scenario == "hum_region_local" || scenario == "hum_region_edges" || scenario == "hum_localized") {
        freqs = {50.0, 100.0}; amps = {0.03, 0.01};
    }
    if (scenario == "clean_music" || scenario == "clean_bass_near_mains" ||
        scenario == "clean_percussive" || scenario == "clean_tonal_sweep") {
        if (scenario == "clean_tonal_sweep") {
            for (int ch = 0; ch < channels; ++ch) {
                c.input[static_cast<std::size_t>(ch)] = make_tonal(fs, n, seed + 17U * ch, 0.45);
                add_sine(c.input[static_cast<std::size_t>(ch)], fs, 49.5, 0.12, 0.0,
                    static_cast<double>(n) / fs, 0.2, 0.02, 0.05, 0.0, 0.2, 4.0);
            }
            c.clean = c.input;
        }
        c.defect_present = false;
        c.notes = "clean / confounder no hum";
        return c;
    }
    if (scenario == "clean_pure_50hz") {
        c.clean[0] = make_sine(fs, n, 50.0, 0.35, 0.1);
        if (channels == 2) c.clean[1] = make_sine(fs, n, 50.0, 0.30, 0.4);
        c.input = c.clean;
        c.defect_present = false;
        c.clean_ambiguous = true;
        c.notes = "pure 50 Hz clean tone: intrinsically indistinguishable from a single-line hum; no auto repair";
        return c;
    }
    // Add hum to input; localized cases only middle 1/6..5/6.
    const bool localized = (scenario == "hum_region_local" || scenario == "hum_region_edges" || scenario == "hum_localized");
    const bool leftOnly = scenario == "hum_left_only";
    const bool rightOnly = scenario == "hum_right_only";
    const std::size_t hum_begin = localized ? n / 4U : 0U;
    const std::size_t hum_end = localized ? n - n / 4U : 0U;
    for (int ch = 0; ch < channels; ++ch) {
        if (leftOnly && ch != 0) continue;
        if (rightOnly && ch != 1) continue;
        auto& x = c.input[static_cast<std::size_t>(ch)];
        if (scenario == "clean_pure_50hz") continue;
        const double drift = scenario == "hum_drift" ? 0.5 * std::sin(0.0) : 0.0;
        (void)drift;
        add_hum(x, fs, freqs, amps, phases, scenario == "hum_drift" ? 0.5 : 0.0, hum_begin, hum_end);
    }
    c.hum_freqs = freqs;
    c.defect_present = true;
    if (scenario == "hum_49_pure" || scenario == "clean_pure_50hz") {
        c.repair_expected = false;
        c.allow_abstain = true;
        c.clean_ambiguous = scenario == "clean_pure_50hz";
    } else if (scenario == "hum_weak" || scenario == "hum_weak_worsening" || scenario == "hum_drift") {
        c.repair_expected = false;
        c.allow_abstain = true;
    } else {
        c.repair_expected = true;
    }
    if (localized) {
        c.localized = true;
        c.expected_scope = "region";
        c.regions.push_back({-1, hum_begin, hum_end, false});
        c.notes = "localized middle-section hum; outside region must be bit-exact";
    } else if (leftOnly) {
        c.expected_scope = "left";
        c.regions.push_back({0, 0, n, true});
        c.notes = "left-only hum; right channel bit-exact";
    } else if (rightOnly) {
        c.expected_scope = "right";
        c.regions.push_back({1, 0, n, true});
        c.notes = "right-only hum; left channel bit-exact";
    } else if (scenario == "hum_49_harm") {
        c.notes = "49 Hz mains hum with harmonics M03 missed; must be detected";
    } else if (scenario == "hum_weak_worsening" || scenario == "hum_weak") {
        c.notes = "weak hum M02 worsened clean RMS -17.97 dB; abstention or safe improvement required";
    }
    return c;
}

// ---------------------------------------------------------------------------
// DC Offset builder
// ---------------------------------------------------------------------------
M05Case build_dc(const std::string& scenario, const std::string& split,
    double fs, int channels, std::uint64_t seed) {
    auto c = base_case("DC Offset", scenario, split, fs, channels, seed, split);
    const std::size_t n = c.frames();
    if (scenario == "clean_silence") make_base_signal(c, "silence", seed);
    else if (scenario == "clean_asym_bass") {
        for (int ch = 0; ch < channels; ++ch) {
            auto& x = c.clean[static_cast<std::size_t>(ch)];
            for (std::size_t i = 0; i < n; ++i) {
                const double t = static_cast<double>(i) / fs;
                x[i] = 0.30 * std::sin(kTwoPi * 49.0 * t) + 0.12 * std::sin(kTwoPi * 98.0 * t + 0.7) +
                    0.08 * std::sin(kTwoPi * 147.0 * t + 0.2) + 0.05 * std::sin(kTwoPi * 31.0 * t + 0.4);
            }
            center(x); normalize_peak(x, 0.55);
        }
    } else if (scenario == "offset_silence") {
        make_base_signal(c, "silence", seed);
    } else if (scenario == "offset_sine") {
        make_base_signal(c, "sine", seed);
    } else if (scenario == "offset_low_level") {
        make_base_signal(c, "music", seed); for (auto& p : c.clean) normalize_peak(p, 0.08);
    } else if (scenario == "clean_single_outlier") {
        make_base_signal(c, "music", seed);
    } else {
        make_base_signal(c, "music", seed);
    }
    c.input = c.clean;
    if (scenario == "clean_music" || scenario == "clean_asym_bass" ||
        scenario == "clean_silence" || scenario == "clean_single_outlier") {
        if (scenario == "clean_single_outlier") c.input[0].back() = -0.25;
        c.defect_present = false;
        c.notes = scenario == "clean_single_outlier" ? "single final outlier must not trigger persistent DC repair"
            : "clean zero-offset input";
        return c;
    }
    if (scenario == "step_cancel") {
        const double off = 0.03;
        for (auto& p : c.input) for (std::size_t i = 0; i < n; ++i)
            p[i] += (i < n / 2 ? off : -off);
        c.defect_present = true;
        c.repair_expected = false;
        c.allow_abstain = true;
        c.notes = "symmetric step: global mean cancels, local blocks change sign; single stored offset must abstain";
        return c;
    }
    auto add_constant = [&](int ch, double off, std::size_t begin, std::size_t end) {
        if (ch < 0 || ch >= channels) return;
        for (std::size_t i = begin; i < end; ++i) c.input[static_cast<std::size_t>(ch)][i] += off;
    };
    if (scenario == "offset_weak") {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, 0.002, 0, n); c.true_offset[ch] = 0.002; }
        c.repair_expected = true;
    } else if (scenario == "offset_negative_weak") {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, -0.004, 0, n); c.true_offset[ch] = -0.004; }
        c.repair_expected = true;
    } else if (scenario == "offset_medium") {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, -0.02, 0, n); c.true_offset[ch] = -0.02; }
        c.repair_expected = true;
    } else if (scenario == "offset_strong" || scenario == "offset_global_large") {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, 0.07, 0, n); c.true_offset[ch] = 0.07; }
        c.repair_expected = true;
    } else if (scenario == "offset_stereo_diff") {
        if (channels < 2) { c.channels = 2; c.clean.push_back(c.clean[0]); c.input.push_back(c.input[0]); }
        add_constant(0, 0.05, 0, n); add_constant(1, -0.03, 0, n);
        c.true_offset = {0.05, -0.03};
        c.repair_expected = true;
        c.notes = "different channel offsets";
    } else if (scenario == "offset_left_only") {
        if (channels < 2) { c.channels = 2; c.clean.push_back(c.clean[0]); c.input.push_back(c.input[0]); }
        add_constant(0, 0.04, 0, n); c.true_offset = {0.04, 0.0};
        c.repair_expected = true; c.expected_scope = "left";
        c.regions.push_back({0, 0, n, true});
        c.notes = "left-only offset; right channel bit-exact";
    } else if (scenario == "offset_right_only") {
        if (channels < 2) { c.channels = 2; c.clean.push_back(c.clean[0]); c.input.push_back(c.input[0]); }
        add_constant(1, -0.045, 0, n); c.true_offset = {0.0, -0.045};
        c.repair_expected = true; c.expected_scope = "right";
        c.regions.push_back({1, 0, n, true});
        c.notes = "right-only offset; left channel bit-exact";
    } else if (scenario == "offset_short_buffer") {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, -0.015, 0, n); c.true_offset[ch] = -0.015; }
        c.repair_expected = true;
    } else if (scenario == "offset_short_tail") {
        const std::size_t tail = std::max<std::size_t>(64U, n / 4U);
        const std::size_t begin = n - tail;
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, 0.03, begin, n); c.true_offset[ch] = 0.03; }
        c.localized = true; c.expected_scope = "local_tail";
        c.regions.push_back({-1, begin, n, false});
        c.repair_expected = true;
        c.notes = "localized final tail offset; global mean diluted; outside scope bit-exact";
    } else if (scenario == "offset_short_tail_17") {
        const std::size_t tail = std::min<std::size_t>(17U, n / 8U);
        const std::size_t begin = n - tail;
        for (int ch = 0; ch < channels; ++ch) add_constant(ch, 0.08, begin, n);
        c.localized = true; c.expected_scope = "local_tail";
        c.regions.push_back({-1, begin, n, false});
        c.repair_expected = false; c.allow_abstain = true;
        c.notes = "17-sample tail offset short block: reject/abstain unless persistent evidence";
    } else if (scenario == "offset_global_short_tail_outlier") {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, 0.025, 0, n); c.true_offset[ch] = 0.025; }
        c.input[0].back() = -0.30;
        c.repair_expected = true;
        c.notes = "global offset with short final outlier; persistence must survive short tail";
    } else if (scenario == "offset_silence") {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, 0.001, 0, n); c.true_offset[ch] = 0.001; }
        c.repair_expected = true;
    } else if (scenario == "offset_sine") {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, 0.02, 0, n); c.true_offset[ch] = 0.02; }
        c.repair_expected = true;
    } else if (scenario == "offset_low_level") {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, 0.012, 0, n); c.true_offset[ch] = 0.012; }
        c.repair_expected = true;
    } else {
        for (int ch = 0; ch < channels; ++ch) { add_constant(ch, 0.02, 0, n); c.true_offset[ch] = 0.02; }
        c.repair_expected = true;
    }
    c.defect_present = true;
    return c;
}

// ---------------------------------------------------------------------------
// Declip builder
// ---------------------------------------------------------------------------
M05Case build_declip(const std::string& scenario, const std::string& split,
    double fs, int channels, std::uint64_t seed) {
    auto c = base_case("Declip", scenario, split, fs, channels, seed, split);
    const std::size_t n = c.frames();
    auto clean_case = [&](const std::string& kind) {
        if (kind == "music") make_base_signal(c, "music", seed, false);
        else if (kind == "tonal") make_base_signal(c, "tonal", seed);
        else if (kind == "sine440") {
            c.clean.assign(static_cast<std::size_t>(channels), make_sine(fs, n, 440.0, 1.25, 0.3));
            if (channels == 2) c.clean[1] = make_sine(fs, n, 440.0, 1.25, 0.9);
        } else if (kind == "sine2000") {
            c.clean.assign(static_cast<std::size_t>(channels), make_sine(fs, n, 2000.0, 1.20, 0.3));
            if (channels == 2) c.clean[1] = make_sine(fs, n, 2000.0, 1.20, 0.9);
        }
    };
    auto clip_in_place = [&](double rail, int only_channel = -1) {
        c.input = c.clean;
        for (int ch = 0; ch < channels; ++ch) {
            if (only_channel >= 0 && ch != only_channel) continue;
            auto& x = c.input[static_cast<std::size_t>(ch)];
            for (double& v : x) {
                if (v > rail) v = rail;
                else if (v < -rail) v = -rail;
            }
        }
    };
    if (scenario == "clean_music") { clean_case("music"); c.input = c.clean; c.defect_present = false; }
    else if (scenario == "clean_tonal") { clean_case("tonal"); c.input = c.clean; c.defect_present = false; }
    else if (scenario == "clean_quantized_sine" || scenario == "clean_quantized_25hz") {
        c.clean.assign(static_cast<std::size_t>(channels), std::vector<double>(n, 0.0));
        const double f = scenario == "clean_quantized_25hz" ? 25.0 : 440.0;
        const double amp = pick_quantized_peak(fs, n, f, 0.8, seed);
        for (int ch = 0; ch < channels; ++ch)
            c.clean[static_cast<std::size_t>(ch)] = make_quantized_sine(fs, n, f, amp * (ch == 0 ? 1.0 : 0.85));
        c.input = c.clean;
        c.defect_present = false;
        c.notes = "clean quantized sine: staircase equal runs must not be mistaken for clipping (M03 25 Hz FP)";
    } else if (scenario == "clean_square") {
        c.clean.assign(static_cast<std::size_t>(channels), std::vector<double>(n, 0.0));
        for (int ch = 0; ch < channels; ++ch) {
            auto& x = c.clean[static_cast<std::size_t>(ch)];
            for (std::size_t i = 0; i < n; ++i) x[i] = ((i / std::max<std::size_t>(1U, static_cast<std::size_t>(fs / 110.0))) % 2U ? 0.8 : -0.8);
        }
        c.input = c.clean; c.defect_present = false;
    } else if (scenario == "clean_dc_constant") {
        c.clean.assign(static_cast<std::size_t>(channels), std::vector<double>(n, 0.45));
        c.input = c.clean; c.defect_present = false;
    } else if (scenario == "clean_tanh" || scenario == "clean_soft_limiter") {
        clean_case("music");
        for (auto& p : c.clean) {
            for (double& v : p) {
                if (scenario == "clean_tanh") v = 0.85 * std::tanh(1.5 * v / 0.42);
                else { const double a = std::abs(v); v = a > 0.30 ? (v / a) * (0.30 + 0.15 * std::tanh((a - 0.30) / 0.15)) : v; }
            }
            normalize_peak(p, 0.85);
        }
        c.input = c.clean; c.defect_present = false;
    } else if (scenario == "clean_legit_peak" || scenario == "clean_low_amp") {
        clean_case("music"); c.input = c.clean; c.defect_present = false;
    } else {
        // Clipping scenarios.
        double peak = 1.35;
        int only_channel = -1;
        if (scenario == "clip_weak") peak = 1.03;
        else if (scenario == "clip_low_amp") peak = 1.12;
        else if (scenario == "clip_quantized") peak = 1.25;
        if (scenario == "clip_sym_music" || scenario == "clip_stereo_both" || scenario == "clip_quantized" ||
            scenario == "clip_long_buffer" || scenario == "clip_low_amp") clean_case("music");
        else if (scenario == "clip_sym_tonal") clean_case("tonal");
        else if (scenario == "clip_asym_pos") {
            clean_case("music");
            for (int ch = 0; ch < channels; ++ch) {
                auto& x = c.clean[static_cast<std::size_t>(ch)];
                for (std::size_t i = 0; i < n; ++i) {
                    const double t = static_cast<double>(i) / fs;
                    x[i] = 0.75 * std::sin(kTwoPi * 223.7 * t + 0.1 * ch) +
                        0.20 * std::sin(kTwoPi * 447.3 * t + 0.5) + 0.42;
                }
                normalize_peak(x, peak);
            }
        } else if (scenario == "clip_long_sine440" || scenario == "clip_short_buffer") {
            clean_case("sine440"); peak = 1.25;
            if (scenario == "clip_short_buffer") {
                // keep 2048-frame buffer, increase peak relative to rail
                peak = 1.35;
            }
        } else if (scenario == "clip_short_plateau") clean_case("sine2000");
        else if (scenario == "clip_stereo_left_only") {
            clean_case("music");
            for (int ch = 0; ch < channels; ++ch) {
                normalize_peak(c.clean[static_cast<std::size_t>(ch)], ch == 0 ? 1.3 : 0.8);
            }
            peak = 1.3; only_channel = 0;
        } else clean_case("music");
        if (peak > 0.0) for (auto& p : c.clean) normalize_peak(p, peak);
        if (scenario == "clip_quantized") {
            for (auto& p : c.clean)
                for (double& v : p) v = std::round(v * 32767.0) / 32767.0;
        }
        clip_in_place(1.0, only_channel);
        c.defect_present = true;
        for (int ch = 0; ch < channels; ++ch) {
            if (only_channel >= 0 && ch != only_channel) continue;
            const auto regs = find_clip_regions(c.clean[static_cast<std::size_t>(ch)],
                c.input[static_cast<std::size_t>(ch)], 1.0);
            for (const auto& r : regs) c.regions.push_back({ch, r.first, r.second, false});
        }
        const bool hard = (scenario == "clip_short_plateau");
        c.repair_expected = hard;
        c.allow_abstain = !hard;
        if (scenario == "clip_stereo_left_only") {
            c.expected_scope = "left";
            c.notes = "left channel clipped; right clean channel bit-exact";
        } else if (scenario == "clip_quantized") {
            c.notes = "quantized clipped input; abstention motivated";
        } else if (scenario == "clip_long_sine440") {
            c.notes = "long plateau: Hermite support/LPC guard fallback sensitivity";
        } else {
            c.notes = "hard clipping detected from input only; latent bounds supplied by M05 detector policy";
        }
    }
    return c;
}

// ---------------------------------------------------------------------------
// Impulse builder (Declick / Decrackle)
// ---------------------------------------------------------------------------
M05Case build_impulse(const std::string& family, const std::string& scenario, const std::string& split,
    double fs, int channels, std::uint64_t seed) {
    auto c = base_case(family, scenario, split, fs, channels, seed, split);
    const std::size_t n = c.frames();
    std::vector<std::size_t> attacks;
    if (scenario.find("clean_percussion") != std::string::npos ||
        scenario.find("clean_rhythmic") != std::string::npos ||
        scenario.find("clean_percussive") != std::string::npos) {
        make_base_signal(c, "percussive", seed, false, &attacks);
    } else if (scenario.find("clean_cymbal") != std::string::npos ||
               scenario.find("clean_sibilant") != std::string::npos) {
        make_base_signal(c, "music", seed, true);
        // Add legit high-frequency cymbal/sibilant burst, no isolated clicks.
        Rng burst_rng(seed + 77U);
        auto burst = hf_noise(n, 0.16, burst_rng);
        for (int ch = 0; ch < channels; ++ch) {
            const std::size_t start = n / 3U;
            const std::size_t len = n / 5U;
            for (std::size_t j = 0; j < len && start + j < n; ++j) {
                const double env = std::exp(-static_cast<double>(j) / std::max(1.0, fs * 0.015));
                c.clean[static_cast<std::size_t>(ch)][start + j] += burst[start + j] * env;
            }
            normalize_peak(c.clean[static_cast<std::size_t>(ch)], 0.55);
        }
    } else if (scenario.find("clean_silence") != std::string::npos) {
        make_base_signal(c, "silence", seed);
    } else if (scenario.find("click_on_music") != std::string::npos || family == "Declick") {
        make_base_signal(c, scenario.find("clean") != std::string::npos ? "tonal" : "tonal", seed);
    } else {
        make_base_signal(c, "tonal", seed);
    }
    c.input = c.clean;
    const bool clean = scenario.find("clean") != std::string::npos;
    if (clean) {
        c.defect_present = false;
        c.notes = scenario.find("percussion") != std::string::npos || scenario.find("rhythmic") != std::string::npos
            ? "legitimate percussive/rhythmic transients must not be repaired as clicks/crackle"
            : "clean signal, no impulse defect";
        return c;
    }
    c.defect_present = true;
    c.notes = "impulses detected from input only; real impulse_reference_crop with local domains";
    if (family == "Declick") {
        struct Ev { int ch; std::size_t pos; std::size_t len; double amp; int pol; };
        std::vector<Ev> evs;
        auto add_default = [&](std::size_t pos, std::size_t len, double amp, int pol, int ch = 0) {
            evs.push_back({ch, pos, len, amp, pol});
        };
        const std::size_t mid = n / 2U;
        if (scenario == "click_single_pos") add_default(mid, 1, 0.70, 1);
        else if (scenario == "click_single_neg") add_default(mid, 1, 0.70, -1);
        else if (scenario == "click_weak") add_default(mid, 1, 0.12, 1);
        else if (scenario == "click_low_amp") add_default(mid, 1, 0.06, 1);
        else if (scenario == "click_len4") add_default(mid, 4, 0.60, 1);
        else if (scenario == "click_len7") add_default(mid, std::min<std::size_t>(7U, n / 16U), 0.50, -1);
        else if (scenario == "click_stereo_left_only") {
            if (channels < 2) { c.channels = 2; c.clean.push_back(c.clean[0]); c.input.push_back(c.input[0]); }
            add_default(mid, 1, 0.70, 1, 0);
            c.expected_scope = "left"; c.regions.push_back({0, mid, mid + 1, false});
            c.notes = "left-only click; right channel bit-exact";
        } else if (scenario == "click_stereo_both") {
            if (channels < 2) { c.channels = 2; c.clean.push_back(c.clean[0]); c.input.push_back(c.input[0]); }
            add_default(n / 3U, 1, 0.70, 1, 0);
            add_default(2U * n / 3U, 1, 0.60, -1, 1);
        } else if (scenario == "click_two_separated" || scenario == "click_two_same") {
            add_default(n / 4U, 1, 0.65, 1);
            add_default(3U * n / 4U, 1, 0.60, -1);
        } else if (scenario == "click_close_2") {
            add_default(mid, 1, 0.65, 1);
            add_default(mid + 2U, 1, 0.50, 1);
            c.repair_expected = false; c.allow_abstain = true;
            c.notes = "two clicks 2 samples apart: close-event ambiguity; abstention/review acceptable";
        } else if (scenario == "click_near_edge") {
            add_default(1U, 1, 0.70, 1);
            c.repair_expected = false; c.allow_abstain = true;
            c.notes = "click within min_flank boundary: reference must refuse; abstention expected";
        } else if (scenario == "click_on_music") {
            make_base_signal(c, "music", seed, false);
            c.input = c.clean;
            add_default(mid, 1, 0.65, 1);
        } else if (scenario == "click_short_buffer") {
            add_default(n / 2U, 1, 0.70, 1);
        } else {
            // generic fallback
            add_default(mid, 1, 0.65, 1);
        }
        // Apply to input and record truth.
        if (scenario == "click_on_music") c.input = c.clean;
        for (const auto& e : evs) {
            if (e.ch >= static_cast<int>(c.input.size())) continue;
            if (e.ch == 0 && scenario.find("stereo") == std::string::npos) c.input[0] = c.clean[0];
            if (e.ch == 1) c.input[1] = c.clean[1];
        }
        for (const auto& e : evs) {
            add_click(c.input[static_cast<std::size_t>(e.ch)], e.pos, e.len, e.amp, e.pol);
            c.events.push_back({static_cast<double>(e.pos) / fs + (e.len > 1 ? 0.5 * static_cast<double>(e.len - 1) / fs : 0.0),
                e.ch, static_cast<int>(e.len), e.amp});
        }
        const bool hard = (scenario == "click_single_pos" || scenario == "click_single_neg" ||
            scenario == "click_len4" || scenario == "click_len7" || scenario == "click_stereo_left_only" ||
            scenario == "click_stereo_both" || scenario == "click_two_separated" ||
            scenario == "click_two_same" || scenario == "click_on_music" ||
            scenario == "click_short_buffer" || scenario == "click_weak");
        c.repair_expected = hard;
        c.allow_abstain = !hard;
        return c;
    }
    // Decrackle
    Rng rng(seed ^ 0x9e3779b97f4a7c15ULL);
    struct Ev { int ch; std::size_t pos; std::size_t len; double amp; int pol; };
    std::vector<Ev> evs;
    auto add_events = [&](int ch, std::size_t count, double amp_lo, double amp_hi,
        std::size_t step_lo, std::size_t step_hi, std::size_t start) {
        std::size_t pos = start;
        for (std::size_t k = 0; k < count; ++k) {
            if (k > 0) pos += step_lo + static_cast<std::size_t>(rng.uniform() * static_cast<double>(step_hi - step_lo + 1));
            if (pos + 8U >= n) break;
            const std::size_t len = rng.chance(0.30) ? 2U : 1U;
            const double amp = amp_lo + (amp_hi - amp_lo) * rng.uniform();
            const int pol = rng.chance(0.5) ? 1 : -1;
            evs.push_back({ch, pos, len, amp, pol});
        }
    };
    if (scenario == "crackle_irregular" || scenario == "crackle_on_music") {
        if (scenario == "crackle_on_music") { make_base_signal(c, "music", seed, false); c.input = c.clean; }
        add_events(0, 22, 0.08, 0.28, 80, 300, n / 10U);
    } else if (scenario == "crackle_dense") {
        add_events(0, 36, 0.09, 0.24, 28, 28, n / 12U);
    } else if (scenario == "crackle_weak") {
        add_events(0, 20, 0.035, 0.10, 90, 320, n / 10U);
    } else if (scenario == "crackle_stereo_left_only") {
        if (channels < 2) { c.channels = 2; c.clean.push_back(c.clean[0]); c.input.push_back(c.input[0]); }
        add_events(0, 18, 0.08, 0.25, 100, 300, n / 8U);
        c.expected_scope = "left"; c.notes = "left-only crackle; right channel bit-exact";
    } else if (scenario == "crackle_stereo_both") {
        if (channels < 2) { c.channels = 2; c.clean.push_back(c.clean[0]); c.input.push_back(c.input[0]); }
        add_events(0, 16, 0.08, 0.25, 110, 300, n / 8U);
        add_events(1, 14, 0.08, 0.25, 120, 320, n / 7U);
    } else if (scenario == "crackle_short_buffer") {
        add_events(0, 12, 0.08, 0.25, 70, 220, 200U);
    } else if (scenario == "crackle_very_close") {
        const std::size_t start = n / 3U;
        for (std::size_t k = 0; k < 8; ++k) evs.push_back({0, start + 2U * k, 1, 0.15, (k % 2 ? 1 : -1)});
        c.repair_expected = false; c.allow_abstain = true;
        c.notes = "very close crackle samples within order window; ambiguity; abstention acceptable";
    } else if (scenario == "crackle_mixed") {
        add_events(0, 12, 0.04, 0.12, 100, 300, n / 10U);
        add_events(0, 12, 0.12, 0.30, 100, 300, n / 8U);
    } else if (scenario == "crackle_sparse") {
        add_events(0, 8, 0.08, 0.22, 160, 420, n / 8U);
    } else if (scenario == "crackle_long_buffer") {
        add_events(0, 30, 0.08, 0.24, 90, 280, n / 12U);
    } else if (scenario == "crackle_two_bursts") {
        add_events(0, 10, 0.08, 0.24, 80, 180, n / 8U);
        add_events(0, 10, 0.08, 0.24, 80, 180, 2U * n / 3U);
    } else {
        add_events(0, 18, 0.08, 0.25, 100, 300, n / 10U);
    }
    // Reset input from clean, then add events per channel (important for multi-channel).
    c.input = c.clean;
    for (const auto& e : evs) {
        if (e.ch >= static_cast<int>(c.input.size())) continue;
        add_click(c.input[static_cast<std::size_t>(e.ch)], e.pos, e.len, e.amp, e.pol);
        c.events.push_back({static_cast<double>(e.pos) / fs + (e.len > 1 ? 0.5 * static_cast<double>(e.len - 1) / fs : 0.0),
            e.ch, static_cast<int>(e.len), e.amp});
    }
    const bool hard = (scenario == "crackle_irregular" || scenario == "crackle_dense" ||
        scenario == "crackle_on_music" || scenario == "crackle_stereo_left_only" ||
        scenario == "crackle_stereo_both" || scenario == "crackle_short_buffer" ||
        scenario == "crackle_mixed" || scenario == "crackle_sparse" ||
        scenario == "crackle_long_buffer" || scenario == "crackle_two_bursts");
    c.repair_expected = hard;
    c.allow_abstain = !hard;
    return c;
}

// ---------------------------------------------------------------------------
// Noise builder (Denoise / Dehiss)
// ---------------------------------------------------------------------------
M05Case build_noise(const std::string& family, const std::string& scenario, const std::string& split,
    double fs, int channels, std::uint64_t seed) {
    auto c = base_case(family, scenario, split, fs, channels, seed, split);
    const std::size_t n = c.frames();
    const bool dehiss = family == "Dehiss";
    std::string sig = "music";
    if (scenario.find("clean_silence") != std::string::npos || scenario.find("hf_silence") != std::string::npos ||
        scenario == "silence_white") sig = "silence";
    else if (scenario.find("percuss") != std::string::npos) sig = "percussive";
    else if (scenario.find("bright") != std::string::npos) sig = "music_bright";
    else if (scenario.find("decay") != std::string::npos) sig = "decay_tails";
    else if (scenario.find("low_tones") != std::string::npos) sig = "low_tones";
    else if (scenario.find("high_tones") != std::string::npos) sig = "high_tones";
    else if (scenario.find("low_sine") != std::string::npos) sig = "low_sine";
    else if (scenario.find("no_lead") != std::string::npos) sig = "music_no_lead";
    if (sig == "decay_tails") {
        make_base_signal(c, "music", seed, false);
        Rng rng(seed + 55U);
        for (int ch = 0; ch < channels; ++ch) {
            auto& x = c.clean[static_cast<std::size_t>(ch)];
            double lp = 0.0;
            for (int k = 0; k < 5; ++k) {
                const std::size_t pos = n / 8U + static_cast<std::size_t>(k) * n / 9U;
                for (std::size_t j = 0; j < n / 6U && pos + j < n; ++j) {
                    const double env = std::exp(-static_cast<double>(j) / std::max(1.0, fs * 0.03));
                    lp = 0.82 * lp + 0.18 * rng.gaussian();
                    x[pos + j] += env * 0.12 * lp;
                }
            }
            normalize_peak(x, 0.5);
        }
    } else if (sig == "low_tones") {
        c.clean.assign(static_cast<std::size_t>(channels), std::vector<double>(n, 0.0));
        for (int ch = 0; ch < channels; ++ch) {
            auto& x = c.clean[static_cast<std::size_t>(ch)];
            const double t0 = 55.3 + 0.7 * ch;
            for (std::size_t i = 0; i < n; ++i) {
                const double t = static_cast<double>(i) / fs;
                x[i] = 0.22 * std::sin(kTwoPi * t0 * t + 0.2 * ch) +
                    0.12 * std::sin(kTwoPi * (81.7 + 0.5 * ch) * t + 0.4);
            }
            normalize_peak(x, 0.35);
        }
    } else if (sig == "high_tones") {
        c.clean.assign(static_cast<std::size_t>(channels), std::vector<double>(n, 0.0));
        for (int ch = 0; ch < channels; ++ch) {
            auto& x = c.clean[static_cast<std::size_t>(ch)];
            for (std::size_t i = 0; i < n; ++i) {
                const double t = static_cast<double>(i) / fs;
                x[i] = 0.25 * std::sin(kTwoPi * 5000.0 * t) + 0.20 * std::sin(kTwoPi * 7600.0 * t + 0.3) +
                    0.15 * std::sin(kTwoPi * 10200.0 * t + 0.7);
            }
            normalize_peak(x, 0.35);
        }
    } else if (sig == "low_sine") {
        c.clean.assign(static_cast<std::size_t>(channels), std::vector<double>(n, 0.0));
        for (int ch = 0; ch < channels; ++ch) {
            auto& x = c.clean[static_cast<std::size_t>(ch)];
            for (std::size_t i = 0; i < n; ++i) {
                const double t = static_cast<double>(i) / fs;
                x[i] = 0.06 * std::sin(kTwoPi * (55.3 + 1.7 * ch) * t + 0.2) +
                    0.025 * std::sin(kTwoPi * 81.7 * t + 0.4);
            }
            normalize_peak(x, 0.20);
        }
    } else if (sig == "percussive") {
        make_base_signal(c, "percussive", seed, false);
    } else if (sig == "music_bright") {
        make_base_signal(c, "music", seed, true);
    } else if (sig == "music_no_lead") {
        make_base_signal(c, "music", seed, false);
    } else if (sig == "silence") {
        make_base_signal(c, "silence", seed);
    } else {
        make_base_signal(c, "music", seed, false);
    }
    const bool clean = scenario.find("clean") != std::string::npos;
    const bool has_noise = !clean;
    const bool short_noise = scenario == "noise_short_buffer" || scenario == "hf_short_buffer";
    const std::size_t lead = short_noise ? n / 2U :
        ((scenario.find("no_lead") != std::string::npos) ? 0U :
        std::min<std::size_t>(static_cast<std::size_t>(std::llround(fs * 0.022)), n / 5U));
    if (has_noise && sig != "silence") {
        for (auto& p : c.clean) apply_quiet_lead(p, lead, short_noise ? 64U : 128U);
    }
    c.input = c.clean;
    if (!has_noise) {
        c.defect_present = false;
        c.notes = dehiss ? "clean bright/transient input; hiss detector must abstain"
                         : "clean input; denoise detector must abstain";
        return c;
    }
    // Determine noise type and amplitude.
    std::string noise_kind = dehiss ? "hf" : "white";
    double rms = 0.02;
    if (scenario == "white_weak" || scenario == "white_weak_lead") rms = 0.005;
    else if (scenario == "white_med" || scenario == "white_on_music_low") rms = scenario == "white_on_music_low" ? 0.012 : 0.02;
    else if (scenario == "white_strong") rms = 0.06;
    else if (scenario == "colored_med") { noise_kind = "colored"; rms = 0.03; }
    else if (scenario == "colored_strong") { noise_kind = "colored"; rms = 0.055; }
    else if (scenario == "variable_ramp" || scenario == "hf_variable") { noise_kind = "variable"; rms = 0.03; }
    else if (scenario == "hf_weak" || scenario == "hf_weak_music") rms = 0.010;
    else if (scenario == "hf_med" || scenario == "hf_on_music") rms = 0.03;
    else if (scenario == "hf_strong" || scenario == "hf_strong_lead") rms = 0.08;
    else if (scenario == "hf_low_level") rms = 0.02;
    else if (scenario == "white_on_music_low") rms = 0.012;
    const bool localized = scenario.find("localized") != std::string::npos;
    const std::size_t loc_begin = localized ? n / 2U : 0U;
    for (int ch = 0; ch < channels; ++ch) {
        Rng rng(seed + 900U + 17U * static_cast<std::uint64_t>(ch));
        std::vector<double> noise;
        if (noise_kind == "colored") noise = colored_noise(n, rms, rng, 3000.0, fs);
        else if (noise_kind == "hf") noise = hf_noise(n, rms, rng);
        else {
            noise = white_noise(n, noise_kind == "variable" ? 1.0 : rms, rng);
            if (noise_kind == "variable") {
                for (std::size_t i = 0; i < n; ++i) {
                    const double u = n > 1 ? static_cast<double>(i) / static_cast<double>(n - 1) : 0.0;
                    noise[i] *= 0.15 + 0.85 * u * u;
                }
                normalize_rms(noise, rms);
            }
        }
        auto& x = c.input[static_cast<std::size_t>(ch)];
        const std::size_t begin = localized ? loc_begin : 0U;
        for (std::size_t i = begin; i < n; ++i) x[i] += noise[i];
    }
    c.defect_present = true;
    const bool hard = !localized && scenario != "variable_ramp" && scenario != "hf_variable"
        && scenario != "white_weak" && scenario != "white_weak_lead"
        && scenario != "hf_weak" && scenario != "hf_weak_music" && scenario != "hf_low_level";
    c.repair_expected = hard;
    c.allow_abstain = !hard;
    if (localized) {
        c.localized = true; c.expected_scope = "region";
        c.regions.push_back({-1, loc_begin, n, false});
        c.notes = "localized second-half noise; stationary profile/policy may abstain";
    } else {
        c.notes = dehiss ? "high-frequency noise (stationary/hf/variable) over clean/music"
                         : "broadband/colored noise (stationary/variable) over clean/music";
    }
    return c;
}

// ---------------------------------------------------------------------------
// Combined builder
// ---------------------------------------------------------------------------
M05Case build_combined(const std::string& scenario, const std::string& split,
    double fs, int channels, std::uint64_t seed) {
    auto c = base_case("Combined", scenario, split, fs, channels, seed, split);
    const std::size_t n = c.frames();
    make_base_signal(c, "music", seed, false);
    c.input = c.clean;
    if (scenario == "clean_music") {
        c.defect_present = false;
        c.notes = "clean combined baseline";
        return c;
    }
    c.defect_present = true;
    c.repair_expected = true;
    c.allow_abstain = scenario.find("clip") != std::string::npos ||
        scenario == "noise_plus_hum_stereo";
    c.repair_expected = !c.allow_abstain;
    const std::size_t lead = std::min<std::size_t>(static_cast<std::size_t>(std::llround(fs * 0.022)), n / 5U);
    auto add_dc = [&](double off) { for (auto& p : c.input) for (double& v : p) v += off; };
    auto add_hum_all = [&](double f0, double amp) {
        std::vector<double> fr{f0, 2.0 * f0, 3.0 * f0}, am{amp, amp * 0.4, amp * 0.2}, ph{0.3, 0.7, 1.1};
        for (auto& p : c.input) add_hum(p, fs, fr, am, ph);
    };
    auto add_hf = [&](double rms) {
        for (std::size_t ch = 0; ch < c.input.size(); ++ch) {
            Rng rng(seed + 300U + 9U * ch);
            const auto noise = hf_noise(n, rms, rng);
            for (std::size_t i = 0; i < n; ++i) c.input[ch][i] += noise[i];
        }
    };
    auto add_white = [&](double rms) {
        for (std::size_t ch = 0; ch < c.input.size(); ++ch) {
            Rng rng(seed + 500U + 9U * ch);
            const auto noise = white_noise(n, rms, rng);
            for (std::size_t i = 0; i < n; ++i) c.input[ch][i] += noise[i];
        }
    };
    auto add_clip = [&]() {
        for (auto& p : c.clean) normalize_peak(p, 1.30);
        for (auto& p : c.input) normalize_peak(p, 1.30);
        for (std::size_t ch = 0; ch < c.input.size(); ++ch) {
            // Reconstruct input from clean then clamp to avoid amplifying other defects.
            c.input[ch] = c.clean[ch];
            for (double& v : c.input[ch]) { if (v > 1.0) v = 1.0; else if (v < -1.0) v = -1.0; }
        }
    };
    if (scenario == "dc_plus_hum") { add_dc(0.04); add_hum_all(50.0, 0.03); c.sequence = {"DC Offset", "Dehum"}; }
    else if (scenario == "hum_plus_hf") { add_hf(0.03); add_hum_all(50.0, 0.03); c.sequence = {"Dehiss", "Dehum"}; }
    else if (scenario == "click_plus_dc") {
        add_dc(0.03);
        for (auto& p : c.input) { const std::size_t pos = n / 3U; add_click(p, pos, 1, 0.5, 1); }
        c.sequence = {"DC Offset", "Declick"};
    } else if (scenario == "click_plus_hum") {
        add_dc(0.0); add_hum_all(60.0, 0.03);
        add_click(c.input[0], n / 2U, 1, 0.5, 1);
        c.sequence = {"Dehum", "Declick"};
    } else if (scenario == "clip_plus_dc" || scenario == "clip_plus_click") {
        add_clip();
        if (scenario == "clip_plus_dc") { add_dc(0.03); c.sequence = {"DC Offset", "Declip"}; }
        else { add_click(c.input[0], n / 2U, 1, 0.5, 1); c.sequence = {"Declick", "Declip"}; }
        c.allow_abstain = true;
    } else if (scenario == "dc_plus_noise" || scenario == "clip_plus_noise") {
        if (scenario == "clip_plus_noise") add_clip();
        add_dc(0.035); add_white(0.025); c.sequence = {"DC Offset", "Denoise"};
        c.allow_abstain = true;
    } else if (scenario == "noise_plus_hum_stereo") {
        if (c.channels < 2) { c.channels = 2; c.clean.push_back(c.clean[0]); c.input.push_back(c.input[0]); }
        add_white(0.02); add_hum_all(60.0, 0.03); c.sequence = {"Denoise", "Dehum"};
    } else if (scenario == "three_defects_dc_hum_hf") {
        add_dc(0.035); add_hf(0.03); add_hum_all(50.0, 0.03); c.sequence = {"DC Offset", "Dehiss", "Dehum"};
    } else {
        add_dc(0.03); c.sequence = {"DC Offset"};
    }
    for (auto& p : c.clean) for (double v : p) if (!std::isfinite(v)) throw std::runtime_error("M05 combined nonfinite clean");
    for (auto& p : c.input) for (double v : p) if (!std::isfinite(v)) throw std::runtime_error("M05 combined nonfinite input");
    c.notes = "concomitant defects; sequential independent detectors/real repairers; final output measured vs clean";
    (void)lead;
    return c;
}

M05Case build_case(const std::string& family, const std::string& scenario, const std::string& split,
    std::size_t split_index, double fs, int channels, std::uint64_t seed) {
    if (family == "Dehum") return build_dehum(scenario, split, fs, channels, seed);
    if (family == "DC Offset") return build_dc(scenario, split, fs, channels, seed);
    if (family == "Declip") return build_declip(scenario, split, fs, channels, seed);
    if (family == "Declick" || family == "Decrackle") return build_impulse(family, scenario, split, fs, channels, seed);
    if (family == "Denoise" || family == "Dehiss") return build_noise(family, scenario, split, fs, channels, seed);
    if (family == "Combined") return build_combined(scenario, split, fs, channels, seed);
    (void)split_index;
    return {};
}

} // namespace

std::uint64_t stable_fnv1a_64(const std::string& s) noexcept { return fnv1a_env(s); }

std::vector<M05Case> build_corpus(const std::string& mode, std::uint64_t seed,
    const std::string& split) {
    const std::array<std::string, 7> families{"Dehum", "DC Offset", "Declip", "Declick", "Decrackle", "Denoise", "Dehiss"};
    std::size_t split_index = 0;
    if (split == "calibration") split_index = 1;
    else if (split == "holdout") split_index = 2;
    else if (split == "development") split_index = 0;
    std::vector<M05Case> out;
    std::set<std::string> used_ids;
    auto make_seed = [&](const std::string& family, const std::string& scenario,
        double fs, int channels) {
        std::ostringstream os;
        os << seed << "|" << split << "|" << family << "|" << scenario << "|"
           << static_cast<long long>(fs) << "|" << channels;
        return fnv1a_env(os.str());
    };
    auto append_case = [&](const std::string& family, const std::string& scenario,
        double fs, int channels) {
        const auto initial_seed = make_seed(family, scenario, fs, channels);
        // Some targeted scenarios coincide with the standard rate/channel grid.
        // Keep the original first draw; generate an independent deterministic
        // signal for every subsequent occurrence, never relabel identical PCM.
        for (std::size_t occurrence = 0; occurrence < 64; ++occurrence) {
            const auto case_seed = occurrence == 0 ? initial_seed :
                fnv1a_env(std::to_string(initial_seed) + "|repeat|" + std::to_string(occurrence));
            auto c = build_case(family, scenario, split, split_index, fs, channels, case_seed);
            if (used_ids.insert(c.id).second) {
                out.push_back(std::move(c));
                return;
            }
        }
        throw std::runtime_error("M05 unique case seed exhausted");
    };
    auto add_family = [&](const std::string& family) {
        const auto generic = generic_scenarios(family);
        const auto targeted = targeted_scenarios(family);
        const auto extra = extended_scenarios(family);
        // Grid: every rate and both mono/stereo in every split.
        for (std::size_t r = 0; r < kRates.size(); ++r) {
            for (int chidx = 0; chidx < 2; ++chidx) {
                const int channels = chidx == 0 ? 1 : 2;
                const std::size_t idx = r * 2U + static_cast<std::size_t>(chidx);
                const std::string scenario = generic[(idx + split_index * 2U) % generic.size()];
                const double fs = kRates[r];
                append_case(family, scenario, fs, channels);
            }
        }
        auto add_tier = [&](const std::vector<std::string>& tier, std::size_t rate_offset) {
            for (std::size_t i = 0; i < tier.size(); ++i) {
                const std::string& scenario = tier[i];
                int channels = ((i + split_index) % 2U == 0) ? 2 : 1;
                if (scenario.find("stereo") != std::string::npos ||
                    scenario.find("left_only") != std::string::npos ||
                    scenario.find("right_only") != std::string::npos ||
                    scenario.find("stereo_diff") != std::string::npos)
                    channels = 2;
                const double fs = kRates[(i + rate_offset + split_index) % kRates.size()];
                append_case(family, scenario, fs, channels);
            }
        };
        add_tier(targeted, 0U);
        if (mode == "extended") add_tier(extra, 3U);
    };
    for (const auto& family : families) add_family(family);
    add_family("Combined");
    return out;
}

std::string holdout_manifest(const std::vector<M05Case>& holdout) {
    std::ostringstream os;
    os << "M05_HOLDOUT_V1\n";
    for (const auto& c : holdout) {
        os << c.id << "|" << c.family << "|" << c.split << "|" << c.scenario << "|"
           << static_cast<long long>(c.fs) << "|" << c.channels << "|" << c.frames() << "|"
           << c.seed << "|" << (c.defect_present ? 1 : 0) << "|" << (c.repair_expected ? 1 : 0) << "\n";
    }
    return os.str();
}

} // namespace autoheal_m05
