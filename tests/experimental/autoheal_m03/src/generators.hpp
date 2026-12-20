#pragma once

#include "common.hpp"


namespace autoheal_m03 {

inline void add_sine_env(std::vector<double>& x, int fs, double freq, double amp,
    double start_s, double dur_s, double phase0, double attack_s = 0.005,
    double release_s = 0.02, double decay_s = 0.0, double vib_hz = 0.0,
    double vib_rate = 0.0) {
    const auto N = x.size();
    const auto n0 = static_cast<std::int64_t>(std::llround(start_s * fs));
    const auto n1 = static_cast<std::int64_t>(std::llround((start_s + dur_s) * fs));
    const auto lo = std::max<std::int64_t>(0, n0);
    const auto hi = std::min<std::int64_t>(static_cast<std::int64_t>(N), n1);
    const double twoPi = 2.0 * kPi;
    for (std::int64_t n = lo; n < hi; ++n) {
        const double t = static_cast<double>(n - n0) / static_cast<double>(fs);
        double env = 1.0;
        if (attack_s > 0.0 && t < attack_s) {
            env *= 0.5 - 0.5 * std::cos(kPi * t / attack_s);
        }
        const double remain = dur_s - t;
        if (release_s > 0.0 && remain < release_s) {
            env *= 0.5 - 0.5 * std::cos(kPi * std::max(0.0, remain) / release_s);
        }
        if (decay_s > 0.0) env *= std::exp(-t / decay_s);
        double phase = twoPi * freq * t + phase0;
        if (vib_rate > 0.0) {
            phase += twoPi * (vib_hz / (twoPi * vib_rate)) * (1.0 - std::cos(twoPi * vib_rate * t));
        }
        x[static_cast<std::size_t>(n)] += amp * env * std::sin(phase);
    }
}

inline void fade_edges(std::vector<double>& x, int fs, double fade_s = 0.002) {
    const auto n = x.size();
    const auto f = std::min<std::size_t>(n / 2U, static_cast<std::size_t>(std::llround(fade_s * fs)));
    if (f < 2U) return;
    for (std::size_t i = 0; i < f; ++i) {
        const double w = 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / static_cast<double>(f));
        x[i] *= w;
        x[n - 1U - i] *= w;
    }
}

inline void normalize_rms(std::vector<double>& x, double target_rms) {
    const double r = rms(x);
    if (r <= 0.0) return;
    const double g = target_rms / r;
    for (double& v : x) v *= g;
}

inline void scale_if_hot(Case& c, double limit = 0.90) {
    double peak = 0.0;
    for (const auto& ch : c.channels_pcm) peak = std::max(peak, max_abs(ch));
    if (peak > limit && peak > 0.0) {
        const double g = limit / peak;
        for (auto& ch : c.channels_pcm) for (double& v : ch) v *= g;
    }
}

inline void add_music_bed(Case& c, Rng& rng, double bed_amp, bool sparse = false) {
    static constexpr double scale[] = {
        110.0, 130.8128, 146.8324, 164.8138, 196.0, 220.0, 261.6256,
        293.6648, 329.6276, 392.0, 440.0, 523.2511, 659.2551, 783.9909
    };
    const double dur = c.duration_s;
    const int notes = std::max(3, static_cast<int>(std::ceil(dur * (sparse ? 1.2 : 2.8))));
    for (int ch = 0; ch < c.channels; ++ch) {
        auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        for (int k = 0; k < notes; ++k) {
            const double f = scale[rng.index(sizeof(scale) / sizeof(scale[0]))];
            const double start = rng.range(0.02, std::max(0.05, dur * 0.80));
            const double note_dur = rng.range(0.25, std::min(0.85, dur * 0.55));
            const double amp = bed_amp * rng.range(0.45, 0.95) *
                (c.channels == 2 ? (ch == 0 ? rng.range(0.75, 1.0) : rng.range(0.55, 0.95)) : 1.0);
            const double phase = rng.range(0.0, 2.0 * kPi);
            const double decay = rng.chance(0.35) ? rng.range(0.18, 0.45) : 0.0;
            const double vib = rng.chance(0.25) ? f * rng.range(0.0005, 0.0025) : 0.0;
            add_sine_env(x, c.sample_rate, f, amp, start, note_dur, phase,
                0.008, 0.06, decay, vib, 5.4);
            add_sine_env(x, c.sample_rate, f * 2.0, amp * 0.34, start, note_dur, phase * 1.3,
                0.009, 0.07, decay, vib * 2.0, 5.4);
            add_sine_env(x, c.sample_rate, f * 3.0, amp * 0.16, start, note_dur, phase * 0.7,
                0.010, 0.08, decay, vib * 3.0, 5.4);
            add_sine_env(x, c.sample_rate, f * 4.0, amp * 0.08, start, note_dur, phase * 1.9,
                0.011, 0.09, decay, vib * 4.0, 5.4);
        }
    }
}

inline std::vector<double> highpass_noise(Rng& rng, std::size_t n, int fs,
    double target_rms, double cutoff_hz = 4500.0) {
    std::vector<double> w(n), y(n, 0.0);
    for (auto& v : w) v = rng.gaussian();
    const double a = static_cast<double>(fs) / (static_cast<double>(fs) + 2.0 * kPi * cutoff_hz);
    double prev_x = 0.0, prev_y = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double cur = a * (prev_y + w[i] - prev_x);
        y[i] = cur;
        prev_x = w[i];
        prev_y = cur;
    }
    normalize_rms(y, target_rms);
    return y;
}

inline std::vector<double> lowmid_noise(Rng& rng, std::size_t n, int fs,
    double target_rms, double cutoff_hz = 3000.0) {
    std::vector<double> y(n, 0.0);
    const double a = 1.0 - std::exp(-2.0 * kPi * cutoff_hz / static_cast<double>(fs));
    double s1 = 0.0, s2 = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double x = rng.gaussian();
        s1 += a * (x - s1);
        s2 += a * (s1 - s2);
        y[i] = s2;
    }
    normalize_rms(y, target_rms);
    return y;
}

inline void add_hiss(Case& c, Rng& rng, double rms_amp, int only_channel = -1) {
    for (int ch = 0; ch < c.channels; ++ch) {
        if (only_channel >= 0 && ch != only_channel) continue;
        auto noise = highpass_noise(rng, c.channels_pcm[0].size(), c.sample_rate, rms_amp, 4500.0);
        for (std::size_t i = 0; i < noise.size(); ++i) {
            c.channels_pcm[static_cast<std::size_t>(ch)][i] += noise[i];
        }
    }
}

inline void add_lowmid_noise(Case& c, Rng& rng, double rms_amp) {
    for (int ch = 0; ch < c.channels; ++ch) {
        auto noise = lowmid_noise(rng, c.channels_pcm[0].size(), c.sample_rate, rms_amp, 3000.0);
        for (std::size_t i = 0; i < noise.size(); ++i) {
            c.channels_pcm[static_cast<std::size_t>(ch)][i] += noise[i];
        }
    }
}

inline void add_hum(Case& c, double f0, double amp, int only_channel = -1) {
    static constexpr double harm[] = {1.0, 0.34, 0.21, 0.13, 0.08};
    for (int ch = 0; ch < c.channels; ++ch) {
        if (only_channel >= 0 && ch != only_channel) continue;
        const double ch_gain = (only_channel >= 0) ? 1.0 : (ch == 0 ? 1.0 : 0.82);
        auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        const auto n = x.size();
        const double twoPi = 2.0 * kPi;
        for (std::size_t i = 0; i < n; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(c.sample_rate);
            double v = 0.0;
            for (std::size_t h = 0; h < sizeof(harm) / sizeof(harm[0]); ++h) {
                v += harm[h] * std::sin(twoPi * f0 * static_cast<double>(h + 1U) * t +
                    static_cast<double>(h) * 0.37);
            }
            x[i] += amp * ch_gain * v;
        }
        fade_edges(x, c.sample_rate, 0.001);
    }
}

inline void add_cymbal_burst(Case& c, Rng& rng, double start_s, double amp,
    double decay_s, int channel = -1) {
    for (int ch = 0; ch < c.channels; ++ch) {
        if (channel >= 0 && ch != channel) continue;
        const auto n0 = static_cast<std::size_t>(std::llround(start_s * c.sample_rate));
        const auto len = static_cast<std::size_t>(std::llround(std::min(c.duration_s * 0.4, decay_s * 4.0) * c.sample_rate));
        if (n0 >= c.channels_pcm[0].size()) continue;
        const auto count = std::min(len, c.channels_pcm[0].size() - n0);
        if (count < 2U) continue;
        auto noise = highpass_noise(rng, count, c.sample_rate, 1.0, 5200.0);
        auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        const double twoPi = 2.0 * kPi;
        for (std::size_t i = 0; i < count; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(c.sample_rate);
            const double attack = 1.0 - std::exp(-t / 0.0015);
            const double env = attack * std::exp(-t / decay_s);
            const double metallic = 0.35 * std::sin(twoPi * (7300.0 + double(ch) * 410.0) * t) *
                std::exp(-t / (decay_s * 0.6));
            x[n0 + i] += amp * (noise[i] * env + metallic);
        }
    }
}

inline void add_sibilant(Case& c, Rng& rng, double start_s, double amp) {
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto n0 = static_cast<std::size_t>(std::llround(start_s * c.sample_rate));
        const auto len = static_cast<std::size_t>(std::llround(0.085 * c.sample_rate));
        if (n0 >= c.channels_pcm[0].size()) continue;
        const auto count = std::min(len, c.channels_pcm[0].size() - n0);
        if (count < 2U) continue;
        auto noise = highpass_noise(rng, count, c.sample_rate, 1.0, 5500.0);
        auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        for (std::size_t i = 0; i < count; ++i) {
            const double u = static_cast<double>(i) / static_cast<double>(count);
            const double env = std::sin(kPi * u) * std::sin(kPi * u);
            x[n0 + i] += amp * noise[i] * env;
        }
    }
}

inline void add_percussion(Case& c, Rng& rng, double start_s, int kind, double amp) {
    // kind: 0 kick-like, 1 snare-like, 2 hi-hat-like. All are broad musical
    // transients, not single-sample defects.
    const auto fs = c.sample_rate;
    for (int ch = 0; ch < c.channels; ++ch) {
        auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        const auto n0 = static_cast<std::size_t>(std::llround(start_s * fs));
        if (n0 >= x.size()) continue;
        if (kind == 0) {
            const auto count = std::min<std::size_t>(x.size() - n0, static_cast<std::size_t>(0.20 * fs));
            double phase = 0.0;
            for (std::size_t i = 0; i < count; ++i) {
                const double t = static_cast<double>(i) / static_cast<double>(fs);
                const double f = 48.0 + 75.0 * std::exp(-t / 0.035);
                phase += 2.0 * kPi * f / static_cast<double>(fs);
                const double env = (1.0 - std::exp(-t / 0.002)) * std::exp(-t / 0.075);
                x[n0 + i] += amp * env * std::sin(phase);
            }
        } else if (kind == 1) {
            const auto count = std::min<std::size_t>(x.size() - n0, static_cast<std::size_t>(0.16 * fs));
            double lp = 0.0;
            const double a = 1.0 - std::exp(-2.0 * kPi * 4200.0 / static_cast<double>(fs));
            for (std::size_t i = 0; i < count; ++i) {
                const double t = static_cast<double>(i) / static_cast<double>(fs);
                const double w = rng.gaussian();
                lp += a * (w - lp);
                const double env = (1.0 - std::exp(-t / 0.0015)) * std::exp(-t / 0.055);
                x[n0 + i] += amp * env * (0.55 * lp + 0.30 * std::sin(2.0 * kPi * 185.0 * t));
            }
        } else {
            const auto count = std::min<std::size_t>(x.size() - n0, static_cast<std::size_t>(0.075 * fs));
            auto noise = highpass_noise(rng, count, fs, 1.0, 6000.0);
            for (std::size_t i = 0; i < count; ++i) {
                const double t = static_cast<double>(i) / static_cast<double>(fs);
                const double env = (1.0 - std::exp(-t / 0.0008)) * std::exp(-t / 0.022);
                x[n0 + i] += amp * env * noise[i];
            }
        }
    }
}

inline void add_click(Case& c, double time_s, double amp, int channel = -1) {
    for (int ch = 0; ch < c.channels; ++ch) {
        if (channel >= 0 && ch != channel) continue;
        auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        const auto pos = static_cast<std::size_t>(std::llround(time_s * c.sample_rate));
        if (pos >= 2U && pos + 2U < x.size()) x[pos] += ((ch % 2) == 0 ? amp : -amp);
    }
}

inline std::vector<double> add_crackle_events(Case& c, Rng& rng, double rate_per_s,
    double amp_min, double amp_max, int only_channel = -1) {
    std::vector<double> times;
    const double dur = c.duration_s;
    double t = 0.12;
    while (t < dur - 0.12) {
        // Bursty/irregular arrivals: exponential-like gaps with occasional clusters.
        const double mean_gap = 1.0 / std::max(1.0, rate_per_s);
        const double gap = -std::log(std::max(1e-6, 1.0 - rng.uniform())) * mean_gap;
        // Cluster: with small probability, shorten the next few gaps.
        const double step = rng.chance(0.18) ? gap * 0.08 : gap;
        t += std::max(0.001, step);
        if (t >= dur - 0.12) break;
        const double amp = rng.chance(0.75) ? rng.range(amp_min, amp_max) : rng.range(amp_min * 0.45, amp_min);
        add_click(c, t, amp, only_channel);
        times.push_back(t);
    }
    return times;
}

inline void add_square_wave(Case& c, double freq, double amp, int only_channel = -1) {
    for (int ch = 0; ch < c.channels; ++ch) {
        if (only_channel >= 0 && ch != only_channel) continue;
        auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        for (std::size_t i = 0; i < x.size(); ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(c.sample_rate);
            const double phase = std::fmod(freq * t, 1.0);
            x[i] += (phase < 0.5 ? amp : -amp);
        }
        fade_edges(x, c.sample_rate, 0.004);
    }
}

inline void normalize_peak(Case& c, double target_peak) {
    double peak = 0.0;
    for (const auto& ch : c.channels_pcm) peak = std::max(peak, max_abs(ch));
    if (peak <= 0.0 || target_peak <= 0.0) return;
    const double g = target_peak / peak;
    for (auto& ch : c.channels_pcm) for (double& v : ch) v *= g;
}

inline void apply_hard_clip(Case& c, double gain, double rail) {
    for (auto& x : c.channels_pcm) {
        for (double& v : x) {
            const double y = gain * v;
            v = std::max(-rail, std::min(rail, y));
        }
    }
}

inline void apply_soft_saturation(Case& c, double drive, double out_peak) {
    const double norm = std::tanh(drive);
    for (auto& x : c.channels_pcm) {
        for (double& v : x) {
            v = out_peak * std::tanh(drive * v) / norm;
        }
    }
}

inline void apply_smooth_limiter(Case& c, double threshold) {
    for (auto& x : c.channels_pcm) {
        double env = 0.0;
        const double attack = 0.004;
        const double release = 0.060;
        const auto fs = static_cast<double>(c.sample_rate);
        for (double& v : x) {
            const double a = std::abs(v);
            const double coef = a > env ? attack : release;
            env += (a - env) * std::min(1.0, coef * fs / 1000.0);
            const double g = env > 1e-12 ? (threshold * std::tanh(env / threshold)) / env : 1.0;
            v *= g;
        }
    }
}

inline Case make_case(const std::string& split, const std::string& id,
    const std::string& scenario, int fs, int channels, double duration,
    const std::string& level) {
    Case c;
    c.split = split;
    c.id = id;
    c.scenario = scenario;
    c.sample_rate = fs;
    c.channels = channels;
    c.duration_s = duration;
    c.level = level;
    const auto n = static_cast<std::size_t>(std::llround(duration * fs));
    c.channels_pcm.assign(static_cast<std::size_t>(channels), std::vector<double>(n, 0.0));
    return c;
}

inline void ensure_events(Case& c, Detector d, const std::vector<double>& times, int channel = -1) {
    auto& ev = c.expected_events[static_cast<std::size_t>(d)];
    ev.clear();
    for (double t : times) {
        ev.push_back(EventSpan{t, t, channel < 0 ? 0 : channel, 1.0});
    }
}

inline std::vector<Case> build_suite(const std::string& split, std::uint64_t seed_base) {
    std::vector<Case> cases;
    std::uint64_t counter = 0;
    const auto seed = [&]() { return seed_base + (++counter) * 0x9e3779b97f4a7c15ULL; };
    const int rates[3] = {44100, 48000, 96000};
    const double durations[3] = {1.6, 2.4, 3.2};
    const char* level_names[3] = {"low", "medium", "high"};
    const double level_gain[3] = {0.55, 1.0, 1.35};

    auto add = [&](Case&& c) { cases.push_back(std::move(c)); };
    auto idx = [](int i) { return i % 3; };

    // 1. Silence and quasi-silence.
    for (int k = 0; k < 3; ++k) {
        auto c = make_case(split, "silence_" + std::to_string(k), "silence",
            rates[k], k % 2 == 0 ? 2 : 1, durations[k], "silence");
        add(std::move(c));
    }
    for (int k = 0; k < 6; ++k) {
        const double amp = (k % 3 == 0) ? 2e-6 : (k % 3 == 1 ? 2e-5 : 8e-5);
        auto c = make_case(split, "near_silence_" + std::to_string(k), "near_silence",
            rates[idx(k)], k % 2 == 0 ? 2 : 1, durations[idx(k)], "quasi_silence");
        Rng rng(seed());
        for (int ch = 0; ch < c.channels; ++ch) {
            auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
            for (auto& v : x) v = amp * rng.gaussian();
        }
        add(std::move(c));
    }

    // 2. Clean music across rates, levels, durations and channel counts.
    for (int k = 0; k < 9; ++k) {
        auto c = make_case(split, "clean_music_" + std::to_string(k), "clean_music",
            rates[idx(k)], k % 2 == 0 ? 2 : 1, durations[idx(k / 3 + k)],
            level_names[k % 3]);
        Rng rng(seed());
        add_music_bed(c, rng, 0.11 * level_gain[k % 3], false);
        scale_if_hot(c, 0.88);
        add(std::move(c));
    }

    // 3. Musical confounders: bass notes near mains, cymbals/sibilants,
    //    percussion and granular texture.
    for (int k = 0; k < 8; ++k) {
        auto c = make_case(split, "music_confounders_" + std::to_string(k),
            "music_confounders", rates[idx(k)], k % 3 == 0 ? 1 : 2,
            durations[idx(k + 1)], level_names[k % 3]);
        Rng rng(seed());
        add_music_bed(c, rng, 0.095 * level_gain[k % 3], false);
        // Pitched bass notes deliberately not at 50/60 Hz and decaying/vibrato.
        for (int m = 0; m < 3; ++m) {
            const double f = (m % 2 == 0) ? rng.range(53.0, 57.0) : rng.range(63.0, 68.0);
            add_sine_env(c.channels_pcm[static_cast<std::size_t>(m % c.channels)],
                c.sample_rate, f, 0.22, 0.12 + 0.38 * m, 0.42, rng.range(0.0, 6.28),
                0.004, 0.05, 0.18, 0.8, 4.7);
        }
        // Legitimate high-frequency bursts: cymbals and sibilants.
        for (int m = 0; m < 4; ++m) {
            add_cymbal_burst(c, rng, 0.20 + 0.31 * m + rng.range(-0.02, 0.02),
                0.11 * level_gain[k % 3], rng.range(0.05, 0.16), m % c.channels);
        }
        add_sibilant(c, rng, 0.45, 0.10 * level_gain[k % 3]);
        add_sibilant(c, rng, 1.05, 0.08 * level_gain[k % 3]);
        // Legitimate percussive attacks.
        for (int m = 0; m < 5; ++m) {
            add_percussion(c, rng, 0.15 + 0.27 * m, m % 3, 0.26 * level_gain[k % 3]);
        }
        scale_if_hot(c, 0.88);
        add(std::move(c));
    }

    // 4. Dehum positives: mains hum and hum+music, mono/stereo/asymmetric.
    for (int k = 0; k < 10; ++k) {
        const int fs = rates[idx(k)];
        const double dur = durations[idx(k + 2)];
        const std::string lvl = level_names[k % 3];
        const double g = level_gain[k % 3];
        const bool with_music = (k % 2 == 1) || k >= 8;
        auto c = make_case(split, "hum_" + std::to_string(k),
            with_music ? "hum_plus_music" : "hum_only",
            fs, (k % 3 == 0) ? 1 : 2, dur, lvl);
        Rng rng(seed());
        if (with_music) add_music_bed(c, rng, 0.085 * g, false);
        const double f0 = (k % 2 == 0) ? 50.0 : 60.0;
        const double amp = 0.011 * g * (1.0 + 0.12 * (k % 3));
        const int only = (c.channels == 2 && k % 4 == 3) ? 1 : -1;
        add_hum(c, f0, amp, only);
        scale_if_hot(c, 0.90);
        c.truth[static_cast<std::size_t>(Detector::Dehum)] = true;
        add(std::move(c));
    }

    // 5. Dehiss positives: stationary high-band hiss alone, with music, asymmetric.
    for (int k = 0; k < 10; ++k) {
        const int fs = rates[idx(k)];
        const double dur = durations[idx(k + 1)];
        const std::string lvl = level_names[k % 3];
        const double g = level_gain[k % 3];
        const bool with_music = (k % 2 == 1) || k >= 8;
        auto c = make_case(split, "hiss_" + std::to_string(k),
            with_music ? "hiss_plus_music" : "hiss_only",
            fs, (k % 4 == 0) ? 1 : 2, dur, lvl);
        Rng rng(seed());
        if (with_music) add_music_bed(c, rng, 0.075 * g, false);
        const double hiss_rms = 0.011 * g * (0.8 + 0.15 * (k % 4));
        const int only = (c.channels == 2 && k % 5 == 4) ? 0 : -1;
        add_hiss(c, rng, hiss_rms, only);
        scale_if_hot(c, 0.92);
        c.truth[static_cast<std::size_t>(Detector::Dehiss)] = true;
        add(std::move(c));
    }

    // 6. Cymbal/sibilant confounders with no stationary hiss.
    for (int k = 0; k < 5; ++k) {
        auto c = make_case(split, "cymbals_sibilants_" + std::to_string(k),
            "cymbals_sibilants", rates[idx(k)], k % 2 == 0 ? 2 : 1,
            durations[idx(k + 2)], level_names[k % 3]);
        Rng rng(seed());
        add_music_bed(c, rng, 0.085 * level_gain[k % 3], false);
        for (int m = 0; m < 5; ++m) {
            add_cymbal_burst(c, rng, 0.16 + 0.28 * m + rng.range(-0.03, 0.03),
                0.16 * level_gain[k % 3], rng.range(0.04, 0.14), m % c.channels);
        }
        for (int m = 0; m < 4; ++m) add_sibilant(c, rng, 0.30 + 0.42 * m, 0.12 * level_gain[k % 3]);
        scale_if_hot(c, 0.88);
        add(std::move(c));
    }

    // 7. Declick positives: sparse isolated clicks with known event times.
    for (int k = 0; k < 10; ++k) {
        const int fs = rates[idx(k)];
        const double dur = durations[idx(k + 2)];
        const std::string lvl = level_names[k % 3];
        const double g = level_gain[k % 3];
        auto c = make_case(split, "clicks_" + std::to_string(k), "clicks_sparse",
            fs, (k % 3 == 0) ? 1 : 2, dur, lvl);
        Rng rng(seed());
        add_music_bed(c, rng, 0.065 * g, false);
        const int count = 2 + (k % 4); // sparse
        std::vector<double> times;
        for (int m = 0; m < count; ++m) {
            const double t = 0.16 + (dur - 0.32) * (static_cast<double>(m) + 0.35 + 0.30 * rng.uniform()) /
                static_cast<double>(count);
            times.push_back(t);
            const double amp = 0.075 * g * (1.0 + 0.28 * (k % 3));
            const int ch = (c.channels == 2) ? (m % 2) : 0;
            add_click(c, t, amp, ch);
        }
        scale_if_hot(c, 0.92);
        c.truth[static_cast<std::size_t>(Detector::Declick)] = true;
        ensure_events(c, Detector::Declick, times);
        add(std::move(c));
    }

    // 8. Decrackle positives: dense irregular low-level crackle events.
    for (int k = 0; k < 10; ++k) {
        const int fs = rates[idx(k)];
        const double dur = durations[idx(k + 1)];
        const std::string lvl = level_names[k % 3];
        const double g = level_gain[k % 3];
        auto c = make_case(split, "crackle_" + std::to_string(k), "crackle_dense",
            fs, (k % 4 == 0) ? 1 : 2, dur, lvl);
        Rng rng(seed());
        add_music_bed(c, rng, 0.055 * g, true);
        const double rate = 18.0 + 7.0 * (k % 4);
        const double amp_min = 0.0038 * g;
        const double amp_max = 0.011 * g;
        const int ch = (c.channels == 2 && k % 5 == 4) ? 1 : -1;
        auto times = add_crackle_events(c, rng, rate, amp_min, amp_max, ch);
        scale_if_hot(c, 0.92);
        c.truth[static_cast<std::size_t>(Detector::Decrackle)] = true;
        ensure_events(c, Detector::Decrackle, times, ch < 0 ? 0 : ch);
        add(std::move(c));
    }

    // 9. Percussion transients and rhythmic grains are musical confounders.
    for (int k = 0; k < 6; ++k) {
        auto c = make_case(split, "percussion_" + std::to_string(k),
            "percussion_transients", rates[idx(k)], k % 2 == 0 ? 2 : 1,
            durations[idx(k + 1)], level_names[k % 3]);
        Rng rng(seed());
        add_music_bed(c, rng, 0.070 * level_gain[k % 3], false);
        for (int m = 0; m < 8; ++m) {
            add_percussion(c, rng, 0.12 + 0.21 * m + rng.range(-0.015, 0.015),
                m % 3, 0.34 * level_gain[k % 3]);
        }
        scale_if_hot(c, 0.90);
        add(std::move(c));
    }
    for (int k = 0; k < 5; ++k) {
        auto c = make_case(split, "rhythmic_grains_" + std::to_string(k),
            "rhythmic_grains", rates[idx(k)], 2,
            durations[idx(k + 2)], level_names[k % 3]);
        Rng rng(seed());
        add_music_bed(c, rng, 0.080 * level_gain[k % 3], false);
        // Repeating smooth short grains in a rhythmic pattern (not impulses).
        const double period = 0.125 + 0.01 * (k % 3);
        for (double t = 0.14; t < c.duration_s - 0.12; t += period) {
            const double jitter = rng.chance(0.15) ? rng.range(-0.012, 0.012) : 0.0;
            const int ch = rng.index(static_cast<std::size_t>(c.channels));
            add_sine_env(c.channels_pcm[static_cast<std::size_t>(ch)], c.sample_rate,
                1800.0 + 250.0 * (k % 3), 0.085 * level_gain[k % 3],
                t + jitter, 0.012, rng.range(0.0, 6.28), 0.003, 0.004, 0.0);
            if (k % 2 == 0) {
                add_percussion(c, rng, t + 0.5 * period, 2, 0.12 * level_gain[k % 3]);
            }
        }
        scale_if_hot(c, 0.90);
        add(std::move(c));
    }

    // 10. Denoise positives: stationary low-mid broadband noise floor,
    //     alone and under weak musical content.
    for (int k = 0; k < 10; ++k) {
        const int fs = rates[idx(k)];
        const double dur = durations[idx(k + 2)];
        const std::string lvl = level_names[k % 3];
        const double g = level_gain[k % 3];
        const bool with_music = (k % 2 == 1) || k >= 8;
        auto c = make_case(split, "denoise_" + std::to_string(k),
            with_music ? "denoise_plus_weak_music" : "denoise_noise_floor",
            fs, (k % 3 == 0) ? 1 : 2, dur, lvl);
        Rng rng(seed());
        if (with_music) add_music_bed(c, rng, 0.045 * g, false);
        const double namp = 0.0085 * g * (0.8 + 0.13 * (k % 4));
        add_lowmid_noise(c, rng, namp);
        scale_if_hot(c, 0.92);
        c.truth[static_cast<std::size_t>(Detector::Denoise)] = true;
        add(std::move(c));
    }
    // 11. Weak music with reverb tails only: denoise false-positive challenge.
    for (int k = 0; k < 6; ++k) {
        auto c = make_case(split, "weak_music_reverb_" + std::to_string(k),
            "weak_music_reverb", rates[idx(k)], k % 2 == 0 ? 2 : 1,
            durations[idx(k + 1)], level_names[k % 3]);
        Rng rng(seed());
        add_music_bed(c, rng, 0.040 * level_gain[k % 3], true);
        // Tonal echoes / decaying reverberant copies of the tonal bed.
        std::vector<double> copy0 = c.channels_pcm[0];
        for (int ch = 0; ch < c.channels; ++ch) {
            const auto src = ch == 0 ? copy0 : c.channels_pcm[static_cast<std::size_t>(ch)];
            for (const auto& tap : std::array<std::pair<double, double>, 3>{
                     {{0.043, 0.28}, {0.091, 0.17}, {0.163, 0.10}}}) {
                const auto delay = static_cast<std::size_t>(std::llround(tap.first * c.sample_rate));
                auto& dst = c.channels_pcm[static_cast<std::size_t>(ch)];
                for (std::size_t i = 0; i + delay < dst.size(); ++i) {
                    dst[i + delay] += tap.second * src[i];
                }
            }
        }
        scale_if_hot(c, 0.88);
        add(std::move(c));
    }

    // 12. DC offset positives, including asymmetric stereo cases.
    for (int k = 0; k < 10; ++k) {
        const int fs = rates[idx(k)];
        const double dur = durations[idx(k + 2)];
        const std::string lvl = level_names[k % 3];
        const double g = level_gain[k % 3];
        const bool with_music = (k % 2 == 0);
        auto c = make_case(split, "dc_offset_" + std::to_string(k),
            with_music ? "dc_offset_plus_music" : "dc_offset_only",
            fs, (k % 4 == 0) ? 1 : 2, dur, lvl);
        Rng rng(seed());
        if (with_music) add_music_bed(c, rng, 0.075 * g, false);
        const double offset = ((k % 2 == 0) ? 1.0 : -1.0) * 0.010 * g * (0.8 + 0.18 * (k % 4));
        const int only = (c.channels == 2 && k % 5 == 3) ? 1 : -1;
        for (int ch = 0; ch < c.channels; ++ch) {
            if (only >= 0 && ch != only) continue;
            for (double& v : c.channels_pcm[static_cast<std::size_t>(ch)]) v += offset;
        }
        scale_if_hot(c, 0.92);
        c.truth[static_cast<std::size_t>(Detector::DcOffset)] = true;
        add(std::move(c));
    }
    // 13. Low-frequency bass and isolated asymmetric transients: DC confounders.
    for (int k = 0; k < 6; ++k) {
        auto c = make_case(split, "low_freq_bass_" + std::to_string(k),
            "low_freq_bass", rates[idx(k)], k % 2 == 0 ? 2 : 1,
            durations[idx(k + 1)], level_names[k % 3]);
        Rng rng(seed());
        const double f = 23.0 + 3.7 * (k % 5);
        add_sine_env(c.channels_pcm[0], c.sample_rate, f, 0.42 * level_gain[k % 3],
            0.08, c.duration_s - 0.16, rng.range(0.0, 0.08), 0.03, 0.05);
        if (c.channels == 2) {
            add_sine_env(c.channels_pcm[1], c.sample_rate, f * 1.012,
                0.38 * level_gain[k % 3], 0.08, c.duration_s - 0.16,
                rng.range(0.0, 0.08), 0.03, 0.05);
        }
        scale_if_hot(c, 0.88);
        add(std::move(c));
    }
    for (int k = 0; k < 5; ++k) {
        auto c = make_case(split, "asymmetric_transients_" + std::to_string(k),
            "asymmetric_transients", rates[idx(k)], k % 2 == 0 ? 2 : 1,
            durations[idx(k + 2)], level_names[k % 3]);
        Rng rng(seed());
        add_music_bed(c, rng, 0.045 * level_gain[k % 3], true);
        for (int m = 0; m < 2 + (k % 2); ++m) {
            const double start = 0.10 + 0.22 * m;
            add_sine_env(c.channels_pcm[static_cast<std::size_t>(m % c.channels)],
                c.sample_rate, 70.0, 0.55 * level_gain[k % 3], start, 0.045,
                rng.range(0.0, 3.14), 0.006, 0.012);
        }
        scale_if_hot(c, 0.90);
        add(std::move(c));
    }

    // 14. Declip positives: hard clipping, and confounders square/soft/limiter.
    for (int k = 0; k < 10; ++k) {
        const int fs = rates[idx(k)];
        const double dur = durations[idx(k + 2)];
        const std::string lvl = level_names[k % 3];
        const double g = level_gain[k % 3];
        auto c = make_case(split, "hard_clip_" + std::to_string(k),
            "hard_clipping", fs, (k % 3 == 0) ? 1 : 2, dur, lvl);
        Rng rng(seed());
        const double rail = 0.62;
        for (int ch = 0; ch < c.channels; ++ch) {
            const double base = 0.21 * g;
            for (int h = 0; h < 3; ++h) {
                add_sine_env(c.channels_pcm[static_cast<std::size_t>(ch)], fs,
                    137.0 + 83.0 * h + 9.0 * (k % 4), base / (1.0 + h * 0.7),
                    rng.range(0.0, 0.02), dur - 0.04, rng.range(0.0, 6.28),
                    0.01, 0.03);
            }
        }
        // Normalize the source peak so the declared clipping defect is
        // physically present at every level variant, then clamp to the rail.
        normalize_peak(c, 0.45);
        const double gain = 1.9 + 0.35 * (k % 5);
        apply_hard_clip(c, gain, rail);
        c.truth[static_cast<std::size_t>(Detector::Declip)] = true;
        add(std::move(c));
    }
    for (int k = 0; k < 5; ++k) {
        const int fs = rates[idx(k)];
        const std::string lvl = level_names[k % 3];
        const double dur = durations[idx(k + 1)];
        // Natural square wave.
        {
            auto c = make_case(split, "square_wave_" + std::to_string(k),
                "square_wave", fs, k % 2 == 0 ? 2 : 1, dur, lvl);
            Rng rng(seed());
            add_music_bed(c, rng, 0.045 * level_gain[k % 3], true);
            add_square_wave(c, 142.0 + 31.0 * k, 0.33 * level_gain[k % 3], k % 3 == 2 ? 0 : -1);
            scale_if_hot(c, 0.92);
            add(std::move(c));
        }
        // Artistic soft saturation.
        {
            auto c = make_case(split, "soft_saturation_" + std::to_string(k),
                "soft_saturation", fs, 2, dur, lvl);
            Rng rng(seed());
            add_music_bed(c, rng, 0.22 * level_gain[k % 3], false);
            add_sine_env(c.channels_pcm[0], fs, 210.0 + 37.0 * k, 0.45 * level_gain[k % 3],
                0.08, dur - 0.16, 0.4, 0.01, 0.04);
            apply_soft_saturation(c, 1.8 + 0.35 * k, 0.58);
            scale_if_hot(c, 0.92);
            add(std::move(c));
        }
        // Smooth look-ahead style limiting (no exact flat rail).
        {
            auto c = make_case(split, "smooth_limiter_" + std::to_string(k),
                "smooth_limiter", fs, 2, dur, lvl);
            Rng rng(seed());
            add_music_bed(c, rng, 0.26 * level_gain[k % 3], false);
            scale_if_hot(c, 0.70);
            apply_smooth_limiter(c, 0.22);
            add(std::move(c));
        }
    }

    // 15. Concomitant defects (multiple labels on the same signal).
    {
        // hum + sparse clicks
        auto c = make_case(split, "concomitant_hum_clicks", "concomitant_hum_clicks",
            48000, 2, 2.4, "medium");
        Rng rng(seed());
        add_music_bed(c, rng, 0.070, false);
        add_hum(c, 60.0, 0.020);
        add_click(c, 0.47, 0.22, 0);
        add_click(c, 1.18, 0.25, 1);
        add_click(c, 1.93, 0.20, 0);
        scale_if_hot(c, 0.90);
        c.truth[static_cast<std::size_t>(Detector::Dehum)] = true;
        c.truth[static_cast<std::size_t>(Detector::Declick)] = true;
        ensure_events(c, Detector::Declick, {0.47, 1.18, 1.93});
        add(std::move(c));
    }
    {
        // hiss + DC offset
        auto c = make_case(split, "concomitant_hiss_dc", "concomitant_hiss_dc",
            44100, 2, 2.0, "medium");
        Rng rng(seed());
        add_music_bed(c, rng, 0.060, false);
        add_hiss(c, rng, 0.014, -1);
        for (auto& x : c.channels_pcm) for (double& v : x) v -= 0.018;
        scale_if_hot(c, 0.92);
        c.truth[static_cast<std::size_t>(Detector::Dehiss)] = true;
        c.truth[static_cast<std::size_t>(Detector::DcOffset)] = true;
        add(std::move(c));
    }
    {
        // denoise floor + clicks
        auto c = make_case(split, "concomitant_noise_clicks", "concomitant_noise_clicks",
            96000, 2, 2.0, "medium");
        Rng rng(seed());
        add_music_bed(c, rng, 0.060, false);
        add_lowmid_noise(c, rng, 0.011);
        add_click(c, 0.36, 0.23, 0);
        add_click(c, 0.91, 0.20, 1);
        add_click(c, 1.47, 0.26, 0);
        scale_if_hot(c, 0.92);
        c.truth[static_cast<std::size_t>(Detector::Denoise)] = true;
        c.truth[static_cast<std::size_t>(Detector::Declick)] = true;
        ensure_events(c, Detector::Declick, {0.36, 0.91, 1.47});
        add(std::move(c));
    }
    {
        // crackle + DC offset
        auto c = make_case(split, "concomitant_crackle_dc", "concomitant_crackle_dc",
            48000, 2, 2.4, "medium");
        Rng rng(seed());
        add_music_bed(c, rng, 0.050, true);
        auto times = add_crackle_events(c, rng, 26.0, 0.004, 0.012, 1);
        for (auto& x : c.channels_pcm) for (double& v : x) v += 0.015;
        scale_if_hot(c, 0.92);
        c.truth[static_cast<std::size_t>(Detector::Decrackle)] = true;
        c.truth[static_cast<std::size_t>(Detector::DcOffset)] = true;
        ensure_events(c, Detector::Decrackle, times, 1);
        add(std::move(c));
    }
    {
        // hum + hard clipping
        auto c = make_case(split, "concomitant_hum_clip", "concomitant_hum_clip",
            48000, 2, 2.0, "medium");
        Rng rng(seed());
        for (int ch = 0; ch < 2; ++ch) {
            add_sine_env(c.channels_pcm[static_cast<std::size_t>(ch)], 48000, 173.0 + 37.0 * ch,
                0.22, 0.0, 2.0, 0.4 + ch * 1.1, 0.01, 0.03);
        }
        add_hum(c, 50.0, 0.020);
        normalize_peak(c, 0.45);
        apply_hard_clip(c, 2.4, 0.62);
        c.truth[static_cast<std::size_t>(Detector::Dehum)] = true;
        c.truth[static_cast<std::size_t>(Detector::Declip)] = true;
        add(std::move(c));
    }
    {
        // multi-defect: hum + hiss + clicks + DC offset
        auto c = make_case(split, "concomitant_multi", "concomitant_multi",
            48000, 2, 2.4, "medium");
        Rng rng(seed());
        add_music_bed(c, rng, 0.060, false);
        add_hum(c, 60.0, 0.018);
        add_hiss(c, rng, 0.012, -1);
        for (auto& x : c.channels_pcm) for (double& v : x) v += 0.014;
        add_click(c, 0.52, 0.23, 0);
        add_click(c, 1.38, 0.21, 1);
        add_click(c, 2.02, 0.24, 0);
        scale_if_hot(c, 0.92);
        c.truth[static_cast<std::size_t>(Detector::Dehum)] = true;
        c.truth[static_cast<std::size_t>(Detector::Dehiss)] = true;
        c.truth[static_cast<std::size_t>(Detector::Declick)] = true;
        c.truth[static_cast<std::size_t>(Detector::DcOffset)] = true;
        ensure_events(c, Detector::Declick, {0.52, 1.38, 2.02});
        add(std::move(c));
    }

    return cases;
}

inline Case make_edge_case(const std::string& id, int fs, int channels,
    std::vector<std::vector<double>> pcm) {
    Case c;
    c.id = id;
    c.split = "edge";
    c.scenario = "edge";
    c.sample_rate = fs;
    c.channels = channels;
    c.channels_pcm = std::move(pcm);
    c.duration_s = channels > 0 && !c.channels_pcm.empty() && fs > 0
        ? static_cast<double>(c.channels_pcm[0].size()) / static_cast<double>(fs) : 0.0;
    c.level = "edge";
    c.metrics_eligible = false;
    return c;
}

} // namespace autoheal_m03
