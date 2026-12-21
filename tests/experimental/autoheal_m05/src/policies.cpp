#include "m05.hpp"
#include "../../autoheal_m03/src/candidates.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <sstream>
#include <tuple>
#include <utility>
#include <vector>

namespace autoheal_m05 {
namespace {

using namespace autoheal_m03;

bool finite_vector(const std::vector<double>& x) {
    for (double v : x) if (!std::isfinite(v)) return false;
    return true;
}

bool valid_case_input(const PolicyInput& c) {
    if (c.channels < 1 || c.channels > 2 || c.fs <= 0.0 || c.input.size() != static_cast<std::size_t>(c.channels))
        return false;
    const auto n = c.frames();
    if (n == 0) return false;
    for (const auto& p : c.input) if (p.size() != n || !finite_vector(p)) return false;
    return true;
}

Pcm pcm_from_planes(double fs, const std::vector<std::vector<double>>& planes) {
    Pcm p;
    p.fs = fs;
    p.ch = planes;
    return p;
}

std::vector<double> slice_vec(const std::vector<double>& x, std::size_t begin, std::size_t length) {
    const auto end = std::min(x.size(), begin + length);
    if (begin >= end) return {};
    return std::vector<double>(x.begin() + static_cast<std::ptrdiff_t>(begin),
        x.begin() + static_cast<std::ptrdiff_t>(end));
}

Pcm pcm_from_case(const PolicyInput& c) { return pcm_from_planes(c.fs, c.input); }

double raw_rms(const std::vector<double>& x, std::size_t begin, std::size_t end) {
    if (end <= begin || end > x.size()) return 0.0;
    double ss = 0.0;
    for (std::size_t i = begin; i < end; ++i) ss += x[i] * x[i];
    return std::sqrt(ss / static_cast<double>(end - begin));
}

// ---------------------------------------------------------------------------
// DC Offset detector policy
// ---------------------------------------------------------------------------
Detection analyze_dc(const PolicyInput& c) {
    Detection d;
    if (!valid_case_input(c)) { d.hard_abstain = true; d.reason = "invalid input"; return d; }
    const auto n = c.frames();
    const auto pcm = pcm_from_case(c);
    std::vector<double> global_means(static_cast<std::size_t>(c.channels), 0.0);
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto obs = bridge_observe_dc_mean(pcm, 0, n);
        if (!obs.ok) { d.hard_abstain = true; d.reason = "observe_dc_mean refused"; return d; }
        global_means[static_cast<std::size_t>(ch)] = obs.means[static_cast<std::size_t>(ch)];
    }
    double max_global = 0.0;
    for (double m : global_means) max_global = std::max(max_global, std::abs(m));

    // Localized final-tail change point search. Requires a long-enough suffix,
    // all channels with consistent four-subblock suffix mean, near-zero prefix
    // mean, and a clear contrast vs prefix variation. This is input-only
    // detector evidence; the final offset is measured with real observe_dc_mean.
    bool local_found = false;
    std::size_t local_begin = n;
    std::vector<double> local_offsets(static_cast<std::size_t>(c.channels), 0.0);
    double max_local = 0.0;
    const std::size_t min_tail = std::max<std::size_t>(64U, n / 16U);
    if (n >= 2U * min_tail) {
        // Per-channel prefix sums for O(1) subblock means.
        std::vector<std::vector<double>> pref(static_cast<std::size_t>(c.channels), std::vector<double>(n + 1U, 0.0));
        for (int ch = 0; ch < c.channels; ++ch) {
            const auto& x = c.input[static_cast<std::size_t>(ch)];
            for (std::size_t i = 0; i < n; ++i) pref[static_cast<std::size_t>(ch)][i + 1U] = pref[static_cast<std::size_t>(ch)][i] + x[i];
        }
        auto mean_range = [&](int ch, std::size_t a, std::size_t b) {
            if (b <= a) return 0.0;
            const auto& p = pref[static_cast<std::size_t>(ch)];
            return (p[b] - p[a]) / static_cast<double>(b - a);
        };
        const std::size_t scan_lo = n / 4U;
        const std::size_t scan_hi = n - min_tail;
        const std::size_t step = std::max<std::size_t>(1U, n / 256U);
        auto evaluate_boundary = [&](std::size_t b) -> double {
            if (b < scan_lo || b > scan_hi || b >= n) return 0.0;
            const std::size_t len = n - b;
            if (len < min_tail) return 0.0;
            double min_delta = std::numeric_limits<double>::infinity();
            for (int ch = 0; ch < c.channels; ++ch) {
                const double sm = mean_range(ch, b, n);
                const double pm = mean_range(ch, 0, b);
                if (std::abs(pm) > 0.35 * std::abs(sm)) return 0.0;
                const double delta = std::abs(sm - pm);
                if (std::abs(sm) <= 1e-7 || delta < 0.5 * std::abs(sm)) return 0.0;
                // Four suffix subblocks must agree in sign and be near the suffix mean.
                const std::size_t q = len / 4U;
                if (q == 0) return 0.0;
                for (int k = 0; k < 4; ++k) {
                    const std::size_t a = b + static_cast<std::size_t>(k) * q;
                    const std::size_t e = k == 3 ? n : a + q;
                    const double bm = mean_range(ch, a, e);
                    if (bm * sm <= 0.0 || std::abs(bm) < 0.5 * std::abs(sm) ||
                        std::abs(bm) > 1.5 * std::abs(sm)) return 0.0;
                }
                // Prefix quarter-block variation must be much smaller than contrast.
                std::array<double, 4> pmq{};
                const std::size_t pq = b / 4U;
                if (pq == 0) return 0.0;
                for (int k = 0; k < 4; ++k)
                    pmq[static_cast<std::size_t>(k)] = mean_range(ch, static_cast<std::size_t>(k) * pq,
                        k == 3 ? b : static_cast<std::size_t>(k + 1) * pq);
                double mean_p = 0.0;
                for (double v : pmq) mean_p += v;
                mean_p /= 4.0;
                double var = 0.0;
                for (double v : pmq) var += (v - mean_p) * (v - mean_p);
                const double sigma = std::sqrt(var / 3.0);
                if (delta < 2.0 * sigma + 1e-6) return 0.0;
                min_delta = std::min(min_delta, delta);
            }
            return min_delta;
        };
        double best_delta = 0.0;
        std::size_t best_b = n;
        for (std::size_t b = scan_lo; b <= scan_hi; b += step) {
            const double score = evaluate_boundary(b);
            if (score > best_delta) { best_delta = score; best_b = b; }
        }
        // Refine to sample-level change point near best coarse boundary.
        if (best_b < n) {
            const std::size_t lo = best_b > step ? best_b - step : scan_lo;
            const std::size_t hi = std::min(scan_hi, best_b + step);
            for (std::size_t b = lo; b <= hi; ++b) {
                const double score = evaluate_boundary(b);
                if (score > best_delta) { best_delta = score; best_b = b; }
            }
        }
        if (best_b < n && best_delta > 0.0) {
            // Measure the local offset with the production primitive.
            bool ok = true;
            for (int ch = 0; ch < c.channels; ++ch) {
                const auto obs = bridge_observe_dc_mean(pcm, best_b, n);
                if (!obs.ok) { ok = false; break; }
                const double off = obs.means[static_cast<std::size_t>(ch)];
                if (!std::isfinite(off) || std::abs(off) > 0.25) { ok = false; break; }
                local_offsets[static_cast<std::size_t>(ch)] = off;
                max_local = std::max(max_local, std::abs(off));
            }
            if (ok && max_local >= 0.005) {
                for (double& off : local_offsets)
                    if (std::abs(off) < std::max(1e-12, 0.02 * max_local)) off = 0.0;
                local_found = true;
                local_begin = best_b;
            }
        }
    }
    bool use_local = local_found && max_local > 1.5 * max_global;
    if (!use_local && max_global > 0.0) {
        std::vector<double> offsets(static_cast<std::size_t>(c.channels), 0.0);
        bool ok = true;
        for (int ch = 0; ch < c.channels; ++ch) {
            const double v = global_means[static_cast<std::size_t>(ch)];
            if (std::abs(v) > 0.25) ok = false;
            offsets[static_cast<std::size_t>(ch)] =
                (std::abs(v) >= std::max(1e-12, 0.02 * max_global)) ? v : 0.0;
        }
        if (ok) {
            d.dc_offsets = offsets;
            d.dc_scope_begin = 0;
            d.dc_scope_end = n;
            d.repair_constructible = true;
            d.score = max_global;
            d.reason = "persistent global DC offset";
            d.feature_summary = "mode=global,offset=" + format_num(max_global, 8) +
                ",global=" + format_num(max_global, 8);
            return d;
        }
    }
    if (use_local) {
        d.dc_offsets = local_offsets;
        d.dc_scope_begin = local_begin;
        d.dc_scope_end = n;
        d.repair_constructible = true;
        d.score = max_local;
        d.reason = "persistent localized final-tail DC offset";
        d.feature_summary = "mode=local_tail,offset=" + format_num(max_local, 8) +
            ",global=" + format_num(max_global, 8) + ",scope=[" + std::to_string(local_begin) +
            "," + std::to_string(n) + ")";
        return d;
    }
    d.score = 0.0;
    d.hard_abstain = true;
    d.reason = "no persistent DC offset candidate";
    d.feature_summary = "global_max=" + format_num(max_global, 8) +
        ",local=" + format_num(max_local, 8);
    return d;
}

// ---------------------------------------------------------------------------
// Dehum detector policy (real H1 observations)
// ---------------------------------------------------------------------------
struct H1Features {
    bool ok = false;
    double peak_psd = 0.0;
    double peak_hz = 0.0;
    double bg_psd = 0.0;
    double ratio = 0.0;
    double amp = 0.0;
    double line_rms = 0.0;
    double dominance = 0.0;
    double harmonic_ratio = 0.0;
    double band = 0.0; // 50 or 60
};

std::vector<double> dehum_requested_frequencies() {
    return {
        25.0, 30.0, 35.0, 40.0, 44.0, 55.0, 65.0, 70.0, 80.0, 85.0, 90.0, 110.0, 130.0, 160.0, 200.0,
        48.0, 48.5, 49.0, 49.5, 50.0, 50.5, 51.0, 51.5, 52.0,
        58.0, 58.5, 59.0, 59.5, 60.0, 60.5, 61.0, 61.5, 62.0,
        98.0, 100.0, 102.0, 118.0, 120.0, 122.0, 147.0, 150.0, 180.0
    };
}

double psd_to_amp(double psd, double fs, double support) {
    if (!(psd > 0.0) || !(fs > 0.0) || !(support > 0.0)) return 0.0;
    return std::sqrt(3.0 * fs * psd / support);
}

H1Features analyze_h1_window(const std::vector<double>& channel, std::size_t begin,
    std::size_t support, double fs, std::size_t fft_size, const std::vector<double>& requested,
    const std::vector<double>& bg_freqs, double global_rms) {
    H1Features out;
    const auto obs = bridge_observe_h1(channel, begin, fs, fft_size, requested);
    if (!obs.ok) return out;
    std::map<long long, H1Bin> unique;
    std::map<long long, double> by_requested;
    for (const auto& b : obs.bins) {
        const long long key = std::llround(b.measured_hz * 1e6);
        auto it = unique.find(key);
        if (it == unique.end() || b.psd > it->second.psd) unique[key] = b;
    }
    auto requested_map = [&](double f) {
        double best = 0.0;
        for (const auto& b : obs.bins) {
            if (std::abs(b.requested_hz - f) < 1e-9 && b.psd > best) best = b.psd;
        }
        return best;
    };
    // Pick the strongest near mains (48-52 or 58-62) and estimate fine frequency.
    std::vector<std::pair<double, H1Bin>> main_bins;
    for (const auto& kv : unique) {
        const auto& b = kv.second;
        if ((b.measured_hz >= 47.0 && b.measured_hz <= 53.0) ||
            (b.measured_hz >= 57.0 && b.measured_hz <= 63.0))
            main_bins.emplace_back(b.measured_hz, b);
    }
    if (main_bins.empty()) return out;
    std::sort(main_bins.begin(), main_bins.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });
    std::size_t best_i = 0;
    for (std::size_t i = 1; i < main_bins.size(); ++i)
        if (main_bins[i].second.psd > main_bins[best_i].second.psd) best_i = i;
    const auto& best_bin = main_bins[best_i].second;
    double peak_hz = best_bin.measured_hz;
    // Parabolic interpolation on log PSD over unique measured bins.
    if (best_i > 0 && best_i + 1U < main_bins.size()) {
        const double spacing = obs.spacing_hz;
        const double lm = std::log(std::max(main_bins[best_i - 1U].second.psd, 1e-300));
        const double lc = std::log(std::max(main_bins[best_i].second.psd, 1e-300));
        const double lp = std::log(std::max(main_bins[best_i + 1U].second.psd, 1e-300));
        const double denom = lm - 2.0 * lc + lp;
        if (std::isfinite(denom) && std::abs(denom) > 1e-18) {
            const double delta = clampd(0.5 * (lm - lp) / denom, -0.5, 0.5);
            peak_hz = (static_cast<double>(std::llround(best_bin.measured_hz / spacing)) + delta) * spacing;
        }
    }
    out.peak_hz = peak_hz;
    out.peak_psd = best_bin.psd;
    out.band = (peak_hz >= 55.0) ? 60.0 : 50.0;
    std::vector<double> bg;
    for (double f : bg_freqs) {
        const double p = requested_map(f);
        if (p > 0.0) bg.push_back(p);
    }
    if (bg.size() < 3U) {
        // Fallback background from main-range neighbors outside +/-3 Hz of peak.
        for (const auto& mb : main_bins)
            if (std::abs(mb.first - peak_hz) > 3.0) bg.push_back(mb.second.psd);
    }
    out.bg_psd = bg.empty() ? 1e-30 : std::max(median(bg), 1e-30);
    out.ratio = out.peak_psd / out.bg_psd;
    out.amp = psd_to_amp(out.peak_psd, fs, static_cast<double>(support));
    // Harmonics near 2f and 3f from measured bins.
    double h2 = 0.0, h3 = 0.0;
    for (const auto& kv : unique) {
        const auto& b = kv.second;
        if (std::abs(b.measured_hz - 2.0 * peak_hz) <= 3.5) h2 = std::max(h2, b.psd);
        if (std::abs(b.measured_hz - 3.0 * peak_hz) <= 4.5) h3 = std::max(h3, b.psd);
    }
    const double h2a = psd_to_amp(h2, fs, static_cast<double>(support));
    const double h3a = psd_to_amp(h3, fs, static_cast<double>(support));
    out.line_rms = std::sqrt(0.5 * (out.amp * out.amp + h2a * h2a + h3a * h3a));
    out.harmonic_ratio = std::max(h2, h3) / std::max(out.peak_psd, 1e-30);
    out.dominance = clampd(out.line_rms / std::max(global_rms, 1e-12), 0.0, 1.0);
    out.ok = true;
    return out;
}

Detection analyze_dehum(const PolicyInput& c) {
    Detection d;
    if (!valid_case_input(c)) { d.hard_abstain = true; d.reason = "invalid input"; return d; }
    const auto n = c.frames();
    if (n < 1024U) { d.hard_abstain = true; d.reason = "input too short for H1 observation"; return d; }
    const std::size_t support = std::max<std::size_t>(256U, n / 3U);
    const std::size_t fft_size = c.fs >= 176400.0 ? 131072U :
        (next_power_of_two(std::max<std::size_t>(support, 65536U)) > 131072U ? 131072U :
            std::max<std::size_t>(next_power_of_two(support), 65536U));
    const std::vector<double> requested = dehum_requested_frequencies();
    const std::vector<double> bg_freqs{25.0, 30.0, 35.0, 40.0, 44.0, 55.0, 65.0, 70.0, 80.0,
        85.0, 90.0, 110.0, 130.0, 160.0, 200.0};
    const std::size_t starts[3] = {0U, (n - support) / 2U, n - support};
    std::vector<double> channel_score(static_cast<std::size_t>(c.channels), 0.0);
    std::vector<double> channel_peak_hz(static_cast<std::size_t>(c.channels), 0.0);
    std::vector<double> channel_amp(static_cast<std::size_t>(c.channels), 0.0);
    std::vector<double> channel_max_amp(static_cast<std::size_t>(c.channels), 0.0);
    std::vector<double> channel_dom(static_cast<std::size_t>(c.channels), 0.0);
    std::vector<double> channel_active(static_cast<std::size_t>(c.channels), 0.0);
    std::vector<double> channel_spread(static_cast<std::size_t>(c.channels), 0.0);
    std::string summary;
    for (int ch = 0; ch < c.channels; ++ch) {
        const double global_rms = raw_rms(c.input[static_cast<std::size_t>(ch)], 0, n);
        std::vector<double> cw, cr, ca, cd, chz;
        for (std::size_t w = 0; w < 3U; ++w) {
            const auto segment = slice_vec(c.input[static_cast<std::size_t>(ch)], starts[w], support);
            const auto f = analyze_h1_window(segment, starts[w], support, c.fs, fft_size,
                requested, bg_freqs, global_rms);
            if (!f.ok) { d.hard_abstain = true; d.reason = "H1 observation refused"; return d; }
            cw.push_back(std::abs(f.amp) > 3e-4 && f.ratio > 2.5 ? 1.0 : 0.0);
            cr.push_back(f.ratio);
            ca.push_back(f.amp);
            cd.push_back(f.dominance);
            chz.push_back(f.peak_hz);
        }
        const double active = std::accumulate(cw.begin(), cw.end(), 0.0) / 3.0;
        if (active <= 0.0) continue;
        const double med_ratio = median(cr);
        const double med_amp = median(ca);
        const double max_amp = *std::max_element(ca.begin(), ca.end());
        const double med_dom = median(cd);
        const double spread = *std::max_element(chz.begin(), chz.end()) -
            *std::min_element(chz.begin(), chz.end());
        const double ratio_factor = clampd(std::log10(1.0 + med_ratio) / 2.0, 0.0, 1.0);
        const double level_factor = clampd(std::log10(1.0 + med_amp / 2.0e-4) / 2.0, 0.0, 1.0);
        const double score = ratio_factor * level_factor * active;
        channel_score[static_cast<std::size_t>(ch)] = score;
        channel_peak_hz[static_cast<std::size_t>(ch)] = median(chz);
        channel_amp[static_cast<std::size_t>(ch)] = med_amp;
        channel_max_amp[static_cast<std::size_t>(ch)] = max_amp;
        channel_dom[static_cast<std::size_t>(ch)] = med_dom;
        channel_active[static_cast<std::size_t>(ch)] = active;
        channel_spread[static_cast<std::size_t>(ch)] = spread;
        summary += "ch" + std::to_string(ch) + "={ratio=" + format_num(med_ratio, 5) +
            ",amp=" + format_num(med_amp, 6) + ",maxamp=" + format_num(max_amp, 6) +
            ",dom=" + format_num(med_dom, 4) + ",active=" + format_num(active, 3) +
            ",spread=" + format_num(spread, 4) + "};";
    }
    double best_score = 0.0;
    int best_ch = -1;
    for (int ch = 0; ch < c.channels; ++ch) {
        if (channel_score[static_cast<std::size_t>(ch)] > best_score) {
            best_score = channel_score[static_cast<std::size_t>(ch)];
            best_ch = ch;
        }
    }
    d.feature_summary = summary;
    if (best_ch < 0 || best_score <= 0.0) {
        d.hard_abstain = true;
        d.score = 0.0;
        d.reason = "no persistent narrowband mains line detected";
        return d;
    }
    d.score = best_score;
    const double peak_hz = channel_peak_hz[static_cast<std::size_t>(best_ch)];
    // Determine notch frequencies: fundamental plus prominent observed harmonics.
    std::vector<double> freqs{peak_hz};
    const double upper = std::min(20000.0, 0.45 * c.fs);
    const double ref_amp = channel_max_amp[static_cast<std::size_t>(best_ch)];
    const double bg = 1e-30;
    const auto seg_mid = slice_vec(c.input[static_cast<std::size_t>(best_ch)], starts[1], support);
    const auto obs = bridge_observe_h1(seg_mid, starts[1], c.fs, fft_size, requested);
    if (obs.ok) {
        std::map<long long, H1Bin> unique;
        for (const auto& b : obs.bins) {
            const long long key = std::llround(b.measured_hz * 1e6);
            auto it = unique.find(key);
            if (it == unique.end() || b.psd > it->second.psd) unique[key] = b;
        }
        std::vector<double> vals;
        for (const auto& kv : unique) {
            const auto& b = kv.second;
            if (b.measured_hz >= 24.0 && b.measured_hz <= 210.0 &&
                std::abs(b.measured_hz - 50.0) > 5.0 && std::abs(b.measured_hz - 60.0) > 5.0 &&
                std::abs(b.measured_hz - 100.0) > 5.0 && std::abs(b.measured_hz - 120.0) > 5.0 &&
                std::abs(b.measured_hz - 150.0) > 6.0 && std::abs(b.measured_hz - 180.0) > 6.0)
                vals.push_back(b.psd);
        }
        const double bgm = vals.empty() ? 1e-30 : std::max(median(vals), 1e-30);
        for (int k = 2; k <= 2; ++k) {
            const double centre = k * peak_hz;
            if (centre <= 20.0 || centre >= upper) continue;
            double best_psd = 0.0, best_hz = centre;
            for (const auto& kv : unique) {
                const auto& b = kv.second;
                if (std::abs(b.measured_hz - centre) <= 4.0 && b.psd > best_psd) {
                    best_psd = b.psd; best_hz = b.measured_hz;
                }
            }
            (void)best_hz;
            if (best_psd > 8.0 * bgm) {
                const double hamp = psd_to_amp(best_psd, c.fs, static_cast<double>(support));
                if (hamp > std::max(2e-4, 0.15 * ref_amp)) freqs.push_back(centre);
            }
        }
    }
    std::sort(freqs.begin(), freqs.end());
    freqs.erase(std::unique(freqs.begin(), freqs.end()), freqs.end());
    if (freqs.size() > 12U) freqs.resize(12U);
    // Quarter-window localization with real H1 at the detected line frequency.
    std::size_t reg_begin = 0, reg_end = n;
    std::int64_t lr = 0, rr = 0;
    bool localized = false;
    double quarter_max_amp = 0.0;
    int localized_routing = -1;
    if (n >= 1024U) {
        std::vector<std::array<double, 4>> qamp_channels(static_cast<std::size_t>(c.channels));
        std::vector<double> qmax_channels(static_cast<std::size_t>(c.channels), 0.0);
        bool quarter_ok = true;
        for (int ch = 0; ch < c.channels && quarter_ok; ++ch) {
            for (int q = 0; q < 4; ++q) {
                const std::size_t b = (static_cast<std::size_t>(q) * n) / 4U;
                const std::size_t e = (static_cast<std::size_t>(q + 1) * n) / 4U;
                if (e <= b + 64U) { quarter_ok = false; break; }
                const std::size_t qs = e - b;
                const std::size_t qfft = next_power_of_two(qs);
                std::vector<double> qreq{peak_hz};
                const auto qseg = slice_vec(c.input[static_cast<std::size_t>(ch)], b, qs);
                const auto qobs = bridge_observe_h1(qseg, b, c.fs, qfft, qreq);
                if (!qobs.ok || qobs.bins.empty()) { quarter_ok = false; break; }
                const double a = psd_to_amp(qobs.bins.front().psd, c.fs, static_cast<double>(qs));
                qamp_channels[static_cast<std::size_t>(ch)][static_cast<std::size_t>(q)] = a;
                qmax_channels[static_cast<std::size_t>(ch)] =
                    std::max(qmax_channels[static_cast<std::size_t>(ch)], a);
            }
        }
        if (quarter_ok) {
            const auto& qamp = qamp_channels[static_cast<std::size_t>(best_ch)];
            quarter_max_amp = qmax_channels[static_cast<std::size_t>(best_ch)];
            const double maxq = quarter_max_amp;
            if (maxq > std::max(2e-4, 0.25 * channel_amp[static_cast<std::size_t>(best_ch)])) {
                int first = 4, last = -1;
                for (int q = 0; q < 4; ++q)
                    if (qamp[static_cast<std::size_t>(q)] > 0.25 * maxq) {
                        first = std::min(first, q); last = std::max(last, q);
                    }
                if (first <= last && !(first == 0 && last == 3)) {
                    reg_begin = (static_cast<std::size_t>(first) * n) / 4U;
                    reg_end = (static_cast<std::size_t>(last + 1) * n) / 4U;
                    const std::size_t len = reg_end - reg_begin;
                    const std::int64_t ramp = static_cast<std::int64_t>(std::min<std::size_t>(256U,
                        std::max<std::size_t>(2U, len / 8U)));
                    if (reg_begin > 0) lr = ramp;
                    if (reg_end < n) rr = ramp;
                    if (static_cast<std::size_t>(lr + rr) > len) { lr = 0; rr = 0; }
                    localized = true;
                    if (c.channels == 2) {
                        const double global_qmax = std::max(qmax_channels[0], qmax_channels[1]);
                        const bool active0 = qmax_channels[0] > std::max(2e-4, 0.20 * global_qmax);
                        const bool active1 = qmax_channels[1] > std::max(2e-4, 0.20 * global_qmax);
                        if (active0 && active1) localized_routing = 0;
                        else if (active0) localized_routing = 1;
                        else if (active1) localized_routing = 2;
                        else localized_routing = 0;
                    } else localized_routing = 0;
                    d.reason = "localized mains hum region detected by quarter H1";
                }
            }
        }
    }
    if (localized) {
        // Conservative localized repair: fundamental notch only avoids extra
        // harmonic-filter phase distortion on nearby musical content.
        freqs = {peak_hz};
    }
    // Pure-line ambiguity / weak / drifting / non-persistent caps (abstention).
    double effective_ref_amp = localized ? quarter_max_amp : channel_amp[static_cast<std::size_t>(best_ch)];
    if (localized && quarter_max_amp > 0.0) {
        const double level = clampd(std::log10(1.0 + quarter_max_amp / 2.0e-4) / 2.0, 0.0, 1.0);
        const double ratio_factor = clampd(std::log10(1.0 + std::max(1.0, channel_score[static_cast<std::size_t>(best_ch)])) / 2.0, 0.0, 1.0);
        (void)ratio_factor;
        d.score = std::max(d.score, clampd(level * 0.55, 0.0, 1.0));
    }
    if (channel_dom[static_cast<std::size_t>(best_ch)] > 0.65) {
        d.review_only_cap = true;
        d.reason = "dominant single line near mains: intrinsically ambiguous, review only";
    } else if (effective_ref_amp > 0.0 && effective_ref_amp < 0.005) {
        d.review_only_cap = true;
        d.reason = "weak mains line: abstention/review preferred over aggressive notch (M02 worsening)";
    } else if (!localized && channel_spread[static_cast<std::size_t>(best_ch)] > 1.5) {
        d.review_only_cap = true;
        d.reason = "strongly drifting mains line: fixed notch not justified, review only";
    } else if (!localized && freqs.size() <= 1U &&
               std::abs(peak_hz - 50.0) > 0.25 && std::abs(peak_hz - 60.0) > 0.25) {
        d.review_only_cap = true;
        d.reason = "off-nominal isolated line with no harmonic evidence: review only";
    } else if (!localized && channel_active[static_cast<std::size_t>(best_ch)] < 0.999) {
        d.review_only_cap = true;
        d.reason = "line not persistent across all three windows; review only";
    }
    int routing = 0;
    if (c.channels == 2) {
        const double s0 = channel_score[0], s1 = channel_score[1];
        const double mx = std::max(s0, s1);
        if (mx > 0.0) {
            if (s0 > 0.25 * mx && s1 < 0.25 * mx) routing = 1;
            else if (s1 > 0.25 * mx && s0 < 0.25 * mx) routing = 2;
            else routing = 0;
        }
    }
    if (localized && localized_routing >= 0) routing = localized_routing;
    d.dehum_routing = routing;
    d.dehum_freqs = freqs;
    d.dehum_q = 30.0;
    d.dehum_region_begin = reg_begin;
    d.dehum_region_end = reg_end;
    d.dehum_left_ramp = lr;
    d.dehum_right_ramp = rr;
    d.repair_constructible = !freqs.empty() && reg_begin < reg_end;
    if (d.reason.empty()) d.reason = "persistent mains line detected";
    d.feature_summary = summary + (localized ? "localized_qamp=" + format_num(quarter_max_amp, 6) : "");
    (void)bg;
    return d;
}

// ---------------------------------------------------------------------------
// Declip detector policy
// ---------------------------------------------------------------------------
struct EqualRunFull { std::size_t begin = 0, length = 0; double value = 0.0; };

std::vector<EqualRunFull> full_equal_runs(const std::vector<double>& x) {
    std::vector<EqualRunFull> out;
    std::size_t i = 0;
    while (i < x.size()) {
        const double v = x[i];
        std::size_t j = i + 1U;
        while (j < x.size() && x[j] == v) ++j;
        out.push_back({i, j - i, v});
        i = j;
    }
    return out;
}

Detection analyze_declip(const PolicyInput& c) {
    Detection d;
    if (!valid_case_input(c)) { d.hard_abstain = true; d.reason = "invalid input"; return d; }
    const auto n = c.frames();
    struct RegionBuild {
        DeclipRegionSpec spec;
        double rail = 0.0;
        std::vector<double> lo, hi, radii;
    };
    std::vector<RegionBuild> builders;
    double max_score = 0.0;
    std::string summary;
    const std::size_t max_regions = 128U;
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& x = c.input[static_cast<std::size_t>(ch)];
        double peak = 0.0;
        for (double v : x) peak = std::max(peak, std::abs(v));
        if (!(peak > 0.0)) continue;
        const auto runs = full_equal_runs(x);
        std::map<long long, std::size_t> distinct_multi;
        std::size_t total_multi = 0;
        for (const auto& r : runs) {
            if (r.length >= 2U && r.value != 0.0) {
                ++distinct_multi[std::llround(r.value * 1e6)];
                ++total_multi;
            }
        }
        // Quantization staircase rejection: genuine hard clipping concentrates
        // equal runs at one/two rail values; a quantized sine spreads equal runs
        // across three or more distinct values even near its peak.
        bool quantized_reject = false;
        std::size_t near_peak_values = 0;
        for (const auto& kv : distinct_multi) {
            const double v = static_cast<double>(kv.first) / 1e6;
            if (std::abs(v) >= 0.5 * peak) ++near_peak_values;
        }
        if (near_peak_values >= 3U) quantized_reject = true;
        (void)total_multi;
        if (quantized_reject) {
            summary += "ch" + std::to_string(ch) + "=quantization_staircase_rejected;";
            continue;
        }
        std::vector<RegionBuild> local;
        for (const auto& r : runs) {
            if (r.length < 2U || r.value == 0.0) continue;
            if (std::abs(r.value) < 0.78 * peak) continue;
            if (std::abs(std::abs(r.value) - peak) > 1e-9 * std::max(1.0, peak)) continue;
            if (r.length > n / 2U) continue; // constant/DC-like plateau rejected
            const std::size_t i = r.begin, j = r.begin + r.length;
            if (i == 0 || j >= n) continue; // production context needs both shoulders
            const double v = r.value;
            const double left_jump = std::abs(x[i - 1U] - v);
            const double right_jump = std::abs(x[j] - v);
            const double jump = std::max(left_jump, right_jump);
            // Abrupt full-swing step/square wave rejection.
            if (jump > 0.35 * std::abs(v)) continue;
            // Shoulder must be near rail/gradual; tiny quantization plateaus also
            // rejected by the dominant-rail check above.
            RegionBuild rb;
            rb.spec.channel = static_cast<std::size_t>(ch);
            rb.spec.begin = static_cast<std::int64_t>(i);
            rb.spec.end = static_cast<std::int64_t>(j);
            rb.spec.polarity = v > 0.0 ? 0 : 1;
            rb.rail = std::abs(v);
            const double base = std::abs(v);
            const double excess = std::max(1e-4, 0.002 * base);
            for (std::size_t k = 0; k < r.length; ++k) {
                const double lo = base + excess;
                rb.lo.push_back(lo);
                rb.hi.push_back(std::max(base * 2.0, lo + 0.05));
                rb.radii.push_back(0.0);
            }
            local.push_back(std::move(rb));
        }
        if (local.size() > max_regions) local.resize(max_regions);
        if (!local.empty()) {
            const double clip_fraction = static_cast<double>(local.size() * 4U) /
                static_cast<double>(std::max<std::size_t>(1U, n));
            const double count_factor = clampd(std::log10(1.0 + static_cast<double>(local.size())) / 2.0, 0.0, 1.0);
            const double plateau_factor = clampd(clip_fraction / 0.02, 0.0, 1.0);
            const double score = count_factor * (0.35 + 0.65 * plateau_factor);
            max_score = std::max(max_score, score);
            summary += "ch" + std::to_string(ch) + "=regions=" + std::to_string(local.size()) + ";";
            builders.insert(builders.end(), local.begin(), local.end());
        } else {
            summary += "ch" + std::to_string(ch) + "=no_plateaus;";
        }
    }
    d.feature_summary = summary;
    if (builders.empty()) {
        d.score = 0.0;
        d.hard_abstain = true;
        d.reason = "no clipping plateau candidate";
        return d;
    }
    // Canonical geometry order: channel, begin; disjoint runs already.
    std::sort(builders.begin(), builders.end(), [](const RegionBuild& a, const RegionBuild& b) {
        return a.spec.channel != b.spec.channel ? a.spec.channel < b.spec.channel : a.spec.begin < b.spec.begin;
    });
    for (auto& b : builders) {
        // Drop any overlapping regions after clipping to cap (defensive).
        if (!d.declip_regions.empty()) {
            const auto& prev = d.declip_regions.back();
            if (prev.channel == b.spec.channel && prev.end > b.spec.begin) continue;
        }
        d.declip_regions.push_back(b.spec);
        d.declip_latent_lo.push_back(std::move(b.lo));
        d.declip_latent_hi.push_back(std::move(b.hi));
        d.declip_radii.push_back(std::move(b.radii));
        d.declip_rail.push_back(b.rail);
    }
    d.score = max_score;
    d.declip_context_cap = std::max<std::size_t>(64U,
        static_cast<std::size_t>(std::llround(c.fs * 0.015)));
    d.declip_support_ratio = std::max<std::size_t>(2U,
        static_cast<std::size_t>(std::llround(c.fs * 0.0025)));
    d.declip_ridge = 1.0e-6;
    d.declip_hermite_peak = 2.0;
    d.declip_hermite_energy = 4.0;
    d.declip_fallback_peak = 2.0;
    d.declip_fallback_energy = 4.0;
    d.repair_constructible = !d.declip_regions.empty();
    d.reason = "hard-clip plateau candidates detected from input geometry";
    if (max_score <= 0.0) d.review_only_cap = true;
    return d;
}

// ---------------------------------------------------------------------------
// Impulse detector policy (M03 event detector + local-domain contract parameters)
// ---------------------------------------------------------------------------
Detection analyze_impulse(const PolicyInput& c) {
    Detection d;
    if (!valid_case_input(c)) { d.hard_abstain = true; d.reason = "invalid input"; return d; }
    const auto n = c.frames();
    if (n < 64U) { d.hard_abstain = true; d.reason = "input too short for impulse detection"; return d; }
    const bool decrackle = c.family == "Decrackle";
    const int max_record = 8;
    const int max_component = 32;
    const int order = 4;
    struct RawEv { std::size_t ch; std::int64_t begin, end; double strength; double ratio; };
    std::vector<RawEv> raw;
    std::string summary;
    double max_event_strength = 0.0;
    bool broad_transients = false;
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& x = c.input[static_cast<std::size_t>(ch)];
        double peak = 0.0;
        for (double v : x) peak = std::max(peak, std::abs(v));
        if (!(peak > 0.0)) continue;
        std::vector<double> d2(n, 0.0);
        for (std::size_t i = 1; i + 1U < n; ++i) d2[i] = (x[i - 1U] - 2.0 * x[i] + x[i + 1U]);
        std::vector<double> absd2(n, 0.0);
        for (std::size_t i = 0; i < n; ++i) absd2[i] = std::abs(d2[i]);
        std::vector<double> sample(absd2.begin() + 1,
            absd2.begin() + static_cast<std::ptrdiff_t>(n - 1U));
        const double median_abs = sample.empty() ? 0.0 : median(sample);
        const double cap = std::max(std::pow(std::max(4.0 * median_abs, 1.0e-5), 2), 1.0e-10);
        std::vector<double> sqprefix(n + 1U, 0.0);
        for (std::size_t i = 0; i < n; ++i)
            sqprefix[i + 1U] = sqprefix[i] + std::min(d2[i] * d2[i], cap);
        const std::size_t W = 64U;
        const double abs_floor = std::max(2.0e-4, 2.0e-4 * peak);
        std::vector<std::uint8_t> outlier(n, 0U);
        for (std::size_t i = 4U; i + 4U < n; ++i) {
            const std::size_t lo = i > W ? i - W : 1U;
            const std::size_t hi = std::min(n - 2U, i + W);
            const std::size_t exlo = i > 4U ? i - 4U : lo;
            const std::size_t exhi = std::min(n - 1U, i + 5U);
            const double total = sqprefix[hi + 1U] - sqprefix[lo];
            const double excl = sqprefix[exhi] - sqprefix[exlo];
            const double local_ss = std::max(0.0, total - excl);
            const std::size_t count = std::max<std::size_t>(1U, (hi - lo) - (exhi - exlo));
            const double local_rms = std::sqrt(local_ss / static_cast<double>(count));
            const double ad = absd2[i];
            const double ratio = ad / std::max(local_rms, 1.0e-12);
            if (ratio >= 10.0 && ad >= abs_floor) outlier[i] = 1U;
        }
        // Collect contiguous outlier components and map d2 support back to
        // native sample interval [first+1, last].
        std::vector<std::tuple<double, double>> clusters;
        for (std::size_t i = 1U; i + 1U < n;) {
            if (!outlier[i]) { ++i; continue; }
            const std::size_t first = i;
            std::size_t last = i;
            while (last + 1U < n && outlier[last + 1U]) ++last;
            // Ensure contiguous support within small gap; compute ratio/strength.
            const std::int64_t begin = static_cast<std::int64_t>(first) + 1;
            const std::int64_t end = static_cast<std::int64_t>(last);
            const std::size_t len = static_cast<std::size_t>(std::max<std::int64_t>(0, end - begin));
            if (len == 0U || len > static_cast<std::size_t>(max_record) ||
                begin < 8 || end > static_cast<std::int64_t>(n) - 8) {
                if (len > static_cast<std::size_t>(max_record)) broad_transients = true;
                summary += "ch" + std::to_string(ch) + "_skip_cluster_len" + std::to_string(len) + ";";
                i = last + 1U;
                continue;
            }
            double max_ad = 0.0, max_ratio = 0.0;
            for (std::size_t k = first; k <= last; ++k) {
                const double ad = std::abs(d2[k]);
                if (ad > max_ad) max_ad = ad;
            }
            for (std::size_t k = first; k <= last; ++k) {
                const std::size_t l2 = k > W ? k - W : 1U;
                const std::size_t h2 = std::min(n - 2U, k + W);
                const std::size_t el2 = k > 4U ? k - 4U : l2;
                const std::size_t eh2 = std::min(n - 1U, k + 5U);
                const double tot = sqprefix[h2 + 1U] - sqprefix[l2];
                const double exc = sqprefix[eh2] - sqprefix[el2];
                const std::size_t cnt = std::max<std::size_t>(1U, (h2 - l2) - (eh2 - el2));
                const double lr = std::sqrt(std::max(0.0, tot - exc) / static_cast<double>(cnt));
                max_ratio = std::max(max_ratio, std::abs(d2[k]) / std::max(lr, 1e-12));
            }
            const double strength = clampd(std::log10(1.0 + max_ratio) / 2.0, 0.0, 1.0);
            max_event_strength = std::max(max_event_strength, strength);
            raw.push_back({static_cast<std::size_t>(ch), begin, end, strength, max_ratio});
            clusters.emplace_back(static_cast<double>(begin), static_cast<double>(end));
            i = last + 1U;
        }
    }
    if (raw.size() >= 35U) {
        std::int64_t min_b = std::numeric_limits<std::int64_t>::max(), max_e = 0;
        for (const auto& e : raw) { min_b = std::min(min_b, e.begin); max_e = std::max(max_e, e.end); }
        const double span = static_cast<double>(max_e - min_b) / std::max<std::size_t>(1U, n);
        if (span < 0.35) {
            std::vector<double> centres;
            for (const auto& e : raw) centres.push_back(0.5 * static_cast<double>(e.begin + e.end));
            std::sort(centres.begin(), centres.end());
            std::vector<double> gaps;
            for (std::size_t i = 1; i < centres.size(); ++i) gaps.push_back(centres[i] - centres[i - 1]);
            double mg = std::accumulate(gaps.begin(), gaps.end(), 0.0) /
                static_cast<double>(std::max<std::size_t>(1U, gaps.size()));
            double vg = 0.0;
            for (double g : gaps) vg += (g - mg) * (g - mg);
            const double cv = (mg > 0.0 && gaps.size() > 1U) ?
                std::sqrt(vg / static_cast<double>(gaps.size() - 1U)) / mg : 0.0;
            if (cv > 0.35) {
                d.score = 0.0;
                d.hard_abstain = true;
                d.reason = "concentrated irregular high-density burst (sibilant/artifact); abstain";
                d.feature_summary = summary + "concentrated_cv=" + format_num(cv, 4);
                return d;
            }
        }
    }
    bool m03_fallback = false;
    if (broad_transients) {
        Case mc;
        mc.sample_rate = static_cast<int>(std::llround(c.fs));
        mc.channels = c.channels;
        mc.channels_pcm = c.input;
        mc.duration_s = c.duration_s();
        ScoreResult m03;
        try { m03 = candidate_detector(decrackle ? Detector::Decrackle : Detector::Declick, mc); }
        catch (...) { m03 = ScoreResult{false, 0.0, {}}; }
        std::vector<RawEv> fallback;
        if (m03.valid) {
            for (const auto& e : m03.events) {
                if (e.channel < 0 || e.channel >= c.channels || !(e.strength > 0.0) ||
                    !std::isfinite(e.center_s())) continue;
                const auto frame = static_cast<std::int64_t>(std::llround(e.center_s() * c.fs));
                if (frame < 8 || frame + 1 > static_cast<std::int64_t>(n) - 8) continue;
                fallback.push_back({static_cast<std::size_t>(e.channel), frame, frame + 1, 1.0, 0.0});
            }
        }
        if (fallback.empty()) {
            d.review_only_cap = true;
            d.impulse_records.clear();
            d.reason = "broad transient/percussion outlier clusters present; legitimate transient protection abstains";
            d.feature_summary = summary + "broad_transients=1,m03_fallback=0";
            d.score = 0.0;
            d.hard_abstain = true;
            return d;
        }
        raw.swap(fallback);
        m03_fallback = true;
        summary += "broad_transients=1,m03_fallback=" + std::to_string(raw.size()) + ";";
    }
    if (raw.empty()) {
        d.score = 0.0;
        d.hard_abstain = true;
        d.reason = "no isolated impulse outlier cluster detected";
        d.feature_summary = summary + "events=0";
        return d;
    }
    // Score: for Decrackle require multiple events or a dense cluster train,
    // but never use seconds-based density (short high-rate buffers are not
    // false negatives). Clean transient bursts are rejected by bounded span
    // and isolation, not by duration.
    d.score = max_event_strength * (decrackle && raw.size() < 2U ? 0.5 : 1.0);
    if (m03_fallback) d.score = 1.0;
    std::sort(raw.begin(), raw.end(), [](const RawEv& a, const RawEv& b) {
        return a.ch != b.ch ? a.ch < b.ch : a.begin < b.begin;
    });
    // Merge close events into bounded records and enforce production contracts.
    std::vector<EventRecordM05> records;
    bool conflicting = false;
    for (std::size_t i = 0; i < raw.size();) {
        std::size_t j = i + 1U;
        std::int64_t begin = raw[i].begin, end = raw[i].end;
        while (j < raw.size() && raw[j].ch == raw[i].ch) {
            const auto span = raw[j].end - begin;
            const auto gap = raw[j].begin - end;
            if (gap < order && span <= max_record) {
                end = std::max(end, raw[j].end);
                ++j;
            } else if (!decrackle && gap < order) {
                conflicting = true;
                ++j;
            } else break;
        }
        if (end - begin > max_record || end - begin <= 0) { conflicting = true; ++i; continue; }
        if (begin < 8 || end > static_cast<std::int64_t>(n) - 8) { ++i; continue; }
        records.push_back({raw[i].ch, begin, end, true, raw[i].strength});
        i = j;
    }
    if (decrackle) {
        for (std::size_t i = 0; i < records.size();) {
            std::int64_t begin = records[i].begin, end = records[i].end;
            std::size_t j = i + 1U;
            while (j < records.size() && records[j].channel == records[i].channel &&
                   records[j].begin - end < order) {
                end = std::max(end, records[j].end);
                ++j;
            }
            if (end - begin > max_component) { conflicting = true; break; }
            i = j;
        }
    }
    d.impulse_records = records;
    d.impulse_decrackle = decrackle;
    d.impulse_singleton = !decrackle;
    if (conflicting) {
        d.review_only_cap = true;
        d.reason = "close/multi-sample impulse cluster cannot fit bounded production record/component contract; abstain";
        d.impulse_records.clear();
        d.feature_summary = summary + "conflicting_cluster";
        return d;
    }
    if (records.empty()) {
        d.score = 0.0;
        d.hard_abstain = true;
        d.reason = "no valid bounded impulse record";
        d.feature_summary = summary + "records=0";
        return d;
    }
    // Build local non-overlapping domains per channel (same contract-safe
    // domain construction as before; see apply_repair/impulse_reference_crop).
    std::vector<ImpulseDomain> domains;
    const std::size_t margin = 256U;
    const std::size_t max_domain_span = 2048U;
    for (int ch = 0; ch < c.channels; ++ch) {
        std::vector<std::size_t> idx;
        for (std::size_t i = 0; i < records.size(); ++i)
            if (records[i].channel == static_cast<std::size_t>(ch)) idx.push_back(i);
        if (idx.empty()) continue;
        struct Group { std::vector<std::size_t> recs; std::int64_t first_begin, last_end; };
        std::vector<Group> groups;
        for (std::size_t k = 0; k < idx.size();) {
            Group g;
            g.recs.push_back(idx[k]);
            g.first_begin = records[idx[k]].begin;
            g.last_end = records[idx[k]].end;
            std::size_t j = k + 1U;
            while (j < idx.size()) {
                const auto span = records[idx[j]].end - g.first_begin;
                if (static_cast<std::size_t>(span) + 2U * margin > max_domain_span) break;
                g.recs.push_back(idx[j]);
                g.last_end = std::max(g.last_end, records[idx[j]].end);
                ++j;
            }
            groups.push_back(std::move(g));
            k = j;
        }
        std::vector<std::int64_t> begins, ends;
        for (const auto& g : groups) {
            begins.push_back(std::max<std::int64_t>(0, g.first_begin - static_cast<std::int64_t>(margin)));
            ends.push_back(std::min<std::int64_t>(static_cast<std::int64_t>(n),
                g.last_end + static_cast<std::int64_t>(margin)));
        }
        for (std::size_t g = 0; g + 1U < groups.size(); ++g) {
            if (ends[g] > begins[g + 1U]) {
                const auto boundary = (groups[g].last_end + groups[g + 1U].first_begin) / 2;
                if (boundary >= groups[g].last_end && boundary <= groups[g + 1U].first_begin) {
                    ends[g] = boundary; begins[g + 1U] = boundary;
                } else {
                    ends[g] = groups[g].last_end; begins[g + 1U] = groups[g + 1U].first_begin;
                }
            }
        }
        for (std::size_t g = 0; g < groups.size(); ++g)
            if (begins[g] < ends[g])
                domains.push_back({static_cast<std::size_t>(ch), begins[g], ends[g]});
    }
    d.impulse_domains = domains;
    d.repair_constructible = !records.empty() && !domains.empty();
    if (!d.repair_constructible) d.review_only_cap = true;
    d.reason = "isolated impulse outlier events detected with local fitting domains";
    d.feature_summary = summary + "events=" + std::to_string(records.size()) +
        ",domains=" + std::to_string(domains.size()) + ",max_strength=" + format_num(max_event_strength, 5);
    return d;
}

// ---------------------------------------------------------------------------
// Noise detector policy (M03 experimental detector score + real support/profile)
// ---------------------------------------------------------------------------
Detection analyze_noise(const PolicyInput& c) {
    Detection d;
    if (!valid_case_input(c)) { d.hard_abstain = true; d.reason = "invalid input"; return d; }
    const auto n = c.frames();
    const bool dehiss = c.family == "Dehiss";
    // M05 detector score: frame-level band flatness/stationarity/level.
    std::size_t nfft = next_power_of_two(static_cast<std::size_t>(std::llround(c.fs * 0.010)));
    nfft = std::clamp<std::size_t>(nfft, 512U, 4096U);
    if (nfft > n / 2U) {
        std::size_t half = 1U;
        while ((half << 1U) <= n / 2U && (half << 1U) <= 4096U) half <<= 1U;
        nfft = std::max<std::size_t>(256U, half);
    }
    if (n < nfft) {
        d.hard_abstain = true; d.reason = "input shorter than detector frame";
        return d;
    }
    const std::size_t hop = nfft / 2U;
    std::vector<std::size_t> starts;
    for (std::size_t s = 0; s + nfft <= n; s += hop) starts.push_back(s);
    if (starts.size() > 64U) {
        std::vector<std::size_t> reduced;
        reduced.reserve(64U);
        for (std::size_t i = 0; i < 64U; ++i) {
            const auto k = (i * (starts.size() - 1U)) / 63U;
            reduced.push_back(starts[k]);
        }
        starts.swap(reduced);
    }
    if (starts.size() < 3U) {
        d.hard_abstain = true; d.reason = "insufficient detector frames";
        return d;
    }
    double band_lo = dehiss ? (c.fs >= 96000.0 ? 6000.0 : 4000.0) : 80.0;
    double band_hi = dehiss ? (c.fs >= 96000.0 ? 18000.0 : 12000.0) : 800.0;
    band_hi = std::min(band_hi, 0.45 * c.fs);
    if (band_hi <= band_lo) { d.hard_abstain = true; d.reason = "band invalid at rate"; return d; }
    std::size_t klo = std::max<std::size_t>(1U,
        static_cast<std::size_t>(std::ceil(band_lo * static_cast<double>(nfft) / c.fs)));
    std::size_t khi = std::min<std::size_t>(nfft / 2U - 1U,
        static_cast<std::size_t>(std::floor(band_hi * static_cast<double>(nfft) / c.fs)));
    if (khi <= klo + 2U) { d.hard_abstain = true; d.reason = "band bins invalid"; return d; }
    ExperimentFft fft(nfft);
    std::vector<double> win(nfft);
    for (std::size_t i = 0; i < nfft; ++i)
        win[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(nfft));
    std::vector<double> buf(nfft), band_rms, quiet_flat;
    std::vector<std::complex<double>> spec(nfft);
    double best_score = 0.0;
    std::string detector_summary;
    for (int ch = 0; ch < c.channels; ++ch) {
        const auto& x = c.input[static_cast<std::size_t>(ch)];
        band_rms.clear();
        std::vector<double> frame_flat;
        for (std::size_t s : starts) {
            double raw_ss = 0.0;
            for (std::size_t i = 0; i < nfft; ++i) {
                buf[i] = x[s + i] * win[i];
                raw_ss += x[s + i] * x[s + i];
            }
            fft.forward(buf.data(), spec.data());
            std::vector<double> powers;
            powers.reserve(khi - klo + 1U);
            double band_sum = 0.0, total = 0.0;
            for (std::size_t k = 1U; k <= nfft / 2U; ++k) {
                const double p = std::norm(spec[k]);
                total += p;
                if (k >= klo && k <= khi) { band_sum += p; powers.push_back(p); }
            }
            const double brms = std::sqrt(raw_ss / static_cast<double>(nfft)) *
                std::sqrt(clampd(band_sum / std::max(total, 1e-300), 0.0, 1.0));
            band_rms.push_back(brms);
            const double mean = band_sum / static_cast<double>(std::max<std::size_t>(1U, powers.size()));
            double logs = 0.0;
            for (double p : powers) logs += std::log(std::max(p, 1e-300));
            const double flat = mean > 0.0 ?
                clampd(std::exp(logs / static_cast<double>(powers.size())) / mean, 0.0, 1.0) : 0.0;
            frame_flat.push_back(flat);
        }
        if (band_rms.size() < 3U) continue;
        const double floor = percentile(band_rms, 0.20);
        const double peak = percentile(band_rms, 0.90);
        if (peak < 1e-7 || floor < 1e-7) {
            detector_summary += "ch" + std::to_string(ch) + "={silent_or_low};";
            continue;
        }
        const double stationarity = clampd(floor / peak, 0.0, 1.0);
        std::vector<std::size_t> order(band_rms.size());
        std::iota(order.begin(), order.end(), 0U);
        std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
            return band_rms[a] < band_rms[b];
        });
        const std::size_t subset = std::min<std::size_t>(band_rms.size(),
            std::max<std::size_t>(1U, std::min<std::size_t>(4U, band_rms.size() / 3U)));
        std::vector<double> flats;
        double lvl = 0.0;
        for (std::size_t i = 0; i < subset; ++i) {
            flats.push_back(frame_flat[order[i]]);
            lvl += band_rms[order[i]];
        }
        const double med_flat = median(flats);
        lvl /= static_cast<double>(subset);
        const double level = clampd(lvl / 0.001, 0.0, 1.0) *
            clampd((0.045 - lvl) / 0.015, 0.0, 1.0);
        const double flat_gate = med_flat < 0.06 ? 0.0 : 1.0;
        const double stat_factor = std::sqrt(clampd(stationarity, 0.0, 1.0));
        const double score = med_flat * stat_factor * level * flat_gate;
        best_score = std::max(best_score, score);
        detector_summary += "ch" + std::to_string(ch) + "={flat=" + format_num(med_flat, 5) +
            ",stat=" + format_num(stationarity, 5) + ",lvl=" + format_num(lvl, 6) +
            ",score=" + format_num(score, 6) + "};";
    }
    if (best_score <= 0.0) {
        d.score = 0.0;
        d.hard_abstain = true;
        d.reason = "no stationary noise-like band floor detected";
        d.feature_summary = detector_summary;
        return d;
    }
    // Support/profile selection using the real production kernel contract.
    const auto pcm = pcm_from_case(c);
    const std::int64_t nwin = dehiss ? 256 :
        (c.fs <= 48000.0 ? 256 : (c.fs <= 96000.0 ? 512 : 1024));
    const std::int64_t hop_n = nwin / 4;
    std::size_t support_len = static_cast<std::size_t>(std::llround(c.fs * 0.010));
    const std::size_t min_support = static_cast<std::size_t>(nwin + 2 * hop_n);
    const std::size_t max_support = static_cast<std::size_t>(2 * nwin);
    support_len = std::clamp<std::size_t>(support_len, min_support, max_support);
    support_len = std::min<std::size_t>(support_len,
        std::max<std::size_t>(n / 2U, static_cast<std::size_t>(nwin) + 64U));
    if (support_len > n) support_len = n;
    if (support_len < static_cast<std::size_t>(nwin) + 64U) {
        d.hard_abstain = true; d.reason = "input too short for noise reference support"; return d;
    }
    const auto aligned = [&](std::size_t s) { return s - (s % static_cast<std::size_t>(hop_n)); };
    double best_energy = std::numeric_limits<double>::infinity();
    std::size_t best_begin = 0;
    const std::size_t step = static_cast<std::size_t>(hop_n) * 4U;
    for (std::size_t b = 0; b + support_len <= n; b += step) {
        const auto ab = aligned(b);
        if (ab + support_len > n) break;
        double e = 0.0;
        for (int ch = 0; ch < c.channels; ++ch)
            for (std::size_t i = ab; i < ab + support_len; ++i)
                e += c.input[static_cast<std::size_t>(ch)][i] * c.input[static_cast<std::size_t>(ch)][i];
        if (e < best_energy) { best_energy = e; best_begin = ab; }
    }
    const std::size_t support_begin = best_begin;
    const std::size_t support_end = best_begin + support_len;
    std::vector<std::int64_t> starts_profile;
    for (std::size_t s = support_begin; s + static_cast<std::size_t>(nwin) <= support_end;
         s += static_cast<std::size_t>(hop_n)) {
        if (s % static_cast<std::size_t>(hop_n) == 0)
            starts_profile.push_back(static_cast<std::int64_t>(s));
    }
    if (starts_profile.empty()) {
        std::size_t s = support_begin;
        const auto rem = s % static_cast<std::size_t>(hop_n);
        if (rem) s += static_cast<std::size_t>(hop_n) - rem;
        if (s + static_cast<std::size_t>(nwin) <= support_end)
            starts_profile.push_back(static_cast<std::int64_t>(s));
    }
    if (starts_profile.empty()) {
        d.hard_abstain = true; d.reason = "no valid noise profile starts"; return d;
    }
    const auto prof = bridge_noise_profile(pcm, nwin, static_cast<std::int64_t>(support_begin),
        static_cast<std::int64_t>(support_end), starts_profile);
    if (!prof.ok || prof.profile.empty()) {
        d.hard_abstain = true; d.reason = "noise profile refused by production primitive"; return d;
    }
    std::size_t ps_lo = 1U, ps_hi = prof.profile.size() - 1U;
    if (dehiss || !dehiss) {
        ps_lo = std::max<std::size_t>(1U,
            static_cast<std::size_t>(std::ceil(band_lo * static_cast<double>(nwin) / c.fs)));
        ps_hi = std::min<std::size_t>(prof.profile.size() - 1U,
            static_cast<std::size_t>(std::floor(band_hi * static_cast<double>(nwin) / c.fs)));
    }
    double sum = 0.0, logsum = 0.0, max_profile = 0.0;
    std::size_t bins = 0;
    for (std::size_t k = ps_lo; k <= ps_hi && k < prof.profile.size(); ++k) {
        const double p = prof.profile[k];
        if (!(p >= 0.0)) continue;
        sum += p; max_profile = std::max(max_profile, p);
        if (p > 0.0) logsum += std::log(p);
        ++bins;
    }
    if (bins < 4U || max_profile <= 1e-12) {
        d.score = 0.0; d.hard_abstain = true;
        d.reason = "noise profile is empty or silent";
        d.feature_summary = detector_summary;
        return d;
    }
    const double mean = sum / static_cast<double>(bins);
    const double profile_flat = mean > 0.0 ? std::exp(logsum / static_cast<double>(bins)) / mean : 0.0;
    const double support_factor = clampd((profile_flat - 0.015) / 0.10, 0.0, 1.0);
    d.score = best_score * support_factor;
    d.noise_window = nwin;
    d.noise_profile = prof.profile;
    d.noise_starts = starts_profile;
    d.noise_support_begin = static_cast<std::int64_t>(support_begin);
    d.noise_support_end = static_cast<std::int64_t>(support_end);
    d.noise_gmin = 0.1;
    d.noise_has_band = dehiss;
    d.noise_band_lo = band_lo;
    d.noise_band_hi = band_hi;
    d.repair_constructible = true;
    d.feature_summary = detector_summary + "support=[" + std::to_string(support_begin) + "," +
        std::to_string(support_end) + "),starts=" + std::to_string(starts_profile.size()) +
        ",profile_flat=" + format_num(profile_flat, 5) + ",support_factor=" + format_num(support_factor, 5) +
        ",profile_max=" + format_num(max_profile, 6);
    if (dehiss) d.feature_summary += ",band=[" + format_num(band_lo, 2) + "," + format_num(band_hi, 2) + ")";
    if (support_factor < 0.35 || profile_flat < 0.15) {
        d.review_only_cap = true;
        d.reason = "support spectrum is tonal/contaminated; score cannot justify automatic repair";
    } else {
        d.reason = "stationary noise-like support detected; profile ready for real kernel";
    }
    return d;
}

// ---------------------------------------------------------------------------
// Calibration
// ---------------------------------------------------------------------------
double choose_threshold(const std::vector<std::pair<double, bool>>& samples) {
    std::vector<double> finite;
    finite.reserve(samples.size());
    for (const auto& s : samples) if (std::isfinite(s.first)) finite.push_back(s.first);
    if (finite.empty()) return 1.0;
    std::sort(finite.begin(), finite.end());
    finite.erase(std::unique(finite.begin(), finite.end()), finite.end());
    auto evaluate = [&](double t) {
        int tp = 0, tn = 0, fp = 0, fn = 0;
        for (const auto& s : samples) {
            if (!std::isfinite(s.first)) continue;
            const bool pred = s.first >= t;
            if (s.second && pred) ++tp;
            else if (s.second && !pred) ++fn;
            else if (!s.second && pred) ++fp;
            else ++tn;
        }
        const double tpr = (tp + fn) > 0 ? static_cast<double>(tp) / (tp + fn) : 0.0;
        const double fpr = (tn + fp) > 0 ? static_cast<double>(fp) / (tn + fp) : 0.0;
        const double j = tpr - fpr;
        const double f1 = (2 * tp + fp + fn) > 0 ? (2.0 * tp) / (2 * tp + fp + fn) : 0.0;
        double margin = std::numeric_limits<double>::max();
        for (double v : finite) margin = std::min(margin, std::abs(v - t));
        return std::tuple<double, double, int, double>(j, f1, fp, margin);
    };
    double best_t = finite.front() - 1.0;
    std::tuple<double, double, int, double> best{-2.0, -1.0, std::numeric_limits<int>::max(), -1.0};
    auto consider = [&](double t) {
        auto cur = evaluate(t);
        const bool better = std::get<0>(cur) > std::get<0>(best) + 1e-12 ||
            (std::abs(std::get<0>(cur) - std::get<0>(best)) <= 1e-12 &&
             (std::get<1>(cur) > std::get<1>(best) + 1e-12 ||
              (std::abs(std::get<1>(cur) - std::get<1>(best)) <= 1e-12 &&
               (std::get<2>(cur) < std::get<2>(best) ||
                (std::get<2>(cur) == std::get<2>(best) &&
                 std::get<3>(cur) > std::get<3>(best) + 1e-12)))));
        if (better) { best = cur; best_t = t; }
    };
    consider(finite.front() - 1.0);
    consider(finite.back() + 1.0);
    for (std::size_t i = 1; i < finite.size(); ++i) consider(0.5 * (finite[i - 1] + finite[i]));
    if (finite.size() == 1U) consider(finite.front());
    return best_t;
}

std::vector<RegionTruth> merge_region_truths(std::vector<RegionTruth> in) {
    std::sort(in.begin(), in.end(), [](const RegionTruth& a, const RegionTruth& b) {
        return a.channel != b.channel ? a.channel < b.channel : a.begin < b.begin;
    });
    std::vector<RegionTruth> out;
    for (const auto& r : in) {
        if (r.begin >= r.end) continue;
        if (!out.empty() && out.back().channel == r.channel && r.begin <= out.back().end) {
            out.back().end = std::max(out.back().end, r.end);
        } else out.push_back(r);
    }
    return out;
}

} // namespace

const char* decision_name(Decision d) noexcept {
    switch (d) {
    case Decision::Bypass: return "BYPASS";
    case Decision::ReviewOnly: return "REVIEW_ONLY";
    case Decision::RepairCandidate: return "REPAIR_CANDIDATE";
    }
    return "INVALID";
}
const char* decision_token(Decision d) noexcept { return decision_name(d); }
bool decision_parse(const std::string& s, Decision& out) noexcept {
    if (s == "BYPASS") { out = Decision::Bypass; return true; }
    if (s == "REVIEW_ONLY") { out = Decision::ReviewOnly; return true; }
    if (s == "REPAIR_CANDIDATE") { out = Decision::RepairCandidate; return true; }
    return false;
}
const char* status_name(RowStatus s) noexcept {
    switch (s) {
    case RowStatus::Pass: return "PASS";
    case RowStatus::Fail: return "FAIL";
    case RowStatus::Bypass: return "BYPASS";
    case RowStatus::Skip: return "SKIP";
    case RowStatus::Unavailable: return "UNAVAILABLE";
    }
    return "FAIL";
}

Detection analyze_case(const PolicyInput& c) {
    if (c.family == "DC Offset") return analyze_dc(c);
    if (c.family == "Dehum") return analyze_dehum(c);
    if (c.family == "Declip") return analyze_declip(c);
    if (c.family == "Declick" || c.family == "Decrackle") return analyze_impulse(c);
    if (c.family == "Denoise" || c.family == "Dehiss") return analyze_noise(c);
    Detection d;
    d.hard_abstain = true;
    d.reason = "combined family evaluated by sequential stages";
    return d;
}

Thresholds calibrate_thresholds(const std::string&, const std::vector<CalibrationSample>& scored) {
    std::vector<std::pair<double, bool>> screen, repair;
    for (const auto& s : scored) {
        if (!s.c) continue;
        const bool screen_truth = s.c->defect_present || s.c->clean_ambiguous;
        screen.emplace_back(s.screen_score, screen_truth);
        repair.emplace_back(s.repair_score, s.c->repair_expected);
    }
    Thresholds t;
    t.review = choose_threshold(screen);
    t.repair = choose_threshold(repair);
    if (!(t.repair > t.review)) t.repair = std::max(t.repair, t.review * 1.05 + 1e-9);
    return t;
}

Decision decide_with_thresholds(const Detection& d, const Thresholds& t) {
    if (d.hard_abstain) return Decision::Bypass;
    if (d.repair_constructible && !d.review_only_cap && d.score >= t.repair)
        return Decision::RepairCandidate;
    if (d.score >= t.review) return Decision::ReviewOnly;
    return Decision::Bypass;
}

void apply_repair(const PolicyInput& c, const Detection& d, AppliedInfo& info, Pcm& output) {
    info = AppliedInfo{};
    info.attempted = true;
    const auto pcm = pcm_from_case(c);
    output = pcm;
    if (c.family == "DC Offset") {
        info.method = "observe_dc_mean->DcCorrectionParameters->materialize_stored_dc_window";
        const auto r = bridge_materialize_dc(pcm, d.dc_scope_begin, d.dc_scope_end, d.dc_offsets);
        info.production_ok = r.ok;
        info.error = r.error;
        if (r.ok) {
            output = r.pcm;
            for (int ch = 0; ch < c.channels; ++ch) {
                if (ch < static_cast<int>(d.dc_offsets.size()) && d.dc_offsets[static_cast<std::size_t>(ch)] != 0.0)
                    info.allowed_regions.push_back({ch, d.dc_scope_begin, d.dc_scope_end, false});
            }
        }
        info.params = "scope=[" + std::to_string(d.dc_scope_begin) + "," + std::to_string(d.dc_scope_end) +
            "),offsets=[" + format_num(d.dc_offsets.empty() ? 0.0 : d.dc_offsets[0], 8) +
            (d.dc_offsets.size() > 1 ? "," + format_num(d.dc_offsets[1], 8) : "") + "]";
        return;
    }
    if (c.family == "Dehum") {
        info.method = "observe_dehum_h1->DehumSectionPreflight->dehum_reference_crop";
        const auto r = bridge_dehum_render(pcm, d.dehum_routing, d.dehum_freqs, d.dehum_q,
            d.dehum_region_begin, d.dehum_region_end, d.dehum_left_ramp, d.dehum_right_ramp);
        info.production_ok = r.ok;
        info.error = r.error;
        if (r.ok) {
            output = r.pcm;
            if (d.dehum_routing == 1) info.allowed_regions.push_back({0, d.dehum_region_begin, d.dehum_region_end, false});
            else if (d.dehum_routing == 2) info.allowed_regions.push_back({1, d.dehum_region_begin, d.dehum_region_end, false});
            else for (int ch = 0; ch < c.channels; ++ch)
                info.allowed_regions.push_back({ch, d.dehum_region_begin, d.dehum_region_end, false});
        }
        std::ostringstream os;
        os << "routing=" << d.dehum_routing << ",q=" << d.dehum_q << ",freqs=[";
        for (std::size_t i = 0; i < d.dehum_freqs.size(); ++i) {
            if (i) os << ",";
            os << format_num(d.dehum_freqs[i], 7);
        }
        os << "],region=[" << d.dehum_region_begin << "," << d.dehum_region_end
           << "),ramps=" << d.dehum_left_ramp << "," << d.dehum_right_ramp;
        info.params = os.str();
        return;
    }
    if (c.family == "Denoise" || c.family == "Dehiss") {
        const bool dehiss = c.family == "Dehiss";
        info.method = dehiss ? "raw_shape->noise_reference_profile->noise_reference_crop(hf band)"
                             : "raw_shape->noise_reference_profile->noise_reference_crop";
        const auto r = bridge_noise_crop(pcm, d.noise_window, d.noise_profile, d.noise_gmin,
            d.noise_has_band, d.noise_band_lo, d.noise_band_hi);
        info.production_ok = r.ok;
        info.error = r.error;
        if (r.ok) {
            output = r.pcm;
            info.allowed_all_channels = true;
        }
        std::ostringstream os;
        os << "window=" << d.noise_window << ",gmin=" << d.noise_gmin
           << ",starts=" << d.noise_starts.size() << ",support=[" << d.noise_support_begin
           << "," << d.noise_support_end << ")";
        if (d.noise_has_band) os << ",band=[" << d.noise_band_lo << "," << d.noise_band_hi << ")";
        info.params = os.str();
        return;
    }
    if (c.family == "Declick" || c.family == "Decrackle") {
        info.method = d.impulse_decrackle ? "raw_shape->impulse_reference_crop(decrackle)"
                                          : "raw_shape->impulse_reference_crop(declick)";
        std::vector<EventRecord> records;
        for (const auto& e : d.impulse_records)
            records.push_back({e.channel, e.begin, e.end, e.selected});
        const auto r = bridge_impulse_render(pcm, records, d.impulse_domains,
            d.impulse_singleton, d.impulse_decrackle);
        info.production_ok = r.ok;
        info.error = r.error;
        info.impulse_selected = records.size();
        if (!r.ok) info.impulse_rejected = true;
        if (r.ok) {
            output = r.pcm;
            for (const auto& e : d.impulse_records)
                if (e.selected) info.allowed_regions.push_back(
                    {static_cast<int>(e.channel), static_cast<std::size_t>(e.begin),
                     static_cast<std::size_t>(e.end), false});
            info.allowed_regions = merge_region_truths(info.allowed_regions);
        }
        info.params = "order=4,min_training_rows=64,min_flank=8,max_record=8,max_component=32,"
            "singleton=" + std::to_string(d.impulse_singleton ? 1 : 0) +
            ",records=" + std::to_string(d.impulse_records.size()) +
            ",domains=" + std::to_string(d.impulse_domains.size());
        return;
    }
    if (c.family == "Declip") {
        info.method = "raw_shape->CE2/CC2->declip_private_burg_or_hermite_candidate->CB1/CB2";
        Pcm current = pcm;
        for (std::size_t i = 0; i < d.declip_regions.size(); ++i) {
            const auto r = bridge_declip_region(current, d.declip_regions, i,
                d.declip_latent_lo[i], d.declip_latent_hi[i], d.declip_radii[i], d.declip_rail,
                d.declip_context_cap, d.declip_support_ratio, d.declip_ridge, d.declip_hermite_peak, d.declip_hermite_energy,
                d.declip_fallback_peak, d.declip_fallback_energy);
            if (!r.ok) { info.error = r.error; break; }
            if (r.declined) { ++info.declip_declined; continue; }
            current = r.pcm;
            ++info.declip_repaired;
            if (r.route >= 0 && r.route < 4) ++info.declip_routes[static_cast<std::size_t>(r.route)];
            info.allowed_regions.push_back({static_cast<int>(d.declip_regions[i].channel),
                static_cast<std::size_t>(d.declip_regions[i].begin),
                static_cast<std::size_t>(d.declip_regions[i].end), false});
        }
        info.production_ok = info.error.empty();
        if (info.production_ok) output = current;
        info.allowed_regions = merge_region_truths(info.allowed_regions);
        std::ostringstream os;
        os << "regions=" << d.declip_regions.size() << ",repaired=" << info.declip_repaired
           << ",declined=" << info.declip_declined << ",ridge=" << format_num(d.declip_ridge, 8)
           << ",routes={hs=" << info.declip_routes[0] << ",burg=" << info.declip_routes[1]
           << ",hf=" << info.declip_routes[2] << ",lpcg=" << info.declip_routes[3] << "}";
        info.params = os.str();
        return;
    }
    info.method = "combined/unsupported";
    info.production_ok = false;
    info.error = "combined stage must be applied explicitly";
}

} // namespace autoheal_m05
