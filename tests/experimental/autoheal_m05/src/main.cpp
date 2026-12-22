#include "m05.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#ifndef RGSML_M05_BASELINE_SHA
#define RGSML_M05_BASELINE_SHA "8d1330079d215b24fdfbf7bce34fc953c95da9a3"
#endif

namespace autoheal_m05 {
namespace {

std::uint64_t bits_of(double v) noexcept {
    std::uint64_t u = 0;
    std::memcpy(&u, &v, sizeof(u));
    return u;
}

const std::array<std::string, 8> kFamilies{"Dehum", "DC Offset", "Declip", "Declick", "Decrackle",
    "Denoise", "Dehiss", "Combined"};
const std::array<std::string, 7> kCoreFamilies{"Dehum", "DC Offset", "Declip", "Declick",
    "Decrackle", "Denoise", "Dehiss"};
const std::array<double, 6> kRates{44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};

void sanitize_detection(Detection& d) {
    if (!std::isfinite(d.score)) {
        d.score = 0.0;
        d.hard_abstain = true;
        d.reason += "; nonfinite detector score sanitized to hard abstain";
    }
    if (d.score < 0.0) d.score = 0.0;
}

struct Cli {
    std::string mode = "standard";
    std::string output_dir = ".";
    std::uint64_t seed = 709;
};

bool parse_u64(const std::string& s, std::uint64_t& out) {
    try {
        std::size_t pos = 0;
        const auto v = std::stoull(s, &pos, 10);
        if (pos != s.size()) return false;
        out = v;
        return true;
    } catch (...) { return false; }
}

bool parse_cli(int argc, char** argv, Cli& cli) {
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i] ? argv[i] : "";
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : nullptr; };
        if (a == "--mode") {
            const char* v = next();
            if (!v) return false;
            cli.mode = v;
            if (cli.mode != "standard" && cli.mode != "extended") return false;
        } else if (a == "--output-dir") {
            const char* v = next();
            if (!v || !v[0]) return false;
            cli.output_dir = v;
        } else if (a == "--seed") {
            const char* v = next();
            if (!v || !parse_u64(v, cli.seed)) return false;
        } else if (a == "--help" || a == "-h") {
            std::cout << "rgsml_autoheal_m05_e2e --mode standard|extended --output-dir DIRECTORY --seed INTEGER\n";
            std::exit(0);
        } else return false;
    }
    return true;
}

struct EvalBundle {
    std::vector<M05Case> cases;
    std::vector<Detection> detections;
    std::vector<CaseEvaluation> evaluations;
};

EvalBundle run_split(const std::string& mode, std::uint64_t seed, const std::string& split,
    const std::map<std::string, Thresholds>& thresholds) {
    EvalBundle b;
    b.cases = build_corpus(mode, seed, split);
    b.detections.resize(b.cases.size());
    b.evaluations.reserve(b.cases.size());
    for (std::size_t i = 0; i < b.cases.size(); ++i) {
        const auto& c = b.cases[i];
        if (c.family == "Combined") {
            auto ev = evaluate_combined_case(c, thresholds);
            ev.c = &b.cases[i];
            ev.expected_max_decision = c.repair_expected ? Decision::RepairCandidate : Decision::Bypass;
            b.detections[i] = Detection{};
            b.detections[i].reason = "combined sequential";
            b.evaluations.push_back(std::move(ev));
            continue;
        }
        Detection d = analyze_case(c);
        sanitize_detection(d);
        b.detections[i] = d;
        const auto it = thresholds.find(c.family);
        Thresholds t = it == thresholds.end() ? Thresholds{} : it->second;
        auto ev = evaluate_case(c, b.detections[i], t);
        ev.c = &b.cases[i];
        ev.expected_max_decision = c.repair_expected ? Decision::RepairCandidate : Decision::Bypass;
        b.evaluations.push_back(std::move(ev));
    }
    return b;
}

std::map<std::string, Thresholds> calibrate(const EvalBundle& cal) {
    std::map<std::string, Thresholds> out;
    for (const auto& family : kCoreFamilies) {
        std::vector<CalibrationSample> samples;
        for (std::size_t i = 0; i < cal.cases.size(); ++i) {
            const auto& c = cal.cases[i];
            if (c.family != family) continue;
            const auto& d = cal.detections[i];
            CalibrationSample s;
            s.c = &cal.cases[i];
            s.screen_score = d.hard_abstain ? 0.0 : d.score;
            if (c.repair_expected)
                s.repair_score = (!d.hard_abstain && d.repair_constructible && !d.review_only_cap) ? d.score : 0.0;
            else if (c.allow_abstain)
                s.repair_score = std::numeric_limits<double>::quiet_NaN();
            else
                s.repair_score = (!d.hard_abstain && d.repair_constructible && !d.review_only_cap) ? d.score : 0.0;
            samples.push_back(s);
        }
        out[family] = calibrate_thresholds(family, samples);
    }
    return out;
}

void eval_calibration_with_thresholds(EvalBundle& cal, const std::map<std::string, Thresholds>& thresholds) {
    for (std::size_t i = 0; i < cal.cases.size(); ++i) {
        const auto& c = cal.cases[i];
        if (c.family == "Combined") {
            auto ev = evaluate_combined_case(c, thresholds);
            ev.c = &cal.cases[i];
            cal.evaluations.push_back(std::move(ev));
        } else {
            const auto t = thresholds.at(c.family);
            auto ev = evaluate_case(c, cal.detections[i], t);
            ev.c = &cal.cases[i];
            cal.evaluations.push_back(std::move(ev));
        }
    }
}

std::vector<EdgeResult> run_policy_edge_tests(const std::map<std::string, Thresholds>& thresholds) {
    std::vector<EdgeResult> out;
    auto add = [&](const std::string& name, bool pass, const std::string& detail) {
        out.push_back({name, pass ? "PASS" : "FAIL", detail});
    };
    auto make_edge = [&](const std::string& name, const std::string& family, double fs, int channels,
        std::size_t n, double fill) {
        M05Case c;
        c.id = "edge:" + name + ":" + family;
        c.family = family; c.scenario = name; c.split = "edge";
        c.fs = fs; c.channels = channels; c.seed = 1;
        c.clean.assign(static_cast<std::size_t>(channels), std::vector<double>(n, fill));
        c.input = c.clean;
        c.defect_present = false;
        return c;
    };
    for (const auto& family : kCoreFamilies) {
        // Nonfinite refusal.
        bool nan_ok = true;
        try {
            auto c = make_edge("nonfinite", family, 48000.0, 2, 2048, 0.0);
            c.input[0][17] = std::numeric_limits<double>::quiet_NaN();
            auto d = analyze_case(c); sanitize_detection(d);
            const auto dec = decide_with_thresholds(d, thresholds.at(family));
            nan_ok = d.hard_abstain && dec == Decision::Bypass;
        } catch (...) { nan_ok = false; }
        add("edge_nonfinite_refused_" + family, nan_ok, nan_ok ? "NaN refused/hard abstain" : "NaN not safely refused");

        // Empty/tiny finite inputs safe refusal/abstain.
        bool short_ok = true;
        for (std::size_t n : {0U, 1U, 2U, 3U, 64U}) {
            try {
                auto c = make_edge("short", family, 48000.0, 1, n, 0.0);
                auto d = analyze_case(c); sanitize_detection(d);
                const auto dec = decide_with_thresholds(d, thresholds.at(family));
                if (dec == Decision::RepairCandidate) short_ok = false;
            } catch (...) { short_ok = false; }
        }
        add("edge_short_inputs_safe_" + family, short_ok, short_ok ? "0/1/2/3/64 frames safely abstained" : "short input unsafe");

        // Finite extreme domain guard.
        bool ext_ok = true;
        try {
            auto c = make_edge("extreme", family, 48000.0, 1, 1024, 0.0);
            for (std::size_t i = 0; i < c.frames(); ++i) c.input[0][i] = (i % 2U ? 1.0 : -1.0) * 1.0e300;
            c.clean = c.input;
            auto d = analyze_case(c); sanitize_detection(d);
            const auto dec = decide_with_thresholds(d, thresholds.at(family));
            if (dec == Decision::RepairCandidate) {
                AppliedInfo info; Pcm out;
                apply_repair(c, d, info, out);
                if (!info.production_ok && !out.ch.empty()) ext_ok = false;
            }
        } catch (...) { ext_ok = false; }
        add("edge_extreme_finite_safe_" + family, ext_ok, ext_ok ? "extreme finite did not crash/emit fake success" : "extreme finite unsafe");
    }
    // Silence must BYPASS.
    bool silence_ok = true;
    for (const auto& family : kCoreFamilies) {
        try {
            auto c = make_edge("silence", family, 44100.0, 1, 4096, 0.0);
            auto d = analyze_case(c); sanitize_detection(d);
            const auto dec = decide_with_thresholds(d, thresholds.at(family));
            if (dec != Decision::Bypass) silence_ok = false;
        } catch (...) { silence_ok = false; }
    }
    add("edge_silence_bypass_all_families", silence_ok, silence_ok ? "all seven detectors BYPASS silence" : "silence not bypassed");

    // Clipping/peak regression checks: restoration above +1.0 and DC-shifted
    // preexisting plateaus are not introduced clipping; a genuinely new
    // flat-top run must still be detected; true peak is reported separately
    // from sample peak with the existing production M16 4x measurement.
    {
        bool restoration_ok = true;
        bool dc_shift_ok = true;
        bool new_plateau_ok = true;
        bool retained_ok = true;
        bool zero_ok = true;
        bool low_amp_ok = true;
        bool hetero_ok = true;
        bool preexisting_ok = true;
        bool reconstruction_ok = true;
        bool f3_reference_clipping_ok = true;
        bool f3_suspicious_ok = true;
        bool f3_partial_overlap_ok = true;
        bool f3_ambiguous_ok = true;
        for (double rate : kRates) {
            for (int channels : {1, 2}) {
                const std::size_t n = std::max<std::size_t>(1024U,
                    static_cast<std::size_t>(std::llround(rate * 0.02)));
                const double two_pi = 6.283185307179586476925286766559;
                std::vector<std::vector<double>> clean(static_cast<std::size_t>(channels),
                    std::vector<double>(n, 0.0));
                for (int ch = 0; ch < channels; ++ch)
                    for (std::size_t i = 0; i < n; ++i)
                        clean[static_cast<std::size_t>(ch)][i] =
                            std::sin(two_pi * (440.0 + 37.0 * ch) * static_cast<double>(i) / rate +
                                     0.13 * static_cast<double>(ch));
                double peak = 0.0;
                for (const auto& p : clean) for (double v : p) peak = std::max(peak, std::abs(v));
                for (auto& p : clean) for (double& v : p) if (peak > 0.0) v *= 1.25 / peak;
                std::vector<std::vector<double>> clipped = clean;
                for (auto& p : clipped)
                    for (double& v : p) {
                        if (v > 1.0) v = 1.0;
                        else if (v < -1.0) v = -1.0;
                    }
                // Legitimate declip restoration above +1.0 is not clipping.
                const auto restoration = evaluate_clipping_audit(clipped, clean);
                if (restoration.introduced_samples != 0 ||
                    restoration.introduced_runs != 0 ||
                    restoration.over_unity_added_samples <= 0)
                    restoration_ok = false;
                // A global DC shift moves an existing clipped plateau slightly
                // across +/-1.0 but creates no new flat-top run.
                std::vector<std::vector<double>> shifted = clipped;
                std::vector<std::vector<double>> dc_out = clipped;
                for (auto& p : shifted) for (double& v : p) v += 0.03;
                for (auto& p : dc_out)
                    for (double& v : p) v = (v + 0.03) - 0.03032;
                const auto dc = evaluate_clipping_audit(shifted, dc_out);
                if (dc.introduced_samples != 0 || dc.introduced_runs != 0 ||
                    dc.dc_shifted_runs <= 0 || dc.over_unity_added_samples <= 0)
                    dc_shift_ok = false;
                // A new flat-top plateau at a rail that was not clipped in
                // input must still be detected (not masked by the fix).
                std::vector<std::vector<double>> smooth(static_cast<std::size_t>(channels),
                    std::vector<double>(n, 0.0));
                std::vector<std::vector<double>> flat = smooth;
                for (int ch = 0; ch < channels; ++ch) {
                    for (std::size_t i = 0; i < n; ++i)
                        smooth[static_cast<std::size_t>(ch)][i] =
                            0.6 * std::sin(two_pi * 437.0 * static_cast<double>(i) / rate +
                                           0.21 * static_cast<double>(ch));
                    flat[static_cast<std::size_t>(ch)] = smooth[static_cast<std::size_t>(ch)];
                    for (double& v : flat[static_cast<std::size_t>(ch)]) {
                        if (v > 0.45) v = 0.45;
                        else if (v < -0.45) v = -0.45;
                    }
                }
                const auto introduced = evaluate_clipping_audit(smooth, flat);
                if (introduced.introduced_samples <= 0 || introduced.introduced_runs <= 0 ||
                    introduced.over_unity_added_samples != 0)
                    new_plateau_ok = false;
                // Low-amplitude new plateau below the former 25% relative gate
                // must still be detected when a louder companion peak exists.
                std::vector<std::vector<double>> low_smooth(static_cast<std::size_t>(channels),
                    std::vector<double>(n, 0.0));
                std::vector<std::vector<double>> low_flat = low_smooth;
                for (int ch = 0; ch < channels; ++ch) {
                    for (std::size_t i = 0; i < n; ++i) {
                        const double base = std::sin(two_pi * (211.0 + 13.0 * ch) *
                            static_cast<double>(i) / rate + 0.17 * static_cast<double>(ch));
                        low_smooth[static_cast<std::size_t>(ch)][i] = base;
                        low_flat[static_cast<std::size_t>(ch)][i] =
                            std::max(-0.10, std::min(0.10, base));
                    }
                    // Heterogeneous channel peaks: channel 1 is scaled down 100x
                    // with its own new 10% plateau that is <1% of channel 0 peak.
                    if (ch == 1) {
                        for (std::size_t i = 0; i < n; ++i) {
                            low_smooth[1][i] *= 0.01;
                            low_flat[1][i] *= 0.01;
                        }
                        if (n > 103) {
                            low_flat[1][100] = 0.001;
                            low_flat[1][101] = 0.001;
                            low_flat[1][102] = 0.001;
                        }
                    }
                }
                const auto low = evaluate_clipping_audit(low_smooth, low_flat);
                if (low.introduced_samples <= 0 || low.introduced_runs <= 0)
                    low_amp_ok = false;
                if (channels == 2 && low.introduced_samples < 3) hetero_ok = false;
                const auto pre = evaluate_clipping_audit(clipped, clipped);
                if (pre.introduced_samples != 0 || pre.introduced_runs != 0 ||
                    pre.preexisting_runs <= 0 || pre.dc_shifted_runs != 0)
                    preexisting_ok = false;
                // Legitimate short repair to an existing constant background
                // can produce equal output samples; classify as reconstruction.
                std::vector<std::vector<double>> reb_before(static_cast<std::size_t>(channels),
                    std::vector<double>(n, 0.00020556347885604344));
                std::vector<std::vector<double>> reb_after = reb_before;
                if (n > 34) {
                    reb_before[0][20] = 0.25;
                    reb_before[0][21] = -0.12;
                    reb_after[0][20] = 0.00020556347874785616;
                    reb_after[0][21] = 0.00020556347874785616;
                }
                std::vector<std::vector<double>> reb_ref(static_cast<std::size_t>(channels),
                    std::vector<double>(n, 0.00020556347885604344));
                const auto reb = evaluate_clipping_audit(reb_before, reb_after, &reb_ref);
                if (reb.introduced_samples != 0 || reb.introduced_runs != 0 ||
                    reb.reconstruction_runs <= 0)
                    reconstruction_ok = false;
                // Shortening/splitting an existing clipped plateau does not
                // create introduced clipping.
                auto partial = clipped;
                for (int ch = 0; ch < channels && retained_ok; ++ch) {
                    const auto& x = clipped[static_cast<std::size_t>(ch)];
                    auto& y = partial[static_cast<std::size_t>(ch)];
                    std::size_t pos = 0;
                    while (pos < n) {
                        const double v = x[pos];
                        std::size_t end = pos + 1;
                        while (end < n && x[end] == v) ++end;
                        if (end - pos >= 3U && std::abs(v) >= 1.0) {
                            y[(pos + end) / 2U] = 0.5 * v;
                            break;
                        }
                        pos = end;
                    }
                    const auto shortened = evaluate_clipping_audit(clipped, partial);
                    if (shortened.introduced_samples != 0 || shortened.introduced_runs != 0)
                        retained_ok = false;
                }
                // Zero/silence plateaus are not clipping.
                std::vector<std::vector<double>> zeros(static_cast<std::size_t>(channels),
                    std::vector<double>(n, 0.0));
                const auto zero = evaluate_clipping_audit(zeros, zeros);
                if (zero.introduced_samples != 0 || zero.introduced_runs != 0 ||
                    zero.over_unity_added_samples != 0)
                    zero_ok = false;
            }
        }
        // AH-03R F3 independent counterexample: reference has variable peaks
        // beyond a rail, input is farther from the clean reference, output is
        // a constant saturated rail. Improved distance to clean/background must
        // never exonerate the new plateau as reconstruction.
        for (double polarity : {1.0, -1.0}) {
            for (double rail : {0.45, 1.0}) {
                // Five samples: neighbours background, three-sample plateau.
                std::vector<std::vector<double>> ref(1, std::vector<double>(5, 0.0));
                std::vector<std::vector<double>> in(1, std::vector<double>(5, 0.0));
                std::vector<std::vector<double>> out(1, std::vector<double>(5, 0.0));
                ref[0] = {polarity * rail * 0.2, polarity * rail * 2.4,
                    polarity * rail * 1.7, polarity * rail * 2.9, polarity * rail * 0.2};
                in[0] = {polarity * rail * 0.2, polarity * rail * 4.0,
                    polarity * rail * 5.0, polarity * rail * 4.5, polarity * rail * 0.2};
                out[0] = {polarity * rail * 0.2, polarity * rail, polarity * rail,
                    polarity * rail, polarity * rail * 0.2};
                const auto without = evaluate_clipping_audit(in, out);
                const auto with = evaluate_clipping_audit(in, out, &ref);
                if (without.introduced_runs <= 0 || without.suspicious_runs <= 0 ||
                    without.reconstruction_runs != 0)
                    f3_suspicious_ok = false;
                if (with.introduced_runs <= 0 || with.reference_clipping_runs <= 0 ||
                    with.reconstruction_runs != 0)
                    f3_reference_clipping_ok = false;
            }
        }
        // Partially overlapping preexisting plateau: input constant at the
        // output value only on part of the run -> suspicious, not preexisting.
        {
            std::vector<std::vector<double>> in(1, std::vector<double>(8, 0.0));
            std::vector<std::vector<double>> out(1, std::vector<double>(8, 0.0));
            in[0] = {0.1, 0.3, 1.0, 1.0, 0.3, 0.3, 0.1, 0.0};
            out[0] = {0.1, 0.3, 1.0, 1.0, 1.0, 1.0, 0.1, 0.0};
            const auto r = evaluate_clipping_audit(in, out);
            if (r.introduced_runs <= 0 || r.suspicious_runs <= 0)
                f3_partial_overlap_ok = false;
        }
        // Ambiguous reference (neither constant-match nor one-sided saturation)
        // and tolerance: constant reference within tolerance is reconstruction.
        {
            std::vector<std::vector<double>> in(1, std::vector<double>(7, 0.2));
            std::vector<std::vector<double>> out(1, std::vector<double>(7, 0.2));
            std::vector<std::vector<double>> ref(1, std::vector<double>(7, 0.2));
            in[0][2] = 0.9; in[0][3] = -0.4;
            out[0][2] = 0.2; out[0][3] = 0.2;
            const auto recon = evaluate_clipping_audit(in, out, &ref);
            if (recon.introduced_runs != 0 || recon.reconstruction_runs <= 0)
                f3_ambiguous_ok = false;
            // Constant reference differing beyond tolerance: ambiguous/new.
            ref[0][2] = 0.1; ref[0][3] = 0.1;
            const auto diff = evaluate_clipping_audit(in, out, &ref);
            if (diff.introduced_runs <= 0 || diff.ambiguous_runs <= 0)
                f3_ambiguous_ok = false;
            // Variable reference straddling the plateau: ambiguous.
            for (std::size_t i = 2; i < 4; ++i) ref[0][i] = (i == 2 ? 0.3 : 0.1);
            const auto straddle = evaluate_clipping_audit(in, out, &ref);
            if (straddle.introduced_runs <= 0 || straddle.ambiguous_runs <= 0)
                f3_ambiguous_ok = false;
            // Near-equal but not bitwise constant is not a flat plateau.
            std::vector<std::vector<double>> nearb(1, {0.1, 0.5, 0.4, 0.1});
            std::vector<std::vector<double>> neara(1,
                {0.1, 0.2, std::nextafter(0.2, 1.0), 0.1});
            std::vector<std::vector<double>> nearr_ref(1, {0.1, 0.2, 0.2, 0.1});
            const auto nearr = evaluate_clipping_audit(nearb, neara, &nearr_ref);
            if (nearr.introduced_runs != 0)
                f3_ambiguous_ok = false;
        }
        add("edge_clipping_f3_reference_clipping_not_exonerated", f3_reference_clipping_ok,
            f3_reference_clipping_ok ? "variable clean beyond rail + saturated rail plateau is reference clipping"
                                     : "F3 counterexample exonerated hard clipping");
        add("edge_clipping_f3_no_reference_suspicious_not_reconstruction", f3_suspicious_ok,
            f3_suspicious_ok ? "background-proximate new plateau is suspicious/introduced without reference"
                             : "background proximity exonerated plateau");
        add("edge_clipping_f3_partial_overlap_suspicious", f3_partial_overlap_ok,
            f3_partial_overlap_ok ? "partially overlapping plateau classified suspicious"
                                  : "partial overlap hidden");
        add("edge_clipping_f3_ambiguous_tolerance", f3_ambiguous_ok,
            f3_ambiguous_ok ? "reference-confirmed constant reconstruction/ambiguous/tolerance classified"
                            : "ambiguous/tolerance classification failed");
        add("edge_clipping_declip_restoration_not_introduced", restoration_ok,
            restoration_ok ? "six rates mono/stereo restoration above +1 is not clipping (separate over-unity diagnostic)"
                           : "legitimate restoration misclassified");
        add("edge_clipping_dc_shift_plateau_not_introduced", dc_shift_ok,
            dc_shift_ok ? "DC shift of existing clipped plateau creates no new flat-top run"
                        : "DC shift misclassified as introduced clipping");
        add("edge_clipping_new_flat_plateau_detected", new_plateau_ok,
            new_plateau_ok ? "new flat-top equal-sample runs detected at all rates/channels"
                           : "new clipping was masked");
        add("edge_clipping_preexisting_plateau_shortening_not_introduced", retained_ok,
            retained_ok ? "shortened preexisting plateau not counted as introduced" : "preexisting plateau misclassified");
        add("edge_clipping_zero_plateau_not_clipping", zero_ok,
            zero_ok ? "zero/silence equal runs are not clipping" : "zero plateau misclassified");
        add("edge_clipping_low_amplitude_plateau_detected", low_amp_ok,
            low_amp_ok ? "low-amplitude new plateaus below former 25% gate detected"
                       : "low-amplitude plateau hidden");
        add("edge_clipping_heterogeneous_channel_peaks_detected", hetero_ok,
            hetero_ok ? "channel-heterogeneous peaks still detect tiny new plateau"
                      : "heterogeneous channel plateau hidden");
        add("edge_clipping_preexisting_unchanged_classified", preexisting_ok,
            preexisting_ok ? "unchanged preexisting plateaus classified separately from new"
                           : "preexisting plateau misclassified");
        add("edge_clipping_background_reconstruction_not_introduced", reconstruction_ok,
            reconstruction_ok ? "legitimate background reconstruction not counted as new plateau"
                              : "background reconstruction misclassified");
    }
    {
        bool tp_ok = true;
        bool tp_refusal_ok = true;
        for (double rate : kRates) {
            for (int channels : {1, 2}) {
                const std::size_t n = 4096U;
                Pcm pcm; pcm.fs = rate;
                pcm.ch.assign(static_cast<std::size_t>(channels), std::vector<double>(n, 0.0));
                const double two_pi = 6.283185307179586476925286766559;
                for (int ch = 0; ch < channels; ++ch)
                    for (std::size_t i = 0; i < n; ++i)
                        pcm.ch[static_cast<std::size_t>(ch)][i] =
                            0.5 * std::sin(two_pi * (rate / 4.0) * static_cast<double>(i) / rate +
                                           0.78539816339744830962);
                double sample_peak = 0.0;
                for (const auto& p : pcm.ch) for (double v : p) sample_peak = std::max(sample_peak, std::abs(v));
                const auto tp = bridge_true_peak(pcm);
                if (!tp.ok || !(tp.linear_peak > sample_peak * 1.20) ||
                    !std::isfinite(tp.linear_peak) || !tp.has_db || !std::isfinite(tp.db_tp))
                    tp_ok = false;
            }
        }
        Pcm nan; nan.fs = 48000.0;
        nan.ch.assign(1, std::vector<double>(256, 0.0));
        nan.ch[0][17] = std::numeric_limits<double>::quiet_NaN();
        tp_refusal_ok = !bridge_true_peak(nan).ok;
        add("edge_true_peak_distinct_from_sample_peak_six_rates", tp_ok,
            tp_ok ? "M16 4x true peak measured separately (sample peak != true peak) at six rates mono/stereo"
                  : "true peak unavailable or confused with sample peak");
        add("edge_true_peak_nonfinite_refused", tp_refusal_ok,
            tp_refusal_ok ? "nonfinite PCM refused" : "nonfinite PCM accepted");
    }
    return out;
}

FamilySplitMetrics summarize(const EvalBundle& b, const std::string& family, const std::string& split) {
    FamilySplitMetrics m;
    m.family = family; m.split = split;
    double imp_sum = 0.0;
    for (const auto& ev : b.evaluations) {
        if (!ev.c || ev.c->family != family || ev.c->split != split) continue;
        ++m.cases;
        if (ev.c->defect_present) ++m.defect_cases; else ++m.clean_cases;
        m.screening_tp += ev.screening_tp ? 1 : 0;
        m.screening_fp += ev.screening_fp ? 1 : 0;
        m.screening_tn += ev.screening_tn ? 1 : 0;
        m.screening_fn += ev.screening_fn ? 1 : 0;
        m.repair_tp += ev.repair_tp ? 1 : 0;
        m.repair_fp += ev.repair_fp ? 1 : 0;
        m.repair_tn += ev.repair_tn ? 1 : 0;
        m.repair_fn += ev.repair_fn ? 1 : 0;
        if (ev.c->repair_expected) ++m.repair_expected_cases;
        if (ev.decision == Decision::RepairCandidate) {
            ++m.repaired_cases;
            if (ev.changed_samples > 0 && ev.rms_before && ev.rms_after && *ev.rms_after < *ev.rms_before)
                ++m.repair_success_cases;
            if (ev.changed_samples == 0) ++m.repair_declined_cases;
            if (!ev.c->defect_present && !ev.c->clean_ambiguous) ++m.pure_fp_repairs;
            if (ev.rms_before && ev.rms_after && *ev.rms_after > *ev.rms_before) ++m.worsening_cases;
            if (ev.rms_improvement_db) { imp_sum += *ev.rms_improvement_db; ++m.rms_improvement_count; }
        }
        if (ev.status == RowStatus::Pass) ++m.status_pass;
        else if (ev.status == RowStatus::Fail) ++m.status_fail;
        else if (ev.status == RowStatus::Bypass) ++m.status_bypass;
        m.event_expected += ev.event_expected;
        m.event_matched += ev.event_matched;
        m.event_fp += ev.event_fp;
    }
    if (m.rms_improvement_count > 0)
        m.mean_rms_improvement_db = imp_sum / static_cast<double>(m.rms_improvement_count);
    return m;
}

double ratio_or_na(int num, int den) { return den > 0 ? static_cast<double>(num) / den : -1.0; }

std::string fmt_ratio(int num, int den) {
    if (den <= 0) return "NA";
    return format_num(static_cast<double>(num) / static_cast<double>(den), 6);
}

bool coverage_ok(const EvalBundle& dev, const EvalBundle& cal, const EvalBundle& hold,
    const std::string& mode) {
    std::set<std::string> ids;
    std::size_t total = 0;
    for (const auto* b : {&dev, &cal, &hold}) {
        for (const auto& c : b->cases) {
            if (!ids.insert(c.id).second) return false;
            ++total;
        }
        for (const auto& family : kFamilies) {
            for (double r : kRates) {
                for (int ch : {1, 2}) {
                    if (std::none_of(b->cases.begin(), b->cases.end(), [&](const auto& c) {
                        return c.family == family && c.fs == r && c.channels == ch;
                    })) return false;
                }
            }
        }
    }
    return total == (mode == "standard" ? 426U : 558U);
}

std::string build_report(const Cli& cli, const std::map<std::string, Thresholds>& thresholds,
    const std::string& holdout_sha, const std::vector<CaseEvaluation>& all_evals,
    const std::vector<FamilySplitMetrics>& metrics, const std::vector<EdgeResult>& edges,
    int exit_code, bool mandatory_ok) {
    std::ostringstream os;
    os << "RGS MasterLab — AutoHeal M05 end-to-end algorithmic validation (NON-FQ)\n"
       << "=========================================================================\n"
       << "Baseline SHA: " << RGSML_M05_BASELINE_SHA << "\n"
       << "Mode: " << cli.mode << "  Seed: " << cli.seed << "\n"
       << "Exit code: " << exit_code << " (0=PASS/no violation, 1=algorithmic/invariant failure, 2=infrastructure/mandatory coverage unavailable)\n"
       << "Mandatory coverage satisfied: " << (mandatory_ok ? "YES" : "NO") << "\n"
       << "Holdout frozen manifest SHA-256: " << holdout_sha << "\n"
       << "Status: " << (exit_code == 0 ? "PASS_EXPERIMENTAL_NON_FQ" : exit_code == 1 ? "FAIL_ALGORITHMIC_OR_INVARIANT" : "UNAVAILABLE_OR_INFRASTRUCTURE_ERROR") << "\n"
       << "NON-FQ: no productive admission, no physical listening, no Overtone, no commit/push/PR/CI, no main/FQ.\n\n";

    os << "1. Audit of effective 709 contracts and M05 path\n"
       << "------------------------------------------------\n"
       << "The 709 baseline contains descriptive observations, exact/private reference kernels and guarded\n"
       << "offline review/stage contracts, but no admitted automatic threshold classifier or default for the\n"
       << "seven AutoHeal families. M05 therefore supplies an experimental input-only detector/decision\n"
       << "policy and routes every repair through the real unmodified production primitives. The policy is\n"
       << "NOT production admission and no simplified repair substitute is used.\n"
       << "- Dehum: detector = real observe_dehum_h1 on three disjoint windows + quarter H1 localization;\n"
       << "  decision = persistent narrowband line/prominence/level with pure-line ambiguity cap; parameters =\n"
       << "  DehumSectionPreflight NOTCH list (fundamental + observed harmonics, Q=30) and DehumT1Geometry;\n"
       << "  repairer = dehum_reference_crop (full-history biquad cascade, T1 region ramps); protections =\n"
       << "  structural preflight, finite/rate validation, routing bit-exactness outside channel/region.\n"
       << "- DC Offset: detector = real observe_dc_mean global + block/tail persistence; decision = persistent\n"
       << "  single offset, step sign-flip abstention, short-tail merge/abstain; parameters =\n"
       << "  DcCorrectionParameters + explicit scope; repairer = materialize_stored_dc_window; protections =\n"
       << "  full-source finite preflight, scope identity, block bounds.\n"
       << "- Declip: detector = input equal-run/plateau geometry with quantization-staircase and square/DC\n"
       << "  rejection (M05 correction of M03 25 Hz FP); latent interval supplied by detector hypothesis;\n"
       << "  parameters = DeclipH10Region/evidence rails + explicit Burg/fallback ratios; repairer =\n"
       << "  declip_private_full_region_candidate (CE2/CC2, bilateral Burg, Hermite support/local/LPC-guard\n"
       << "  fallback, CB1/CB2 postfit); protections = Strict evidence/forced prerequisites, impact/CB2 review,\n"
       << "  bit-exact outside selected region/channel.\n"
       << "- Declick/Decrackle: detector = M03 experimental event detector score/events + M05 bounded cluster\n"
       << "  and local-domain policy; parameters = ImpulseReferenceParameters (order=4, min rows/flank,\n"
       << "  max record/component, singleton for Declick, non-singleton for Decrackle) plus explicit local\n"
       << "  non-overlapping domains; repairer = impulse_reference_crop; protection = matrix/geometry caps,\n"
       << "  unselected/other-channel bit-exact, boundary/close-event abstention.\n"
       << "- Denoise/Dehiss: detector = M03 experimental score + M05 quiet-support selection and profile\n"
       << "  flatness validation from real observe_raw_shape/spectral observations; parameters =\n"
       << "  NoiseReferenceGrid window=256, explicit starts/support, gmin=0.1, Dehiss band derived from rate;\n"
       << "  repairer = noise_reference_profile + noise_reference_crop; protections = support validation,\n"
       << "  neutral bitwise identity, finite/cancellation/geometry refusal.\n\n";

    os << "2. Recovered M02/M03 findings and M05 disposition\n"
       << "--------------------------------------------------\n"
       << "- M03 confounders before: clean 50 Hz Dehum score=1, 49 Hz line score=0, clean quantized 25 Hz\n"
       << "  Declip score=0.553125; M02 weak hum worsened -17.97 dB; M02 detected click/crackle abstained\n"
       << "  (full-file domain exceeded matrix_element_cap=131072); Declip high Burg ridge declined most\n"
       << "  regions; M02 noise clean confounders degraded clean input.\n"
       << "- M05 corrections: H1-based Dehum detector searches 48-62 Hz + harmonics with pure-line REVIEW_ONLY\n"
       << "  cap (clean 50 Hz/pure 49 Hz not auto-repaired; 49 Hz harmonic hum accepted); weak/drifting hum\n"
       << "  uses review/abstention thresholds calibrated only on calibration split; DC block persistence\n"
       << "  merges/ignores short final perturbation and detects localized tail scope; Declip rejects\n"
       << "  quantized staircases and supplies detector latent bounds/ridge/fallback; impulse path uses\n"
       << "  local bounded domains to respect production matrix caps; noise path validates input-only quiet\n"
       << "  support/profile flatness and caps tonal/contaminated support at REVIEW_ONLY.\n"
       << "- Residual findings: synthetic corpus is not real music qualification; pure single-line 49/50 Hz\n"
       << "  mains ambiguity is intrinsically unresolvable without external evidence; some hard/weak cases\n"
       << "  intentionally allow abstention and are reported by metrics; no production activation/FQ.\n\n";

    os << "2b. Selected finding witness rows (input-only detector -> real production repair)\\n"
       << "------------------------------------------------------------------------------\n";
    const std::vector<std::string> witness_scenarios{
        "clean_pure_50hz", "hum_49_harm", "hum_weak", "hum_region_local",
        "clean_single_outlier", "offset_short_tail", "offset_short_buffer",
        "clean_quantized_25hz", "clean_quantized_sine", "clean_square",
        "clip_short_plateau", "clip_sym_music", "click_len4", "click_two_separated",
        "clean_percussion", "crackle_dense", "clean_cymbal", "clean_decay_tails",
        "white_med", "colored_med", "low_sine_white", "clean_high_tones", "hf_med"
    };
    os << "split,family,scenario,status,decision,rms_before,rms_after,improvement_dB,notes\\n";
    for (const auto& sc : witness_scenarios) {
        bool found = false;
        for (const auto& ev : all_evals) {
            if (!ev.c || ev.c->scenario != sc) continue;
            if (ev.c->split != "calibration" && ev.c->split != "holdout") continue;
            os << ev.c->split << "," << ev.c->family << "," << ev.c->scenario << ","
               << status_name(ev.status) << "," << decision_name(ev.decision) << ","
               << format_num(ev.rms_before, 7) << "," << format_num(ev.rms_after, 7) << ","
               << format_num(ev.rms_improvement_db, 4) << ","
               << (ev.failure_reason.empty() ? "" : ev.failure_reason) << "\n";
            found = true;
            break;
        }
        (void)found;
    }
    os << "\n";

    os << "3. Corpus and frozen holdout\n"
       << "----------------------------\n"
       << "Deterministic C++17 generators; splits development/calibration/holdout have independent seeds and\n"
       << "family-derived seeds; all six supported rates (44100,48000,88200,96000,176400,192000) and mono/stereo\n"
       << "are covered in every split for every family. Thresholds were calibrated only from the calibration\n"
       << "split; holdout was generated and hashed before evaluation and never used to recalibrate.\n"
       << "Scenarios include clean/music/tonal/chords/harmonics/percussion/dynamics/low levels/silence,\n"
       << "isolated/concomitant/localized defects, short final blocks, quantized/step/numeric confounders.\n\n";

    os << "4. Thresholds (calibration split only)\n"
       << "--------------------------------------\n";
    for (const auto& family : kCoreFamilies) {
        const auto& t = thresholds.at(family);
        os << "- " << family << ": review=" << format_num(t.review, 9)
           << " repair=" << format_num(t.repair, 9) << "\n";
    }
    os << "\n5. Per-family/per-split metrics (separate screening and repair denominators)\n"
       << "------------------------------------------------------------------------------\n"
       << "Screening positive = decision != BYPASS; truth = defect_present or clean_ambiguous.\n"
       << "Repair positive = REPAIR_CANDIDATE; truth = repair_expected. Metrics are never pooled across families.\n"
       << "family,split,cases,defect,clean,sTP,sFP,sTN,sFN,sens,spec,prec,recall,f1,rTP,rFP,rTN,rFN,repaired,repair_success,repair_declined,mean_improve_dB,pass,fail,bypass,event_exp,event_match,event_fp\n";
    for (const auto& m : metrics) {
        const int sp = m.screening_tp + m.screening_fn, sn = m.screening_tn + m.screening_fp;
        const double prec = ratio_or_na(m.screening_tp, m.screening_tp + m.screening_fp);
        const double f1 = (2 * m.screening_tp + m.screening_fp + m.screening_fn) > 0
            ? (2.0 * m.screening_tp) / (2 * m.screening_tp + m.screening_fp + m.screening_fn) : -1.0;
        os << m.family << "," << m.split << "," << m.cases << "," << m.defect_cases << "," << m.clean_cases << ","
           << m.screening_tp << "," << m.screening_fp << "," << m.screening_tn << "," << m.screening_fn << ","
           << fmt_ratio(m.screening_tp, sp) << "," << fmt_ratio(m.screening_tn, sn) << ","
           << (prec < 0 ? "NA" : format_num(prec, 6)) << "," << fmt_ratio(m.screening_tp, sp) << ","
           << (f1 < 0 ? "NA" : format_num(f1, 6)) << ","
           << m.repair_tp << "," << m.repair_fp << "," << m.repair_tn << "," << m.repair_fn << ","
           << m.repaired_cases << "," << m.repair_success_cases << "," << m.repair_declined_cases << ","
           << format_num(m.mean_rms_improvement_db, 6) << ","
           << m.status_pass << "," << m.status_fail << "," << m.status_bypass << ","
           << m.event_expected << "," << m.event_matched << "," << m.event_fp << "\n";
    }

    os << "\n6. Edge, protection and repeatability checks\n"
       << "--------------------------------------------\n";
    for (const auto& e : edges) os << "- " << e.status << " " << e.name << ": " << e.detail << "\n";

    std::size_t case_pass = 0, case_fail = 0, case_bypass = 0;
    std::size_t violations = 0;
    for (const auto& ev : all_evals) {
        if (ev.status == RowStatus::Pass) ++case_pass;
        else if (ev.status == RowStatus::Fail) { ++case_fail; ++violations; }
        else if (ev.status == RowStatus::Bypass) ++case_bypass;
    }
    os << "\nCase statuses: PASS=" << case_pass << " FAIL=" << case_fail << " BYPASS=" << case_bypass
       << " total=" << all_evals.size() << "\n";
    for (const auto& ev : all_evals) {
        if (ev.status == RowStatus::Fail && ev.c) {
            os << "FAIL " << ev.c->id << " decision=" << decision_name(ev.decision)
               << " reason=" << ev.failure_reason << "\n";
        }
    }

    long long intro_cases = 0, intro_samples = 0, intro_runs = 0;
    long long pre_cases = 0, pre_runs = 0, dc_shift_cases = 0, dc_shift_runs = 0;
    long long recon_cases = 0, recon_runs = 0;
    long long susp_cases = 0, susp_runs = 0, amb_cases = 0, amb_runs = 0, refclip_cases = 0, refclip_runs = 0;
    long long over_cases = 0, over_samples = 0;
    long long tp_measured = 0, tp_missing = 0, tp_overshoot_cases = 0;
    double max_sample_b = 0.0, max_sample_a = 0.0, max_tp_b = 0.0, max_tp_a = 0.0;
    double max_tp_db_a = -std::numeric_limits<double>::infinity();
    for (const auto& ev : all_evals) {
        if (ev.clipping_introduced > 0) {
            ++intro_cases;
            intro_samples += ev.clipping_introduced;
            intro_runs += ev.clipping_runs_introduced;
        }
        if (ev.clipping_preexisting_runs > 0) {
            ++pre_cases;
            pre_runs += ev.clipping_preexisting_runs;
        }
        if (ev.clipping_dc_shifted_runs > 0) {
            ++dc_shift_cases;
            dc_shift_runs += ev.clipping_dc_shifted_runs;
        }
        if (ev.clipping_reconstruction_runs > 0) {
            ++recon_cases;
            recon_runs += ev.clipping_reconstruction_runs;
        }
        if (ev.clipping_suspicious_runs > 0) {
            ++susp_cases; susp_runs += ev.clipping_suspicious_runs;
        }
        if (ev.clipping_ambiguous_runs > 0) {
            ++amb_cases; amb_runs += ev.clipping_ambiguous_runs;
        }
        if (ev.clipping_reference_runs > 0) {
            ++refclip_cases; refclip_runs += ev.clipping_reference_runs;
        }
        if (ev.over_unity_added_samples > 0) {
            ++over_cases;
            over_samples += ev.over_unity_added_samples;
        }
        if (ev.peak_before) max_sample_b = std::max(max_sample_b, *ev.peak_before);
        if (ev.peak_after) max_sample_a = std::max(max_sample_a, *ev.peak_after);
        if (ev.true_peak_before && ev.true_peak_after) {
            ++tp_measured;
            max_tp_b = std::max(max_tp_b, *ev.true_peak_before);
            max_tp_a = std::max(max_tp_a, *ev.true_peak_after);
            if (ev.true_peak_db_after) {
                max_tp_db_a = std::max(max_tp_db_a, *ev.true_peak_db_after);
                if (*ev.true_peak_db_after > 0.0) ++tp_overshoot_cases;
            }
        } else if (ev.finite) {
            ++tp_missing;
        }
    }
    os << "\n6b. Clipping audit and sample/true peak separation\n"
       << "---------------------------------------------------\n"
       << "Introduced clipping = new nonzero finite flat-top equal-sample runs (len>=2) in\n"
       << "output not matching a constant input run at the same interval (no relative\n"
       << "amplitude threshold, so low-amplitude and heterogeneous-channel plateaus are\n"
       << "not hidden). Preexisting plateaus and vertically DC-shifted preexisting\n"
       << "plateaus and legitimate background reconstructions are classified separately;\n"
       << "sample amplitude >1.0 used to label declip\n"
       << "restoration is NOT clipping; the legacy over-unity added-sample count remains\n"
       << "reported separately for traceability.\n"
       << "Cases with introduced clipping: " << intro_cases << " (samples=" << intro_samples
       << ", runs=" << intro_runs << ")\n"
       << "Cases with preexisting plateaus: " << pre_cases << " (runs=" << pre_runs << ")\n"
       << "Cases with DC-shifted preexisting plateaus: " << dc_shift_cases
       << " (runs=" << dc_shift_runs << ")\n"
       << "Cases with reference-confirmed constant reconstruction: " << recon_cases
       << " (runs=" << recon_runs << ")\n"
       << "Cases with suspicious new plateaus: " << susp_cases << " (runs=" << susp_runs << ")\n"
       << "Cases with ambiguous new plateaus: " << amb_cases << " (runs=" << amb_runs << ")\n"
       << "Cases with reference-consistent clipping plateaus: " << refclip_cases
       << " (runs=" << refclip_runs << ")\n"
       << "Cases with over-unity added samples (diagnostic, not clipping): " << over_cases
       << " (samples=" << over_samples << ")\n"
       << "True peak measured (production M16 4x FIR, unqualified): " << tp_measured
       << " cases; unavailable: " << tp_missing << "\n"
       << "Max sample peak before/after: " << format_num(max_sample_b, 9) << "/"
       << format_num(max_sample_a, 9) << "\n"
       << "Max true peak before/after (linear): " << format_num(max_tp_b, 9) << "/"
       << format_num(max_tp_a, 9) << "\n"
       << "Max true peak after (dBTP): "
       << (std::isfinite(max_tp_db_a) ? format_num(max_tp_db_a, 6) : std::string("NA"))
       << "; cases with true peak > 0 dBTP: " << tp_overshoot_cases << "\n"
       << "Over-unity, overshoot or introduced-clipping rows (sample peak is not true peak):\n"
       << "case_id,decision,peak_sample_before,peak_sample_after,tp_before_linear,tp_after_linear,"
       << "tp_after_db,clipping_introduced,clipping_runs_introduced,preexisting_runs,"
       << "dc_shifted_runs,reconstruction_runs,suspicious_runs,ambiguous_runs,reference_clipping_runs,over_unity_added\n";
    for (const auto& ev : all_evals) {
        if (!ev.c || (ev.clipping_introduced == 0 && ev.over_unity_added_samples == 0 &&
            (!ev.true_peak_db_after || *ev.true_peak_db_after <= 0.0))) continue;
        os << ev.c->id << "," << decision_name(ev.decision) << ","
           << format_num(ev.peak_before, 9) << "," << format_num(ev.peak_after, 9) << ","
           << format_num(ev.true_peak_before, 9) << "," << format_num(ev.true_peak_after, 9) << ","
           << format_num(ev.true_peak_db_after, 6) << ","
           << ev.clipping_introduced << "," << ev.clipping_runs_introduced << ","
           << ev.clipping_preexisting_runs << "," << ev.clipping_dc_shifted_runs << ","
           << ev.clipping_reconstruction_runs << ","
           << ev.clipping_suspicious_runs << "," << ev.clipping_ambiguous_runs << ","
           << ev.clipping_reference_runs << ","
           << ev.over_unity_added_samples << "\n";
    }

    os << "\n7. Verifications executed vs merely prepared\n"
       << "---------------------------------------------\n"
       << "Executed here (ARM64 Linux): standalone CMake configure/build with Clang, standard and extended\n"
       << "real runs, controlled exit-code checks, patch application check on clean baseline copy, before/after\n"
       << "baseline M02/M03 log capture and M02 metric-definition correction.\n"
       << "Prepared only (NOT executed / declared): Windows MSVC x64 compile and run,\n"
       << "Qt/Product owner integration, productive admission, real-music corpus qualification, physical\n"
       << "listening, cold Windows FQ, CI/promotion/main merge. ARM64 does not certify Windows; synthetic\n"
       << "corpus does not qualify real music. All HOLDs/O2-P1/V2/main/FQ remain unchanged.\n";
    return os.str();
}

} // namespace
} // namespace autoheal_m05

int main(int argc, char** argv) {
    using namespace autoheal_m05;
    Cli cli;
    if (!parse_cli(argc, argv, cli)) {
        std::cerr << "invalid arguments; usage: --mode standard|extended --output-dir DIRECTORY --seed INTEGER\n";
        return 2;
    }
    std::error_code ec;
    std::filesystem::create_directories(cli.output_dir, ec);
    if (ec) {
        std::cerr << "cannot create output directory: " << ec.message() << "\n";
        return 2;
    }
    std::filesystem::path out_dir(cli.output_dir);

    // 1. Build and analyze calibration split, then calibrate only on it.
    const auto calib_cases = build_corpus(cli.mode, cli.seed, "calibration");
    EvalBundle cal;
    cal.cases = calib_cases;
    cal.detections.resize(cal.cases.size());
    for (std::size_t i = 0; i < cal.cases.size(); ++i) {
        if (cal.cases[i].family == "Combined") continue;
        cal.detections[i] = analyze_case(cal.cases[i]);
        sanitize_detection(cal.detections[i]);
    }
    const auto thresholds = calibrate(cal);
    eval_calibration_with_thresholds(cal, thresholds);

    // 2. Development split (not used for threshold selection).
    const auto dev = run_split(cli.mode, cli.seed, "development", thresholds);

    // 3. Freeze holdout manifest before any holdout evaluation/analysis.
    EvalBundle hold;
    hold.cases = build_corpus(cli.mode, cli.seed, "holdout");
    const std::string manifest = holdout_manifest(hold.cases);
    const std::string holdout_sha = bridge_sha256_hex(manifest);
    {
        std::ofstream mf(out_dir / "holdout_manifest.txt", std::ios::binary);
        mf << manifest;
    }
    hold.detections.resize(hold.cases.size());
    hold.evaluations.reserve(hold.cases.size());
    for (std::size_t i = 0; i < hold.cases.size(); ++i) {
        const auto& c = hold.cases[i];
        if (c.family == "Combined") {
            auto ev = evaluate_combined_case(c, thresholds);
            ev.c = &hold.cases[i];
            hold.detections[i] = Detection{};
            hold.evaluations.push_back(std::move(ev));
            continue;
        }
        Detection d = analyze_case(c);
        sanitize_detection(d);
        hold.detections[i] = d;
        auto ev = evaluate_case(c, hold.detections[i], thresholds.at(c.family));
        ev.c = &hold.cases[i];
        hold.evaluations.push_back(std::move(ev));
    }

    // 4. Edge/protection checks.
    std::vector<EdgeResult> edges;
    for (const auto& st : bridge_run_self_tests())
        edges.push_back({st.name, st.pass ? "PASS" : "FAIL", st.detail});
    for (const auto& e : run_policy_edge_tests(thresholds)) edges.push_back(e);

    // 5. Repeatability: evaluate one development witness per family twice.
    for (const auto& family : kFamilies) {
        const M05Case* witness = nullptr;
        for (const auto& c : dev.cases) if (c.family == family) { witness = &c; break; }
        bool ok = witness != nullptr;
        if (ok) {
            try {
                CaseEvaluation a, b;
                if (family == "Combined") {
                    a = evaluate_combined_case(*witness, thresholds);
                    b = evaluate_combined_case(*witness, thresholds);
                } else {
                    const auto d = analyze_case(*witness);
                    a = evaluate_case(*witness, d, thresholds.at(family));
                    b = evaluate_case(*witness, d, thresholds.at(family));
                }
                ok = a.decision == b.decision && a.status == b.status &&
                    a.changed_samples == b.changed_samples &&
                    a.bit_exact_input == b.bit_exact_input &&
                    a.output.ch.size() == b.output.ch.size();
                if (ok) {
                    for (std::size_t ch = 0; ch < a.output.ch.size() && ok; ++ch)
                        for (std::size_t i = 0; i < a.output.ch[ch].size(); ++i)
                            if (bits_of(a.output.ch[ch][i]) != bits_of(b.output.ch[ch][i])) { ok = false; break; }
                }
            } catch (...) { ok = false; }
        }
        edges.push_back({"repeatability_" + family, ok ? "PASS" : "FAIL",
            ok ? "bit-identical decision/output on repeat" : "repeat run differed"});
    }

    // Optional controlled failure injection verifies exit code 1 without
    // disguising any normal case.
    if (const char* env = std::getenv("RGSML_M05_INJECT_CONTROLLED_FAILURE");
        env && env[0] != '\0' && env[0] != '0') {
        edges.push_back({"controlled_failure_injection", "FAIL",
            "test-only injected algorithmic violation for exit-code verification"});
    }

    const bool mandatory_ok = coverage_ok(dev, cal, hold, cli.mode);
    std::vector<CaseEvaluation> all_evals;
    all_evals.reserve(dev.evaluations.size() + cal.evaluations.size() + hold.evaluations.size());
    for (const auto& ev : dev.evaluations) all_evals.push_back(ev);
    for (const auto& ev : cal.evaluations) all_evals.push_back(ev);
    for (const auto& ev : hold.evaluations) all_evals.push_back(ev);

    std::vector<FamilySplitMetrics> metrics;
    for (const auto& family : kFamilies) {
        for (const auto& split : {"development", "calibration", "holdout"}) {
            const auto* b = std::string(split) == "development" ? &dev :
                (std::string(split) == "calibration" ? &cal : &hold);
            metrics.push_back(summarize(*b, family, split));
        }
    }
    std::size_t case_fail = 0;
    for (const auto& ev : all_evals) if (ev.status == RowStatus::Fail) ++case_fail;
    std::size_t edge_fail = 0;
    for (const auto& e : edges) if (e.status != "PASS") ++edge_fail;
    int exit_code = 0;
    if (!mandatory_ok) exit_code = 2;
    else if (case_fail > 0 || edge_fail > 0) exit_code = 1;

    // Write CSV (fixed-width rows built as vectors; no manual comma guessing).
    auto write_row = [](std::ofstream& out, const std::vector<std::string>& f) {
        for (std::size_t i = 0; i < f.size(); ++i) {
            if (i) out << ',';
            out << csv_escape(f[i]);
        }
        out << '\n';
    };
    std::ofstream csv(out_dir / "results.csv", std::ios::binary);
    if (!csv) { std::cerr << "cannot write results.csv\n"; return 2; }
    const std::vector<std::string> header{
        "record_type","case_id","family","split","scenario","status","decision","expected_defect",
        "repair_expected","allow_abstain","clean_ambiguous","seed","sample_rate_hz","channels","frames",
        "duration_s","score","threshold_review","threshold_repair",
        "screening_tp","screening_fp","screening_tn","screening_fn","repair_tp","repair_fp","repair_tn","repair_fn",
        "cases","defect_cases","clean_cases","repair_expected_cases","repaired_cases","repair_success_cases",
        "repair_declined_cases","sensitivity","specificity","precision","recall","f1",
        "event_expected","event_matched","event_fp","event_recall","event_mean_error_ms",
        "rms_error_before","rms_error_after","rms_improvement_db","peak_before","peak_after","clipping_introduced",
        "finite","bit_exact_input","bit_exact_outside","outside_max_abs","changed_samples",
        "method","params","reason","feature_summary","failure_reason","notes",
        "clipping_runs_introduced","over_unity_added_samples",
        "true_peak_before_linear","true_peak_after_linear",
        "true_peak_before_db","true_peak_after_db",
        "clipping_preexisting_runs","clipping_dc_shifted_runs",
        "clipping_reconstruction_runs","clipping_suspicious_runs",
        "clipping_ambiguous_runs","clipping_reference_clipping_runs"};
    write_row(csv, header);
    const auto blank = [](std::size_t n) { return std::vector<std::string>(n, ""); };
    for (const auto& family : kCoreFamilies) {
        const auto& t = thresholds.at(family);
        auto f = blank(header.size());
        f[0] = "threshold"; f[2] = family; f[5] = "PASS";
        f[17] = format_num(t.review, 12); f[18] = format_num(t.repair, 12);
        write_row(csv, f);
    }
    for (const auto& ev : all_evals) {
        const auto* c = ev.c;
        if (!c) continue;
        auto f = blank(header.size());
        f[0] = "case"; f[1] = c->id; f[2] = c->family; f[3] = c->split; f[4] = c->scenario;
        f[5] = status_name(ev.status); f[6] = decision_name(ev.decision);
        f[7] = c->defect_present ? "1" : "0"; f[8] = c->repair_expected ? "1" : "0";
        f[9] = c->allow_abstain ? "1" : "0"; f[10] = c->clean_ambiguous ? "1" : "0";
        f[11] = std::to_string(c->seed);
        f[12] = std::to_string(static_cast<long long>(std::llround(c->fs)));
        f[13] = std::to_string(c->channels);
        f[14] = std::to_string(c->frames()); f[15] = format_num(c->duration_s(), 8);
        f[16] = format_num(ev.detection.score, 12);
        f[17] = format_num(ev.thresholds.review, 12); f[18] = format_num(ev.thresholds.repair, 12);
        f[19] = ev.screening_tp ? "1" : "0"; f[20] = ev.screening_fp ? "1" : "0";
        f[21] = ev.screening_tn ? "1" : "0"; f[22] = ev.screening_fn ? "1" : "0";
        f[23] = ev.repair_tp ? "1" : "0"; f[24] = ev.repair_fp ? "1" : "0";
        f[25] = ev.repair_tn ? "1" : "0"; f[26] = ev.repair_fn ? "1" : "0";
        f[39] = std::to_string(ev.event_expected); f[40] = std::to_string(ev.event_matched);
        f[41] = std::to_string(ev.event_fp); f[42] = ev.event_expected > 0 ? fmt_ratio(ev.event_matched, ev.event_expected) : "";
        f[43] = ev.event_matched > 0 ? format_num(ev.event_mean_error_ms, 8) : "";
        f[44] = format_num(ev.rms_before, 12); f[45] = format_num(ev.rms_after, 12);
        f[46] = format_num(ev.rms_improvement_db, 9); f[47] = format_num(ev.peak_before, 9);
        f[48] = format_num(ev.peak_after, 9); f[49] = std::to_string(ev.clipping_introduced);
        f[50] = ev.finite ? "1" : "0"; f[51] = ev.bit_exact_input ? "1" : "0";
        f[52] = ev.bit_exact_outside ? "1" : "0"; f[53] = format_num(ev.outside_max_abs, 12);
        f[54] = std::to_string(ev.changed_samples);
        f[55] = ev.applied.method; f[56] = ev.applied.params; f[57] = ev.detection.reason;
        f[58] = ev.detection.feature_summary; f[59] = ev.failure_reason; f[60] = ev.notes;
        f[61] = std::to_string(ev.clipping_runs_introduced);
        f[62] = std::to_string(ev.over_unity_added_samples);
        f[63] = format_num(ev.true_peak_before, 12);
        f[64] = format_num(ev.true_peak_after, 12);
        f[65] = format_num(ev.true_peak_db_before, 9);
        f[66] = format_num(ev.true_peak_db_after, 9);
        f[67] = std::to_string(ev.clipping_preexisting_runs);
        f[68] = std::to_string(ev.clipping_dc_shifted_runs);
        f[69] = std::to_string(ev.clipping_reconstruction_runs);
        f[70] = std::to_string(ev.clipping_suspicious_runs);
        f[71] = std::to_string(ev.clipping_ambiguous_runs);
        f[72] = std::to_string(ev.clipping_reference_runs);
        write_row(csv, f);
    }
    for (const auto& m : metrics) {
        const int sp = m.screening_tp + m.screening_fn, sn = m.screening_tn + m.screening_fp;
        const double prec = ratio_or_na(m.screening_tp, m.screening_tp + m.screening_fp);
        const double f1 = (2 * m.screening_tp + m.screening_fp + m.screening_fn) > 0
            ? (2.0 * m.screening_tp) / (2 * m.screening_tp + m.screening_fp + m.screening_fn) : -1.0;
        auto f = blank(header.size());
        f[0] = "summary"; f[2] = m.family; f[3] = m.split; f[4] = "all_cases";
        f[19] = std::to_string(m.screening_tp); f[20] = std::to_string(m.screening_fp);
        f[21] = std::to_string(m.screening_tn); f[22] = std::to_string(m.screening_fn);
        f[23] = std::to_string(m.repair_tp); f[24] = std::to_string(m.repair_fp);
        f[25] = std::to_string(m.repair_tn); f[26] = std::to_string(m.repair_fn);
        f[27] = std::to_string(m.cases); f[28] = std::to_string(m.defect_cases);
        f[29] = std::to_string(m.clean_cases); f[30] = std::to_string(m.repair_expected_cases);
        f[31] = std::to_string(m.repaired_cases); f[32] = std::to_string(m.repair_success_cases);
        f[33] = std::to_string(m.repair_declined_cases);
        f[34] = fmt_ratio(m.screening_tp, sp); f[35] = fmt_ratio(m.screening_tn, sn);
        f[36] = prec < 0 ? "NA" : format_num(prec, 6);
        f[37] = fmt_ratio(m.screening_tp, sp); f[38] = f1 < 0 ? "NA" : format_num(f1, 6);
        f[39] = std::to_string(m.event_expected); f[40] = std::to_string(m.event_matched);
        f[41] = std::to_string(m.event_fp);
        f[42] = m.event_expected > 0 ? fmt_ratio(m.event_matched, m.event_expected) : "";
        f[46] = format_num(m.mean_rms_improvement_db, 6);
        f[60] = "status_pass=" + std::to_string(m.status_pass) + ";status_fail=" + std::to_string(m.status_fail) +
            ";status_bypass=" + std::to_string(m.status_bypass) + ";worsening=" + std::to_string(m.worsening_cases) +
            ";pure_fp_repairs=" + std::to_string(m.pure_fp_repairs);
        write_row(csv, f);
    }
    for (const auto& e : edges) {
        auto f = blank(header.size());
        f[0] = "edge"; f[1] = e.name; f[5] = e.status; f[60] = e.detail;
        write_row(csv, f);
    }
    csv.flush();
    if (!csv) { std::cerr << "results.csv write error\n"; return 2; }

    // Write report.txt.
    {
        std::ofstream rep(out_dir / "report.txt", std::ios::binary);
        if (!rep) { std::cerr << "cannot write report.txt\n"; return 2; }
        rep << build_report(cli, thresholds, holdout_sha, all_evals, metrics, edges, exit_code, mandatory_ok);
        if (!rep) { std::cerr << "report.txt write error\n"; return 2; }
    }

    // Write summary.json.
    {
        std::ofstream js(out_dir / "summary.json", std::ios::binary);
        if (!js) { std::cerr << "cannot write summary.json\n"; return 2; }
        js << "{\n";
        js << "  \"schema\": \"rgs.autoheal.m05.summary.v1\",\n";
        js << "  \"tool\": \"rgsml_autoheal_m05_e2e\",\n";
        js << "  \"baseline_sha\": \"" << RGSML_M05_BASELINE_SHA << "\",\n";
        js << "  \"mode\": \"" << json_escape(cli.mode) << "\",\n";
        js << "  \"seed\": " << cli.seed << ",\n";
        js << "  \"non_fq\": true,\n";
        js << "  \"exit_code\": " << exit_code << ",\n";
        js << "  \"mandatory_coverage_satisfied\": " << (mandatory_ok ? "true" : "false") << ",\n";
        js << "  \"holdout_manifest_sha256\": \"" << holdout_sha << "\",\n";
        long long intro_cases = 0, intro_samples = 0, intro_runs = 0;
        long long pre_cases = 0, pre_runs = 0, dc_shift_cases = 0, dc_shift_runs = 0;
        long long recon_cases = 0, recon_runs = 0;
        long long susp_cases = 0, susp_runs = 0, amb_cases = 0, amb_runs = 0, refclip_cases = 0, refclip_runs = 0;
        long long over_cases = 0, over_samples = 0;
        long long tp_measured = 0, tp_missing = 0, tp_overshoot_cases = 0;
        double max_tp_db_a = -std::numeric_limits<double>::infinity();
        for (const auto& ev : all_evals) {
            if (ev.clipping_introduced > 0) {
                ++intro_cases;
                intro_samples += ev.clipping_introduced;
                intro_runs += ev.clipping_runs_introduced;
            }
            if (ev.clipping_preexisting_runs > 0) {
                ++pre_cases;
                pre_runs += ev.clipping_preexisting_runs;
            }
            if (ev.clipping_dc_shifted_runs > 0) {
                ++dc_shift_cases;
                dc_shift_runs += ev.clipping_dc_shifted_runs;
            }
            if (ev.clipping_reconstruction_runs > 0) {
                ++recon_cases;
                recon_runs += ev.clipping_reconstruction_runs;
            }
            if (ev.clipping_suspicious_runs > 0) { ++susp_cases; susp_runs += ev.clipping_suspicious_runs; }
            if (ev.clipping_ambiguous_runs > 0) { ++amb_cases; amb_runs += ev.clipping_ambiguous_runs; }
            if (ev.clipping_reference_runs > 0) { ++refclip_cases; refclip_runs += ev.clipping_reference_runs; }
            if (ev.over_unity_added_samples > 0) {
                ++over_cases;
                over_samples += ev.over_unity_added_samples;
            }
            if (ev.true_peak_before && ev.true_peak_after) {
                ++tp_measured;
                if (ev.true_peak_db_after) {
                    max_tp_db_a = std::max(max_tp_db_a, *ev.true_peak_db_after);
                    if (*ev.true_peak_db_after > 0.0) ++tp_overshoot_cases;
                }
            } else if (ev.finite) ++tp_missing;
        }
        js << "  \"clipping_audit\": {\"definition\": \"new nonzero finite flat-top equal-sample runs (len>=2) not matching constant input runs at same interval; no relative amplitude gate; preexisting and DC-shifted runs classified separately; amplitude>1 restoration is not clipping\", "
           << "\"cases_with_introduced_clipping\": " << intro_cases
           << ", \"introduced_clipping_samples\": " << intro_samples
           << ", \"introduced_clipping_runs\": " << intro_runs
           << ", \"cases_with_preexisting_plateaus\": " << pre_cases
           << ", \"preexisting_plateau_runs\": " << pre_runs
           << ", \"cases_with_dc_shifted_plateaus\": " << dc_shift_cases
           << ", \"dc_shifted_plateau_runs\": " << dc_shift_runs
           << ", \"cases_with_background_reconstruction\": " << recon_cases
           << ", \"background_reconstruction_runs\": " << recon_runs
           << ", \"cases_with_suspicious_new_plateaus\": " << susp_cases
           << ", \"suspicious_new_plateau_runs\": " << susp_runs
           << ", \"cases_with_ambiguous_new_plateaus\": " << amb_cases
           << ", \"ambiguous_new_plateau_runs\": " << amb_runs
           << ", \"cases_with_reference_clipping_plateaus\": " << refclip_cases
           << ", \"reference_clipping_plateau_runs\": " << refclip_runs
           << ", \"cases_with_over_unity_added\": " << over_cases
           << ", \"over_unity_added_samples\": " << over_samples
           << ", \"true_peak_measured_cases\": " << tp_measured
           << ", \"true_peak_unavailable_cases\": " << tp_missing
           << ", \"true_peak_after_db_max\": " << (std::isfinite(max_tp_db_a) ? format_num(max_tp_db_a, 6) : std::string("null"))
           << ", \"true_peak_overshoot_cases\": " << tp_overshoot_cases
           << ", \"true_peak_note\": \"production M16 4x FIR measurement, unqualified Gate G; sample peak != true peak; all overshoots preserved\"},\n";
        js << "  \"thresholds\": {\n";
        for (std::size_t i = 0; i < kCoreFamilies.size(); ++i) {
            const auto& f = kCoreFamilies[i];
            const auto& t = thresholds.at(f);
            js << "    \"" << f << "\": {\"review\": " << format_num(t.review, 12)
               << ", \"repair\": " << format_num(t.repair, 12) << "}"
               << (i + 1 < kCoreFamilies.size() ? "," : "") << "\n";
        }
        js << "  },\n";
        js << "  \"metrics\": [\n";
        for (std::size_t i = 0; i < metrics.size(); ++i) {
            const auto& m = metrics[i];
            const int sp = m.screening_tp + m.screening_fn, sn = m.screening_tn + m.screening_fp;
            auto num = [&](double v) { return std::isfinite(v) ? format_num(v, 9) : "null"; };
            js << "    {\"family\": \"" << json_escape(m.family) << "\", \"split\": \"" << m.split << "\", "
               << "\"denominators\": {\"cases\": " << m.cases << ", \"defect_cases\": " << m.defect_cases
               << ", \"clean_cases\": " << m.clean_cases << ", \"repair_expected\": " << m.repair_expected_cases << "}, "
               << "\"screening\": {\"tp\": " << m.screening_tp << ", \"fp\": " << m.screening_fp
               << ", \"tn\": " << m.screening_tn << ", \"fn\": " << m.screening_fn
               << ", \"sensitivity\": " << (sp > 0 ? num(static_cast<double>(m.screening_tp) / sp) : "null")
               << ", \"specificity\": " << (sn > 0 ? num(static_cast<double>(m.screening_tn) / sn) : "null")
               << ", \"precision\": " << ((m.screening_tp + m.screening_fp) > 0 ?
                    num(static_cast<double>(m.screening_tp) / (m.screening_tp + m.screening_fp)) : "null")
               << "}, \"repair\": {\"tp\": " << m.repair_tp << ", \"fp\": " << m.repair_fp
               << ", \"tn\": " << m.repair_tn << ", \"fn\": " << m.repair_fn
               << ", \"repaired\": " << m.repaired_cases << ", \"repair_success\": " << m.repair_success_cases
               << ", \"declined\": " << m.repair_declined_cases
               << ", \"mean_improvement_db\": " << num(m.mean_rms_improvement_db)
               << ", \"worsening\": " << m.worsening_cases << ", \"pure_fp_repairs\": " << m.pure_fp_repairs
               << "}, \"events\": {\"expected\": " << m.event_expected << ", \"matched\": " << m.event_matched
               << ", \"fp\": " << m.event_fp << "}, \"status\": {\"pass\": " << m.status_pass
               << ", \"fail\": " << m.status_fail << ", \"bypass\": " << m.status_bypass << "}}"
               << (i + 1 < metrics.size() ? "," : "") << "\n";
        }
        js << "  ],\n";
        js << "  \"edge_checks\": [\n";
        for (std::size_t i = 0; i < edges.size(); ++i) {
            js << "    {\"name\": \"" << json_escape(edges[i].name) << "\", \"status\": \""
               << edges[i].status << "\", \"detail\": \"" << json_escape(edges[i].detail) << "\"}"
               << (i + 1 < edges.size() ? "," : "") << "\n";
        }
        js << "  ],\n";
        js << "  \"failures\": [\n";
        bool first = true;
        for (const auto& ev : all_evals) {
            if (ev.status != RowStatus::Fail || !ev.c) continue;
            if (!first) js << ",\n";
            first = false;
            js << "    {\"case_id\": \"" << json_escape(ev.c->id) << "\", \"decision\": \""
               << decision_name(ev.decision) << "\", \"reason\": \"" << json_escape(ev.failure_reason) << "\"}";
        }
        js << "\n  ],\n";
        js << "  \"limits\": [\n"
           << "    \"NON-FQ experimental validation only; no productive admission\",\n"
           << "    \"Synthetic deterministic corpus does not qualify real music\",\n"
           << "    \"ARM64 Linux execution does not certify Windows MSVC or Qt Product integration\",\n"
           << "    \"No physical listening, cold Windows FQ, main merge or CI promotion performed\",\n"
           << "    \"Pure stationary single-line near 50/60 Hz is intrinsically ambiguous; review-only cap\",\n"
           << "    \"Hard/weak cases marked allow_abstain may abstain; metrics report denominators and decisions\"\n"
           << "  ]\n}\n";
        if (!js) { std::cerr << "summary.json write error\n"; return 2; }
    }

    std::cout << "AutoHeal M05 " << cli.mode << " seed=" << cli.seed
              << " cases=" << all_evals.size() << " exit=" << exit_code
              << " mandatory=" << (mandatory_ok ? "OK" : "UNAVAILABLE")
              << " holdout_sha256=" << holdout_sha << "\n";
    return exit_code;
}
