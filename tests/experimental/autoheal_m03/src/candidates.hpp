#pragma once

// Experimental candidate detectors for AutoHeal M03.
// These are standalone C++17 candidates; they do not touch productive code
// and are not authorized for productive use. They deliberately separate
// detection from repair: no repair algorithm is implemented here.

#include "common.hpp"


namespace autoheal_m03 {

inline bool domain_ok(const Case& c) {
    if (c.channels < 1 || c.channels > 2) return false;
    if (c.channels_pcm.size() != static_cast<std::size_t>(c.channels)) return false;
    if (c.channels_pcm[0].empty()) return false;
    const auto n = c.channels_pcm[0].size();
    double peak = 0.0;
    for (const auto& ch : c.channels_pcm) {
        if (ch.size() != n) return false;
        for (double v : ch) {
            if (!std::isfinite(v)) return false;
            const double a = std::abs(v);
            if (a > peak) peak = a;
        }
    }
    // Extreme finite binary64 values are outside the intended normalized
    // PCM domain. Refuse gracefully instead of overflowing intermediate math.
    if (peak > 1e100) return false;
    return true;
}

inline std::vector<std::size_t> frame_starts(std::size_t n, std::size_t frame, std::size_t cap) {
    std::vector<std::size_t> starts;
    if (n < frame || frame == 0U) return starts;
    const std::size_t hop = std::max<std::size_t>(1U, frame / 2U);
    const std::size_t total = 1U + (n - frame) / hop;
    if (total <= cap) {
        starts.reserve(total);
        for (std::size_t i = 0; i < total; ++i) starts.push_back(i * hop);
    } else {
        starts.reserve(cap);
        for (std::size_t i = 0; i < cap; ++i) {
            const auto k = static_cast<std::size_t>(std::llround(
                static_cast<double>(i) * static_cast<double>(total - 1U) /
                static_cast<double>(cap - 1U)));
            starts.push_back(k * hop);
        }
    }
    return starts;
}

// ---------------------------------------------------------------------------
// 1. Dehum candidate
// ---------------------------------------------------------------------------
inline ScoreResult candidate_dehum(const Case& c) {
    ScoreResult out;
    if (!domain_ok(c)) { out.valid = false; return out; }
    const auto n = c.channels_pcm[0].size();
    const auto fs = static_cast<double>(c.sample_rate);
    std::size_t nfft = next_power_of_two(
        static_cast<std::size_t>(std::llround(fs * 0.50)));
    if (nfft < 4096U) nfft = 4096U;
    if (nfft > 65536U) nfft = 65536U;
    if (n < nfft || fs <= 0.0) return out;
    const auto starts = frame_starts(n, nfft, 32U);
    if (starts.empty()) return out;
    ExperimentFft fft(nfft);
    std::vector<double> window(nfft);
    double sum_w = 0.0;
    for (std::size_t i = 0; i < nfft; ++i) {
        window[i] = 0.5 - 0.5 * std::cos(2.0 * kPi *
            static_cast<double>(i) / static_cast<double>(nfft));
        sum_w += window[i];
    }
    const auto bin_hz = fs / static_cast<double>(nfft);
    const auto klo = static_cast<std::size_t>(std::ceil(25.0 / bin_hz));
    const auto khi = std::min<std::size_t>(nfft / 2U, static_cast<std::size_t>(std::floor(95.0 / bin_hz)));
    const auto k50 = static_cast<std::size_t>(std::llround(50.0 / bin_hz));
    const auto k60 = static_cast<std::size_t>(std::llround(60.0 / bin_hz));
    if (khi <= klo + 4U || k50 < 2U || k60 + 2U > nfft / 2U) return out;
    std::vector<double> buf(nfft), power(nfft / 2U + 1U);
    std::vector<std::complex<double>> spec(nfft);
    struct FrameInfo { std::size_t start; double p50, p60, ratio50, ratio60, amp50, amp60; };
    struct CandStat {
        std::vector<double> prom, amp;
    };
    CandStat acc50, acc60;
    std::vector<EventSpan> events50, events60;
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        acc50 = {}; acc60 = {};
        events50.clear(); events60.clear();
        for (std::size_t s : starts) {
            for (std::size_t i = 0; i < nfft; ++i) buf[i] = x[s + i] * window[i];
            fft.forward(buf.data(), spec.data());
            for (std::size_t k = 0; k <= nfft / 2U; ++k) power[k] = std::norm(spec[k]);
            std::vector<double> bg;
            bg.reserve(khi - klo + 1U);
            for (std::size_t k = klo; k <= khi; ++k) {
                const bool near_target = (k + 2U >= k50 && k <= k50 + 2U) ||
                                         (k + 2U >= k60 && k <= k60 + 2U);
                if (!near_target) bg.push_back(power[k]);
            }
            if (bg.size() < 4U) continue;
            const double bgmed = std::max(median(bg), 1e-30);
            const auto target = [&](double f0, std::size_t center) {
                // Search a +/-6 Hz neighborhood and accept only a component
                // whose spectral peak is locked close to the mains frequency.
                // Difference/intermodulation products and nearby musical notes
                // (e.g. 53-57 Hz) fail this frequency-locked check.
                const auto span = static_cast<std::size_t>(std::ceil(6.0 / bin_hz));
                const std::size_t lo = std::max<std::size_t>(klo, center > span ? center - span : klo);
                const std::size_t hi = std::min<std::size_t>(khi, center + span);
                std::size_t best = center;
                for (std::size_t k = lo; k <= hi; ++k) {
                    if (k <= nfft / 2U && power[k] > power[best]) best = k;
                }
                double delta = 0.0;
                if (best > 1U && best + 1U <= nfft / 2U) {
                    const double lm = std::log(std::max(power[best - 1U], 1e-300));
                    const double lc = std::log(std::max(power[best], 1e-300));
                    const double lp = std::log(std::max(power[best + 1U], 1e-300));
                    const double denom = lm - 2.0 * lc + lp;
                    if (std::isfinite(denom) && std::abs(denom) > 1e-18) {
                        delta = clampd(0.5 * (lm - lp) / denom, -0.5, 0.5);
                    }
                }
                const double f_peak = (static_cast<double>(best) + delta) * bin_hz;
                const double tolerance_hz = std::max(0.35, 0.35 * bin_hz);
                if (std::abs(f_peak - f0) > tolerance_hz) {
                    return std::pair<double, double>{0.0, 0.0};
                }
                const double p = power[best];
                const double ratio = p / std::max(bgmed, p * 1e-12);
                const double amp = 2.0 * std::sqrt(p) / sum_w;
                return std::pair<double, double>{ratio, amp};
            };
            const auto [r50, a50] = target(50.0, k50);
            const auto [r60, a60] = target(60.0, k60);
            acc50.prom.push_back(r50); acc50.amp.push_back(a50);
            acc60.prom.push_back(r60); acc60.amp.push_back(a60);
            const double t0 = static_cast<double>(s) / fs;
            const double t1 = static_cast<double>(s + nfft) / fs;
            const double f50 = r50 / (r50 + 20.0) * std::min(1.0, a50 / 0.002);
            const double f60 = r60 / (r60 + 20.0) * std::min(1.0, a60 / 0.002);
            if (r50 > 5.0 && a50 > 2e-4)
                events50.push_back(EventSpan{t0, t1, ch, f50});
            if (r60 > 5.0 && a60 > 2e-4)
                events60.push_back(EventSpan{t0, t1, ch, f60});
        }
        const auto evaluate = [&](const CandStat& st, std::vector<EventSpan>& ev) {
            if (st.prom.empty()) return 0.0;
            std::vector<double> active_prom, active_amp;
            for (std::size_t i = 0; i < st.prom.size(); ++i) {
                if (st.prom[i] > 5.0 && st.amp[i] > 2e-4) {
                    active_prom.push_back(st.prom[i]);
                    active_amp.push_back(st.amp[i]);
                }
            }
            if (active_prom.size() < 2U) return 0.0;
            const double persistence = static_cast<double>(active_prom.size()) /
                static_cast<double>(st.prom.size());
            const double med_prom = median(active_prom);
            const double med_amp = median(active_amp);
            const double max_amp = *std::max_element(active_amp.begin(), active_amp.end());
            const double stability = med_amp / std::max(max_amp, 1e-12);
            const double level = clampd(med_amp / 0.002, 0.0, 1.0);
            const double score = (med_prom / (med_prom + 20.0)) * persistence *
                (0.35 + 0.65 * stability) * level;
            for (auto& e : ev) e.strength = (e.strength / (e.strength + 0.25)) *
                (0.2 + 0.8 * stability) * persistence;
            return score;
        };
        const double s50 = evaluate(acc50, events50);
        const double s60 = evaluate(acc60, events60);
        if (s50 > 0.0) out.events.insert(out.events.end(), events50.begin(), events50.end());
        if (s60 > 0.0) out.events.insert(out.events.end(), events60.begin(), events60.end());
        out.score = std::max({out.score, s50, s60});
    }
    return out;
}

// ---------------------------------------------------------------------------
// 2. Dehiss candidate
// ---------------------------------------------------------------------------
inline ScoreResult candidate_dehiss(const Case& c) {
    ScoreResult out;
    if (!domain_ok(c)) { out.valid = false; return out; }
    const auto n = c.channels_pcm[0].size();
    const auto fs = static_cast<double>(c.sample_rate);
    std::size_t nfft = next_power_of_two(static_cast<std::size_t>(std::llround(fs * 0.09)));
    if (nfft < 2048U) nfft = 2048U;
    if (nfft > 16384U) nfft = 16384U;
    if (n < nfft || fs <= 0.0) return out;
    const auto starts = frame_starts(n, nfft, 64U);
    if (starts.empty()) return out;
    ExperimentFft fft(nfft);
    std::vector<double> window(nfft);
    for (std::size_t i = 0; i < nfft; ++i) {
        window[i] = 0.5 - 0.5 * std::cos(2.0 * kPi *
            static_cast<double>(i) / static_cast<double>(nfft));
    }
    const auto khigh = std::max<std::size_t>(1U,
        static_cast<std::size_t>(std::ceil(4000.0 * static_cast<double>(nfft) / fs)));
    if (khigh + 4U >= nfft / 2U) return out;
    std::vector<double> buf(nfft), power(nfft / 2U + 1U);
    std::vector<std::complex<double>> spec(nfft);
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        std::vector<double> high_rms;
        std::vector<double> flat;
        std::vector<EventSpan> events;
        for (std::size_t s : starts) {
            double frame_energy = 0.0;
            for (std::size_t i = 0; i < nfft; ++i) {
                buf[i] = x[s + i] * window[i];
                frame_energy += x[s + i] * x[s + i];
            }
            fft.forward(buf.data(), spec.data());
            double total_p = 0.0, high_p = 0.0;
            for (std::size_t k = 1; k <= nfft / 2U; ++k) {
                const double p = std::norm(spec[k]);
                power[k] = p;
                total_p += p;
                if (k >= khigh) high_p += p;
            }
            const double frame_rms = std::sqrt(frame_energy / static_cast<double>(nfft));
            const double high_fraction = total_p > 0.0 ? clampd(high_p / total_p, 0.0, 1.0) : 0.0;
            const double hr = frame_rms * std::sqrt(high_fraction);
            high_rms.push_back(hr);
            if (high_p <= 0.0) {
                flat.push_back(0.0);
            } else {
                const std::size_t count = nfft / 2U - khigh + 1U;
                const double mean = high_p / static_cast<double>(count);
                const double eps = std::max(1e-30, mean * 1e-12);
                double logs = 0.0;
                for (std::size_t k = khigh; k <= nfft / 2U; ++k) {
                    logs += std::log(std::max(power[k], eps));
                }
                flat.push_back(clampd(std::exp(logs / static_cast<double>(count)) /
                    std::max(mean, 1e-30), 0.0, 1.0));
            }
            const double t0 = static_cast<double>(s) / fs;
            const double t1 = static_cast<double>(s + nfft) / fs;
            events.push_back(EventSpan{t0, t1, ch, hr});
        }
        if (high_rms.size() < 4U) continue;
        const double floor = percentile(high_rms, 0.20);
        const double peak = percentile(high_rms, 0.90);
        if (peak < 1e-7 || floor < 1e-7) continue;
        const double stationarity = clampd(floor / peak, 0.0, 1.0);
        // Flatness on the quietest third of frames (dominated by steady floor).
        std::vector<std::size_t> order(high_rms.size());
        std::iota(order.begin(), order.end(), 0U);
        std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
            return high_rms[a] < high_rms[b];
        });
        const std::size_t subset = std::max<std::size_t>(3U, high_rms.size() / 3U);
        std::vector<double> quiet_flat;
        for (std::size_t i = 0; i < subset; ++i) quiet_flat.push_back(flat[order[i]]);
        const double qf = median(quiet_flat);
        const double level = clampd(floor / 0.003, 0.0, 1.0);
        const double score = clampd(qf, 0.0, 1.0) * stationarity * level;
        if (score > out.score) {
            out.score = score;
            // Retain only frames near the low steady floor as event witnesses.
            out.events.clear();
            for (std::size_t i = 0; i < high_rms.size(); ++i) {
                if (high_rms[i] <= 2.0 * floor + 1e-12) {
                    out.events.push_back(events[i]);
                    out.events.back().strength = qf * stationarity * level;
                }
            }
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// 3/4. Declick and Decrackle candidate helper
// ---------------------------------------------------------------------------
struct CurvaturePeak {
    std::size_t sample{};
    double abs_d2{};
    double ratio{};
    double score{};
};

inline bool near_flat_rail(const std::vector<double>& x, std::size_t i, double peak) {
    if (peak <= 0.0) return false;
    const std::size_t lo = i >= 4U ? i - 4U : 0U;
    const std::size_t hi = std::min(x.size() - 1U, i + 4U);
    for (std::size_t j = lo; j + 2U <= hi; ++j) {
        if (x[j] == x[j + 1U] && x[j] == x[j + 2U] &&
            std::abs(x[j]) >= 0.35 * peak) {
            return true;
        }
    }
    return false;
}

inline std::vector<CurvaturePeak> detect_curvature_peaks(const Case& c, int ch,
    double ratio_gate, double abs_gate, int max_width, std::size_t group_gap,
    bool require_impulse_pattern) {
    const auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
    const auto n = x.size();
    std::vector<CurvaturePeak> out;
    if (n < 5U) return out;
    const auto fs = c.sample_rate;
    const std::size_t block = std::max<std::size_t>(128U,
        next_power_of_two(static_cast<std::size_t>(std::llround(fs * 0.010))));
    const std::size_t nblocks = (n + block - 1U) / block;
    std::vector<double> d2(n, 0.0);
    for (std::size_t i = 1; i + 1U < n; ++i) {
        const double v = x[i - 1U] - 2.0 * x[i] + x[i + 1U];
        d2[i] = std::isfinite(v) ? v : 0.0;
    }
    std::vector<double> mad(nblocks, 0.0);
    std::vector<double> tmp;
    tmp.reserve(block);
    for (std::size_t b = 0; b < nblocks; ++b) {
        const std::size_t begin = b * block;
        const std::size_t end = std::min(n, begin + block);
        tmp.clear();
        for (std::size_t i = begin; i < end; ++i) tmp.push_back(std::abs(d2[i]));
        if (!tmp.empty()) mad[b] = median(tmp);
    }
    const double floor = 1e-6;
    std::vector<double> ratio(n, 0.0);
    for (std::size_t i = 1; i + 1U < n; ++i) {
        const auto b = std::min(nblocks - 1U, i / block);
        ratio[i] = std::abs(d2[i]) / (mad[b] + floor);
    }
    const double channel_peak = max_abs(x);
    std::vector<CurvaturePeak> raw;
    for (std::size_t i = 1; i + 1U < n; ++i) {
        const double ad = std::abs(d2[i]);
        if (ad < abs_gate || ratio[i] < ratio_gate) continue;
        if (ad < std::abs(d2[i - 1U]) || ad < std::abs(d2[i + 1U])) continue;
        // Prefer earliest on exact tie by requiring strict improvement on right.
        if (ad == std::abs(d2[i + 1U]) && ratio[i] == ratio[i + 1U]) continue;
        if (require_impulse_pattern) {
            // A single-sample additive impulse produces d2 side lobes of
            // opposite sign and roughly half amplitude on both neighbours.
            // Smooth musical onsets, noise bursts, step/square edges and
            // sustained high-frequency content do not satisfy this pattern.
            const double c0 = d2[i];
            const double l = d2[i - 1U];
            const double r = d2[i + 1U];
            if (!(l * c0 < 0.0 && r * c0 < 0.0)) continue;
            const double rl = std::abs(l) / std::max(ad, 1e-30);
            const double rr = std::abs(r) / std::max(ad, 1e-30);
            if (rl < 0.18 || rl > 0.82 || rr < 0.18 || rr > 0.82) continue;
        }
        if (near_flat_rail(x, i, channel_peak)) continue;
        // Reject broad/noisy musical attacks or bursts: after an isolated
        // single-sample impulse, only the two immediate d2 side lobes are
        // energetic. A percussion/sibilant noise burst keeps many d2 samples
        // above 20% of the peak over a +/-2 ms context.
        {
            const std::size_t ctx = std::max<std::size_t>(8U,
                static_cast<std::size_t>(std::llround(0.002 * static_cast<double>(fs))));
            const std::size_t lo = i > ctx ? i - ctx : 1U;
            const std::size_t hi = std::min(n - 2U, i + ctx);
            int active = 0;
            for (std::size_t j = lo; j <= hi; ++j) {
                if (j == i) continue;
                if (std::abs(d2[j]) > 0.20 * ad) {
                    ++active;
                    if (active > 4) break;
                }
            }
            if (active > 4) continue;
        }
        int width = 0;
        const std::size_t lo = i >= 2U ? i - 2U : 0U;
        const std::size_t hi = std::min(n - 1U, i + 2U);
        for (std::size_t j = lo; j <= hi; ++j) {
            if (std::abs(d2[j]) > 0.55 * ad) ++width;
        }
        if (width > max_width) continue;
        CurvaturePeak p;
        p.sample = i;
        p.abs_d2 = ad;
        p.ratio = ratio[i];
        p.score = 0.0;
        // Suppress events that are merely the side lobes of a nearby stronger
        // curvature peak (group within group_gap samples).
        if (!raw.empty() && i <= raw.back().sample + group_gap) {
            if (p.abs_d2 * p.ratio > raw.back().abs_d2 * raw.back().ratio) {
                raw.back() = p;
            }
        } else {
            raw.push_back(p);
        }
    }
    out = std::move(raw);
    return out;
}

inline ScoreResult candidate_declick(const Case& c) {
    ScoreResult out;
    if (!domain_ok(c)) { out.valid = false; return out; }
    const auto n = c.channels_pcm[0].size();
    if (n < 16U) return out;
    const double dur = static_cast<double>(n) / static_cast<double>(c.sample_rate);
    for (int ch = 0; ch < c.channels; ++ch) {
        // Group 4 samples: one-sample click curvature occupies n-1..n+1.
        auto peaks = detect_curvature_peaks(c, ch, 8.0, 5e-4, 3, 4U, true);
        for (auto& p : peaks) {
            const double level = clampd(std::log10(1.0 + p.abs_d2 / 5e-4) / 2.8, 0.0, 1.0);
            const double ratio_factor = p.ratio / (p.ratio + 20.0);
            p.score = ratio_factor * (0.25 + 0.75 * level);
        }
        // Keep non-negligible events for density and localization evaluation.
        std::vector<CurvaturePeak> kept;
        for (const auto& p : peaks) if (p.score > 0.08) kept.push_back(p);
        if (kept.empty()) continue;
        const double rate = static_cast<double>(kept.size()) / std::max(dur, 1e-6);
        // Sparse isolated clicks are Declick; dense event trains are directed
        // to the Decrackle candidate instead of being repaired as isolated clicks.
        const double density = clampd((12.0 - rate) / 9.0, 0.0, 1.0);
        double best_strength = 0.0;
        for (const auto& p : kept) best_strength = std::max(best_strength, p.score);
        const double score = best_strength * density;
        if (score > out.score) out.score = score;
        if (score > 0.0) {
            for (const auto& p : kept) {
                const double t = static_cast<double>(p.sample) / static_cast<double>(c.sample_rate);
                out.events.push_back(EventSpan{t, t, ch, p.score * density});
            }
        }
    }
    return out;
}

inline ScoreResult candidate_decrackle(const Case& c) {
    ScoreResult out;
    if (!domain_ok(c)) { out.valid = false; return out; }
    const auto n = c.channels_pcm[0].size();
    if (n < 16U) return out;
    const double dur = static_cast<double>(n) / static_cast<double>(c.sample_rate);
    for (int ch = 0; ch < c.channels; ++ch) {
        auto peaks = detect_curvature_peaks(c, ch, 9.0, 1.5e-4, 4, 3U, true);
        std::vector<CurvaturePeak> kept;
        for (auto& p : peaks) {
            const double level = clampd(std::log10(1.0 + p.abs_d2 / 2e-4) / 2.5, 0.0, 1.0);
            const double ratio_factor = p.ratio / (p.ratio + 20.0);
            p.score = ratio_factor * (0.25 + 0.75 * level);
            if (p.score > 0.07) kept.push_back(p);
        }
        if (kept.size() < 2U) continue;
        const double rate = static_cast<double>(kept.size()) / std::max(dur, 1e-6);
        const double density = clampd((rate - 1.5) / 12.0, 0.0, 1.0);
        if (density <= 0.0) continue;
        // Irregular arrival intervals discriminate crackle from rhythmic
        // percussion / granular textures with a regular pulse.
        double irregularity = 0.0;
        double periodic_fraction = 0.0;
        if (kept.size() >= 3U) {
            std::vector<double> gaps;
            gaps.reserve(kept.size() - 1U);
            for (std::size_t i = 1; i < kept.size(); ++i) {
                const double dt = static_cast<double>(kept[i].sample - kept[i - 1U].sample) /
                    static_cast<double>(c.sample_rate);
                gaps.push_back(dt);
            }
            const double mean_gap = std::accumulate(gaps.begin(), gaps.end(), 0.0) /
                static_cast<double>(gaps.size());
            double var = 0.0;
            for (double g : gaps) var += (g - mean_gap) * (g - mean_gap);
            var /= static_cast<double>(gaps.size());
            const double cv = mean_gap > 1e-9 ? std::sqrt(var) / mean_gap : 0.0;
            irregularity = clampd(cv / 0.8, 0.0, 1.0);
            const double med_gap = median(gaps);
            std::size_t near = 0U;
            for (double g : gaps) {
                if (med_gap > 0.0 && std::abs(g - med_gap) <= 0.20 * med_gap) ++near;
            }
            periodic_fraction = static_cast<double>(near) / static_cast<double>(gaps.size());
        }
        std::vector<double> strengths;
        strengths.reserve(kept.size());
        for (const auto& p : kept) strengths.push_back(p.score);
        const double med_strength = median(strengths);
        const double rhythmic_penalty = 1.0 - clampd((periodic_fraction - 0.25) / 0.35, 0.0, 1.0);
        const double high_rate_penalty = clampd((160.0 - rate) / 70.0, 0.0, 1.0);
        const double score = density * rhythmic_penalty * high_rate_penalty *
            (0.10 + 0.90 * irregularity) *
            clampd(std::log10(1.0 + rate) / 1.8, 0.0, 1.0) * (0.4 + 0.6 * med_strength);
        if (score > out.score) out.score = score;
        if (score > 0.0) {
            for (const auto& p : kept) {
                const double t = static_cast<double>(p.sample) / static_cast<double>(c.sample_rate);
                out.events.push_back(EventSpan{t, t, ch, p.score * score});
            }
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// 5. Denoise candidate
// ---------------------------------------------------------------------------
inline ScoreResult candidate_denoise(const Case& c) {
    ScoreResult out;
    if (!domain_ok(c)) { out.valid = false; return out; }
    const auto n = c.channels_pcm[0].size();
    const auto fs = static_cast<double>(c.sample_rate);
    std::size_t nfft = next_power_of_two(static_cast<std::size_t>(std::llround(fs * 0.085)));
    if (nfft < 2048U) nfft = 2048U;
    if (nfft > 16384U) nfft = 16384U;
    if (n < nfft || fs <= 0.0) return out;
    const auto starts = frame_starts(n, nfft, 64U);
    if (starts.empty()) return out;
    const double dur = static_cast<double>(n) / fs;
    ExperimentFft fft(nfft);
    std::vector<double> window(nfft);
    double sum_w2 = 0.0;
    for (std::size_t i = 0; i < nfft; ++i) {
        window[i] = 0.5 - 0.5 * std::cos(2.0 * kPi *
            static_cast<double>(i) / static_cast<double>(nfft));
        sum_w2 += window[i] * window[i];
    }
    // Low-frequency band (80-800 Hz) captures the broadband low-mid
    // background/noise floor while rejecting high-band hiss (which belongs
    // to Dehiss) and high-frequency cymbal/sibilant transients. The floor is
    // estimated per bin via a low temporal quantile (minimum-statistics
    // style), so continuous music does not hide a stationary noise floor.
    const auto klo = std::max<std::size_t>(1U,
        static_cast<std::size_t>(std::ceil(80.0 * static_cast<double>(nfft) / fs)));
    const auto khi = std::min<std::size_t>(nfft / 2U,
        static_cast<std::size_t>(std::floor(800.0 * static_cast<double>(nfft) / fs)));
    const auto k_low_hi = std::min<std::size_t>(khi,
        static_cast<std::size_t>(std::floor(300.0 * static_cast<double>(nfft) / fs)));
    const auto k_high_lo = std::max<std::size_t>(klo,
        static_cast<std::size_t>(std::ceil(400.0 * static_cast<double>(nfft) / fs)));
    if (khi <= klo + 4U) return out;
    const std::size_t bins = khi - klo + 1U;
    std::vector<double> buf(nfft), power(nfft / 2U + 1U);
    std::vector<std::complex<double>> spec(nfft);
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        const auto frames = starts.size();
        std::vector<std::vector<double>> psd(frames, std::vector<double>(bins, 0.0));
        for (std::size_t fi = 0; fi < frames; ++fi) {
            const std::size_t s = starts[fi];
            for (std::size_t i = 0; i < nfft; ++i) buf[i] = x[s + i] * window[i];
            fft.forward(buf.data(), spec.data());
            for (std::size_t k = 1; k <= nfft / 2U; ++k) power[k] = std::norm(spec[k]);
            for (std::size_t b = 0; b < bins; ++b) psd[fi][b] = power[klo + b];
        }
        const std::size_t segments = std::min<std::size_t>(4U,
            std::max<std::size_t>(1U, frames / 2U));
        std::vector<double> seg_flat(segments, 0.0), seg_rms(segments, 0.0);
        for (std::size_t s = 0; s < segments; ++s) {
            const std::size_t begin = (s * frames) / segments;
            const std::size_t end = ((s + 1U) * frames) / segments;
            if (end <= begin) continue;
            std::vector<double> floor_spec(bins, 0.0);
            for (std::size_t b = 0; b < bins; ++b) {
                std::vector<double> vals;
                vals.reserve(end - begin);
                for (std::size_t fi = begin; fi < end; ++fi) vals.push_back(psd[fi][b]);
                floor_spec[b] = percentile(vals, 0.10);
            }
            const double mean = std::accumulate(floor_spec.begin(), floor_spec.end(), 0.0) /
                static_cast<double>(bins);
            if (mean <= 0.0) continue;
            const double eps = std::max(1e-30, mean * 1e-12);
            double logs = 0.0;
            for (double v : floor_spec) logs += std::log(std::max(v, eps));
            const double flatness = clampd(std::exp(logs / static_cast<double>(bins)) / mean, 0.0, 1.0);
            // Reject rising high-pass/hiss-like floor tilt: broadband noise
            // has meaningful low-subband energy comparable to high subband.
            double low_sum = 0.0, high_sum = 0.0;
            std::size_t low_n = 0U, high_n = 0U;
            for (std::size_t b = 0; b < bins; ++b) {
                const std::size_t k = klo + b;
                if (k <= k_low_hi) { low_sum += floor_spec[b]; ++low_n; }
                if (k >= k_high_lo) { high_sum += floor_spec[b]; ++high_n; }
            }
            const double low_rms = low_n ? std::sqrt(low_sum / static_cast<double>(low_n)) : 0.0;
            const double high_rms = high_n ? std::sqrt(high_sum / static_cast<double>(high_n)) : 0.0;
            const double denom_rms = low_rms + high_rms;
            const double low_fraction = denom_rms > 0.0 ? low_rms / denom_rms : 0.0;
            const double balance = clampd((low_fraction - 0.30) / 0.12, 0.0, 1.0);
            seg_flat[s] = flatness * balance;
            // Convert per-bin 10th-percentile power (exponential periodogram)
            // to an approximate physical band RMS, accounting for the number
            // of positive-frequency bins and the Hann power sum.
            seg_rms[s] = std::sqrt((2.0 * static_cast<double>(bins) /
                static_cast<double>(nfft)) * mean /
                std::max(1e-30, sum_w2 * 0.10536));
        }
        const double med_rms = median(seg_rms);
        const double min_rms = *std::min_element(seg_rms.begin(), seg_rms.end());
        const double max_rms = *std::max_element(seg_rms.begin(), seg_rms.end());
        if (med_rms < 1e-7 || max_rms <= 0.0) continue;
        const double stationarity = clampd(min_rms / max_rms, 0.0, 1.0);
        const double qf = median(seg_flat);
        const double level = clampd(med_rms / 0.0010, 0.0, 1.0);
        const double score = qf * stationarity * level;
        if (score > out.score) {
            out.score = score;
            out.events.clear();
            out.events.push_back(EventSpan{0.0, dur, ch, score});
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// 6. DC offset candidate
// ---------------------------------------------------------------------------
inline double safe_mean_range(const std::vector<double>& x, std::size_t begin,
    std::size_t end, double scale) {
    if (end <= begin || scale <= 0.0) return 0.0;
    double sum = 0.0, comp = 0.0;
    for (std::size_t i = begin; i < end; ++i) {
        const double v = x[i] / scale;
        const double next = sum + v;
        comp += std::abs(sum) >= std::abs(v) ? (sum - next) + v : (v - next) + sum;
        sum = next;
    }
    const double mean = clampd((sum + comp) / static_cast<double>(end - begin), -1.0, 1.0);
    return mean * scale;
}

inline ScoreResult candidate_dc(const Case& c) {
    ScoreResult out;
    if (!domain_ok(c)) { out.valid = false; return out; }
    const auto n = c.channels_pcm[0].size();
    if (n == 0U || c.sample_rate <= 0) return out;
    const double fs = static_cast<double>(c.sample_rate);
    std::size_t block = std::max<std::size_t>(1U,
        static_cast<std::size_t>(std::llround(fs * 0.20)));
    if (block > n) block = n;
    // Ensure at least two blocks for meaningful persistence where possible.
    if (block > n / 2U && n >= 2U) block = std::max<std::size_t>(1U, n / 2U);
    const double dur = static_cast<double>(n) / fs;
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        const double scale = max_abs(x);
        if (scale <= 0.0) continue;
        const double global = safe_mean_range(x, 0U, n, scale);
        const double ag = std::abs(global);
        if (ag < 1e-9) continue;
        const double sign = global >= 0.0 ? 1.0 : -1.0;
        double min_ratio = 1e9;
        std::size_t blocks = 0U;
        for (std::size_t b = 0; b < n; b += block) {
            // Merge a very short tail into the preceding persistence window.
            const std::size_t e = (n - b - std::min(block, n - b) < block / 2U) ? n : std::min(n, b + block);
            const double m = safe_mean_range(x, b, e, scale);
            const double ratio = (m * sign) / ag;
            min_ratio = std::min(min_ratio, ratio);
            ++blocks;
            if (e == n) break;
        }
        if (blocks == 0U) continue;
        const double persistence = clampd(min_ratio, 0.0, 1.0);
        const double score = ag * persistence;
        if (score > out.score) {
            out.score = score;
            out.events.clear();
            out.events.push_back(EventSpan{0.0, dur, ch, score});
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// 7. Declip candidate
// ---------------------------------------------------------------------------
inline ScoreResult candidate_declip(const Case& c) {
    ScoreResult out;
    if (!domain_ok(c)) { out.valid = false; return out; }
    const auto n = c.channels_pcm[0].size();
    if (n < 16U) return out;
    const double dur = static_cast<double>(n) / static_cast<double>(c.sample_rate);
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& x = c.channels_pcm[static_cast<std::size_t>(ch)];
        const double peak = max_abs(x);
        if (peak < 1e-3) continue;
        std::size_t run_count = 0U;
        std::size_t clip_samples = 0U;
        std::vector<EventSpan> events;
        std::size_t i = 0U;
        while (i < n) {
            const double v = x[i];
            std::size_t j = i + 1U;
            while (j < n && x[j] == v) ++j;
            const std::size_t len = j - i;
            if (v != 0.0 && len >= 2U && i > 0U && j < n && std::abs(v) >= 0.78 * peak) {
                const double left = std::abs(x[i - 1U] - v);
                const double right = std::abs(x[j] - v);
                const double jump = std::max(left, right);
                // Abrupt full-swing inversion is a square wave or a step, not
                // a clipped sinusoidal shoulder. Clipped shoulders leave the
                // plateau gradually relative to the rail amplitude.
                if (jump <= 0.35 * std::abs(v)) {
                    ++run_count;
                    clip_samples += len;
                    if (events.size() < 256U) {
                        const double t0 = static_cast<double>(i) / static_cast<double>(c.sample_rate);
                        const double t1 = static_cast<double>(j) / static_cast<double>(c.sample_rate);
                        events.push_back(EventSpan{t0, t1, ch, static_cast<double>(len)});
                    }
                }
            }
            i = j;
        }
        if (run_count < 2U) continue;
        const double plateau_fraction = static_cast<double>(clip_samples) / static_cast<double>(n);
        const double count_factor = clampd(std::log10(1.0 + static_cast<double>(run_count)) / 2.0, 0.0, 1.0);
        const double plateau_factor = clampd(plateau_fraction / 0.02, 0.0, 1.0);
        const double score = count_factor * (0.35 + 0.65 * plateau_factor);
        if (score > out.score) {
            out.score = score;
            out.events = std::move(events);
            if (!out.events.empty()) {
                for (auto& e : out.events) e.strength = score;
            }
        }
    }
    // Keep the duration variable visible to avoid unused warnings in future edits.
    (void)dur;
    return out;
}

inline ScoreResult candidate_detector(Detector d, const Case& c) {
    switch (d) {
    case Detector::Dehum: return candidate_dehum(c);
    case Detector::Dehiss: return candidate_dehiss(c);
    case Detector::Declick: return candidate_declick(c);
    case Detector::Decrackle: return candidate_decrackle(c);
    case Detector::Denoise: return candidate_denoise(c);
    case Detector::DcOffset: return candidate_dc(c);
    case Detector::Declip: return candidate_declip(c);
    default: return ScoreResult{false, 0.0, {}};
    }
}

} // namespace autoheal_m03
