// RGS MasterLab - AutoHeal M03 experimental detector validation suite.
// Standalone C++17. No productive source modification, no repair algorithm,
// no FQ claim. Baseline policies are calibrated surrogate adapters around
// the repository's real descriptive primitives; candidates are independent
// experimental algorithms defined under tests/experimental/autoheal_m03/.

#include "common.hpp"
#include "generators.hpp"
#include "baseline.hpp"
#include "candidates.hpp"
#include "metrics.hpp"

#include <chrono>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace autoheal_m03;

std::string fmt_num(double v, int precision = 10) {
    if (!std::isfinite(v)) return "";
    std::ostringstream os;
    os << std::setprecision(precision) << v;
    return os.str();
}

std::string csv_escape(const std::string& s) {
    if (s.find_first_of(",\"\n") == std::string::npos) return s;
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\"\"";
        else out += c;
    }
    out += '"';
    return out;
}

class Csv final {
public:
    explicit Csv(const std::string& path) : out_(path) {
        if (!out_) throw std::runtime_error("cannot open CSV output: " + path);
        out_ << "record_type,split,detector,method,scenario,case_id,sample_rate,channels,"
                "duration_s,level,truth,decision,score,review_threshold,repair_threshold,"
                "tp,tn,fp,fn,sensitivity,specificity,precision,f1,accuracy,"
                "review_fp,repair_fp,review_tp,repair_tp,invalid,"
                "localization_applicable,localization_expected,localization_matched,"
                "localization_recall,localization_mean_error_ms,"
                "processing_us,processing_us_total,note\n";
    }
    void row(const std::vector<std::string>& fields) {
        for (std::size_t i = 0; i < fields.size(); ++i) {
            if (i) out_ << ',';
            out_ << csv_escape(fields[i]);
        }
        out_ << '\n';
    }
private:
    std::ofstream out_;
};

struct SuiteEval {
    std::vector<Case> cases;
    std::vector<std::array<ScoreResult, kDetectorCount>> baseline;
    std::vector<std::array<ScoreResult, kDetectorCount>> candidate;
    std::vector<std::array<double, kDetectorCount>> baseline_us;
    std::vector<std::array<double, kDetectorCount>> candidate_us;
};

SuiteEval evaluate_suite(std::vector<Case> cases) {
    SuiteEval ev;
    ev.cases = std::move(cases);
    const auto count = ev.cases.size();
    ev.baseline.resize(count);
    ev.candidate.resize(count);
    ev.baseline_us.resize(count);
    ev.candidate_us.resize(count);
    for (std::size_t ci = 0; ci < count; ++ci) {
        const auto& c = ev.cases[ci];
        for (std::size_t di = 0; di < kDetectorCount; ++di) {
            const auto d = static_cast<Detector>(di);
            auto t0 = std::chrono::steady_clock::now();
            try {
                ev.baseline[ci][di] = baseline_detector(d, c);
            } catch (...) {
                ev.baseline[ci][di] = ScoreResult{false, 0.0, {}};
            }
            auto t1 = std::chrono::steady_clock::now();
            try {
                ev.candidate[ci][di] = candidate_detector(d, c);
            } catch (...) {
                ev.candidate[ci][di] = ScoreResult{false, 0.0, {}};
            }
            auto t2 = std::chrono::steady_clock::now();
            ev.baseline_us[ci][di] = std::chrono::duration<double, std::micro>(t1 - t0).count();
            ev.candidate_us[ci][di] = std::chrono::duration<double, std::micro>(t2 - t1).count();
        }
    }
    return ev;
}

using ThresholdTable = std::array<std::array<Thresholds, 2>, kDetectorCount>;
// method index: 0 = baseline, 1 = candidate.

ThresholdTable calibrate(const SuiteEval& cal) {
    ThresholdTable table{};
    for (std::size_t di = 0; di < kDetectorCount; ++di) {
        const auto d = static_cast<Detector>(di);
        for (int m = 0; m < 2; ++m) {
            std::vector<double> scores;
            std::vector<bool> truth;
            for (std::size_t ci = 0; ci < cal.cases.size(); ++ci) {
                const auto& c = cal.cases[ci];
                if (!c.metrics_eligible) continue;
                const auto& res = (m == 0) ? cal.baseline[ci][di] : cal.candidate[ci][di];
                scores.push_back(res.valid ? res.score : 0.0);
                truth.push_back(c.truth[di]);
            }
            table[di][static_cast<std::size_t>(m)] = select_thresholds(scores, truth);
            std::cout << "threshold " << detector_name(d) << " "
                      << (m == 0 ? "baseline" : "candidate")
                      << " review=" << fmt_num(table[di][static_cast<std::size_t>(m)].review, 12)
                      << " repair=" << fmt_num(table[di][static_cast<std::size_t>(m)].repair, 12)
                      << "\n";
        }
    }
    return table;
}

struct SummaryData {
    Confusion confusion;
    LocalizationAggregate loc;
    double loc_error_ms_sum{0.0};
    double processing_us_total{0.0};
    int cases{0};
};

SummaryData summarize(const SuiteEval& ev, Detector d, int method,
    const ThresholdTable& thresholds) {
    SummaryData s;
    const auto di = static_cast<std::size_t>(d);
    for (std::size_t ci = 0; ci < ev.cases.size(); ++ci) {
        const auto& c = ev.cases[ci];
        if (!c.metrics_eligible) continue;
        const auto& res = (method == 0) ? ev.baseline[ci][di] : ev.candidate[ci][di];
        const double us = (method == 0) ? ev.baseline_us[ci][di] : ev.candidate_us[ci][di];
        s.processing_us_total += us;
        ++s.cases;
        if (!res.valid) {
            ++s.confusion.invalid;
            continue;
        }
        const auto dec = classify(res.score, thresholds[di][static_cast<std::size_t>(method)]);
        const bool pred = decision_flags(dec);
        const bool gt = c.truth[di];
        if (gt && pred) ++s.confusion.tp;
        else if (gt && !pred) ++s.confusion.fn;
        else if (!gt && pred) ++s.confusion.fp;
        else ++s.confusion.tn;
        if (!gt && pred) {
            if (dec == Decision::ReviewOnly) ++s.confusion.review_fp;
            else ++s.confusion.repair_fp;
        }
        if (gt && pred) {
            if (dec == Decision::ReviewOnly) ++s.confusion.review_tp;
            else ++s.confusion.repair_tp;
        }
        const auto loc = evaluate_localization(c, d, res, dec);
        if (loc.applicable) {
            ++s.loc.cases;
            s.loc.expected += static_cast<std::size_t>(loc.expected);
            s.loc.matched += static_cast<std::size_t>(loc.matched);
            s.loc_error_ms_sum += loc.mean_error_ms * static_cast<double>(loc.matched);
        }
    }
    return s;
}

inline bool same_double_bits(double a, double b) noexcept {
    std::uint64_t ua = 0, ub = 0;
    std::memcpy(&ua, &a, sizeof(ua));
    std::memcpy(&ub, &b, sizeof(ub));
    return ua == ub;
}

void emit_summary(Csv& csv, const SummaryData& s, const std::string& split,
    Detector d, int method, const Thresholds& t, const std::string& note) {
    const auto& c = s.confusion;
    const bool loc_app = (d == Detector::Declick || d == Detector::Decrackle) && s.loc.cases > 0;
    const double loc_recall = s.loc.expected > 0
        ? static_cast<double>(s.loc.matched) / static_cast<double>(s.loc.expected) : 0.0;
    const double loc_err = s.loc.matched > 0
        ? s.loc_error_ms_sum / static_cast<double>(s.loc.matched) : 0.0;
    const double mean_us = s.cases > 0 ? s.processing_us_total / static_cast<double>(s.cases) : 0.0;
    csv.row({
        "summary", split, detector_name(d), method == 0 ? "baseline" : "candidate",
        "all_cases", "", "", "", "", "", "", "", "",
        fmt_num(t.review, 12), fmt_num(t.repair, 12),
        std::to_string(c.tp), std::to_string(c.tn), std::to_string(c.fp), std::to_string(c.fn),
        fmt_num(c.sensitivity()), fmt_num(c.specificity()), fmt_num(c.precision()),
        fmt_num(c.f1()), fmt_num(c.accuracy()),
        std::to_string(c.review_fp), std::to_string(c.repair_fp),
        std::to_string(c.review_tp), std::to_string(c.repair_tp), std::to_string(c.invalid),
        loc_app ? "1" : "0", std::to_string(s.loc.expected), std::to_string(s.loc.matched),
        loc_app ? fmt_num(loc_recall) : "", loc_app ? fmt_num(loc_err) : "",
        fmt_num(mean_us, 8), fmt_num(s.processing_us_total, 8), note
    });
}

bool run_edge_tests(const ThresholdTable& thresholds, Csv& csv) {
    bool all_robust = true;
    std::vector<Case> edges;
    auto add = [&](const std::string& name, int fs, int ch,
        std::vector<std::vector<double>> pcm) {
        edges.push_back(make_edge_case(name, fs, ch, std::move(pcm)));
    };
    add("empty_mono", 48000, 1, {std::vector<double>{}});
    add("zero_silence_1s", 48000, 1, {std::vector<double>(48000, 0.0)});
    add("one_sample", 48000, 1, {std::vector<double>{0.25}});
    add("two_samples", 48000, 1, {std::vector<double>{0.25, -0.25}});
    add("three_samples", 48000, 1, {std::vector<double>{0.1, 0.5, 0.1}});
    {
        Rng rng(777ULL);
        std::vector<double> short64(64);
        for (double& v : short64) v = 0.2 * rng.gaussian();
        add("short_64_frames", 48000, 1, {std::move(short64)});
    }
    {
        std::vector<double> a(48000), b(48000);
        for (std::size_t i = 0; i < 48000; ++i) {
            const double t = static_cast<double>(i) / 48000.0;
            a[i] = 0.2 * std::sin(2.0 * 3.14159265358979323846 * 440.0 * t);
            b[i] = 0.15 * std::sin(2.0 * 3.14159265358979323846 * 660.0 * t);
        }
        {
            auto bad = a;
            bad[24000] = std::numeric_limits<double>::quiet_NaN();
            add("nonfinite_nan", 48000, 2, {std::move(bad), b});
        }
        {
            auto bad = a;
            bad[100] = std::numeric_limits<double>::infinity();
            add("nonfinite_pos_inf", 48000, 2, {std::move(bad), b});
        }
        {
            auto bad = a;
            bad[47000] = -std::numeric_limits<double>::infinity();
            add("nonfinite_neg_inf", 48000, 2, {std::move(bad), b});
        }
        {
            auto huge = a;
            for (double& v : huge) v = 1e300;
            add("extreme_finite_1e300", 48000, 2, {std::move(huge), b});
        }
        add("constant_dc_0p05", 48000, 2, {std::vector<double>(48000, 0.05),
            std::vector<double>(48000, 0.05)});
    }
    // Mixed non-edge case for determinism verification.
    Case deterministic;
    {
        std::vector<Case> suite = build_suite("test", 424242ULL);
        for (auto& c : suite) {
            if (c.scenario == "concomitant_multi") { deterministic = c; break; }
        }
    }
    if (deterministic.channels_pcm.empty()) return false;

    for (const auto& ec : edges) {
        for (std::size_t di = 0; di < kDetectorCount; ++di) {
            const auto d = static_cast<Detector>(di);
            for (int m = 0; m < 2; ++m) {
                ScoreResult res;
                double us = 0.0;
                try {
                    auto t0 = std::chrono::steady_clock::now();
                    res = (m == 0) ? baseline_detector(d, ec) : candidate_detector(d, ec);
                    auto t1 = std::chrono::steady_clock::now();
                    us = std::chrono::duration<double, std::micro>(t1 - t0).count();
                } catch (...) {
                    res = ScoreResult{false, 0.0, {}};
                    all_robust = false;
                }
                if (std::isnan(res.score) || std::isinf(res.score)) {
                    all_robust = false;
                    res.valid = false;
                    res.score = 0.0;
                }
                const auto dec = classify(res.score, thresholds[di][static_cast<std::size_t>(m)]);
                const bool expects_refusal = ec.id.rfind("nonfinite", 0) == 0 ||
                    ec.id == "empty_mono" || ec.id == "extreme_finite_1e300";
                if (expects_refusal && res.valid) {
                    // Baseline DC legitimately measures finite extreme values;
                    // candidates intentionally refuse out-of-domain extremes.
                    // Record rather than fail robustness on the real observation path.
                }
                std::string note = ec.id;
                if (expects_refusal && !res.valid) note += ";graceful_refusal";
                if (ec.id == "zero_silence_1s" && dec == Decision::Bypass) note += ";clean_bypass";
                // Robustness invariants: malformed/nonfinite/empty/out-of-domain
                // candidates must refuse; zero silence must BYPASS everywhere.
                if (m == 1 && expects_refusal && res.valid) all_robust = false;
                if (ec.id == "zero_silence_1s" && dec != Decision::Bypass) all_robust = false;
                if ((ec.id.rfind("nonfinite", 0) == 0 || ec.id == "empty_mono") && res.valid)
                    all_robust = false;
                std::vector<std::string> fields(37);
                fields[0] = "edge";
                fields[1] = "edge";
                fields[2] = detector_name(d);
                fields[3] = m == 0 ? "baseline" : "candidate";
                fields[4] = ec.id;
                fields[6] = std::to_string(ec.sample_rate);
                fields[7] = std::to_string(ec.channels);
                fields[8] = fmt_num(ec.duration_s);
                fields[9] = "edge";
                fields[11] = decision_name(dec);
                fields[12] = fmt_num(res.score, 12);
                fields[13] = fmt_num(thresholds[di][static_cast<std::size_t>(m)].review, 12);
                fields[14] = fmt_num(thresholds[di][static_cast<std::size_t>(m)].repair, 12);
                fields[28] = res.valid ? "0" : "1";
                fields[34] = fmt_num(us, 8);
                fields[35] = fmt_num(us, 8);
                fields[36] = note;
                csv.row(fields);
            }
        }
    }

    // Determinism: same input twice -> identical score and event counts.
    for (std::size_t di = 0; di < kDetectorCount; ++di) {
        const auto d = static_cast<Detector>(di);
        ScoreResult a, b;
        try {
            a = candidate_detector(d, deterministic);
            b = candidate_detector(d, deterministic);
        } catch (...) {
            all_robust = false;
        }
        const bool same = same_double_bits(a.score, b.score) &&
            a.events.size() == b.events.size() && a.valid == b.valid;
        if (!same) all_robust = false;
        std::vector<std::string> fields(37);
        fields[0] = "edge";
        fields[1] = "edge";
        fields[2] = detector_name(d);
        fields[3] = "candidate";
        fields[4] = "determinism_repeat";
        fields[9] = "edge";
        fields[12] = fmt_num(a.score, 12);
        fields[28] = a.valid ? "0" : "1";
        fields[34] = "0";
        fields[35] = "0";
        fields[36] = same ? "deterministic_bit_equal" : "NONDETERMINISTIC";
        csv.row(fields);
    }
    return all_robust;
}

} // namespace

int main(int argc, char** argv) {
    try {
        std::string csv_path = "AUTOHEAL_M03_RESULTS.csv";
        for (int i = 1; i < argc; ++i) {
            if (std::string(argv[i]) == "--csv" && i + 1 < argc) {
                csv_path = argv[++i];
            }
        }
        std::cout << "AutoHeal M03 experimental detector suite (NON-FQ)\n";
        const auto calib_cases = build_suite("calibration", 0x1234abcdULL);
        const auto test_cases = build_suite("test", 0x9876fedcULL);
        std::cout << "calibration cases=" << calib_cases.size()
                  << " test cases=" << test_cases.size() << "\n";
        auto calib = evaluate_suite(calib_cases);
        const auto thresholds = calibrate(calib);
        auto test = evaluate_suite(test_cases);

        Csv csv(csv_path);

        // Threshold records.
        for (std::size_t di = 0; di < kDetectorCount; ++di) {
            const auto d = static_cast<Detector>(di);
            for (int m = 0; m < 2; ++m) {
                const auto& t = thresholds[di][static_cast<std::size_t>(m)];
                csv.row({
                    "threshold", "calibration", detector_name(d),
                    m == 0 ? "baseline" : "candidate", "calibrated_policy", "",
                    "", "", "", "", "", "", "",
                    fmt_num(t.review, 12), fmt_num(t.repair, 12),
                    "", "", "", "", "", "", "", "", "", "", "", "", "", "",
                    "", "", "", "", "", "", "",
                    "selected_on_calibration_only"
                });
            }
        }

        const auto emit_cases = [&](const SuiteEval& ev, const std::string& split) {
            for (std::size_t ci = 0; ci < ev.cases.size(); ++ci) {
                const auto& c = ev.cases[ci];
                if (!c.metrics_eligible) continue;
                for (std::size_t di = 0; di < kDetectorCount; ++di) {
                    const auto d = static_cast<Detector>(di);
                    for (int m = 0; m < 2; ++m) {
                        const auto& res = (m == 0) ? ev.baseline[ci][di] : ev.candidate[ci][di];
                        const double us = (m == 0) ? ev.baseline_us[ci][di] : ev.candidate_us[ci][di];
                        const auto& t = thresholds[di][static_cast<std::size_t>(m)];
                        const auto dec = res.valid ? classify(res.score, t) : Decision::Bypass;
                        const bool pred = decision_flags(dec);
                        const bool gt = c.truth[di];
                        const bool correct = res.valid && (pred == gt);
                        const auto loc = res.valid ? evaluate_localization(c, d, res, dec) : CaseLocalization{};
                        const auto& tt = thresholds[di][static_cast<std::size_t>(m)];
                        std::string note;
                        if (!res.valid) note = "invalid_input_refused";
                        else if (dec == Decision::ReviewOnly && !gt) note = "false_review_only";
                        else if (dec == Decision::RepairCandidate && !gt) note = "false_repair_candidate";
                        else if (dec == Decision::RepairCandidate && gt) note = "true_repair_candidate";
                        csv.row({
                            "case", split, detector_name(d), m == 0 ? "baseline" : "candidate",
                            c.scenario, c.id, std::to_string(c.sample_rate),
                            std::to_string(c.channels), fmt_num(c.duration_s, 4), c.level,
                            gt ? "1" : "0", decision_name(dec),
                            fmt_num(res.score, 12), fmt_num(tt.review, 12),
                            fmt_num(tt.repair, 12),
                            "", "", "", "",
                            "", "", "", "",
                            correct ? "1" : "0",
                            "", "", "", "", res.valid ? "0" : "1",
                            loc.applicable ? "1" : "0",
                            loc.applicable ? std::to_string(loc.expected) : "",
                            loc.applicable ? std::to_string(loc.matched) : "",
                            loc.applicable ? fmt_num(loc.recall) : "",
                            loc.applicable ? fmt_num(loc.mean_error_ms) : "",
                            fmt_num(us, 8), "", note
                        });
                    }
                }
            }
        };
        emit_cases(calib, "calibration");
        emit_cases(test, "test");

        // Summary records.
        for (int m = 0; m < 2; ++m) {
            for (std::size_t di = 0; di < kDetectorCount; ++di) {
                const auto d = static_cast<Detector>(di);
                const auto cal_sum = summarize(calib, d, m, thresholds);
                const auto test_sum = summarize(test, d, m, thresholds);
                emit_summary(csv, cal_sum, "calibration", d, m,
                    thresholds[di][static_cast<std::size_t>(m)], "calibration_in_sample");
                emit_summary(csv, test_sum, "test", d, m,
                    thresholds[di][static_cast<std::size_t>(m)], "held_out_test");
            }
        }

        const bool edges_ok = run_edge_tests(thresholds, csv);

        std::cout << "\nHeld-out test summary (binary positive = REVIEW_ONLY or REPAIR_CANDIDATE)\n";
        std::cout << std::left << std::setw(10) << "Detector" << std::setw(10) << "Method"
                  << std::setw(5) << "TP" << std::setw(5) << "TN"
                  << std::setw(5) << "FP" << std::setw(5) << "FN"
                  << std::setw(9) << "Sens" << std::setw(9) << "Spec"
                  << std::setw(9) << "Prec" << std::setw(9) << "F1"
                  << "RepairFP/LocRec/ErrMs\n";
        for (std::size_t di = 0; di < kDetectorCount; ++di) {
            const auto d = static_cast<Detector>(di);
            for (int m = 0; m < 2; ++m) {
                const auto s = summarize(test, d, m, thresholds);
                const auto& c = s.confusion;
                const double loc_recall = s.loc.expected > 0
                    ? static_cast<double>(s.loc.matched) / static_cast<double>(s.loc.expected) : 0.0;
                const double loc_err = s.loc.matched > 0
                    ? s.loc_error_ms_sum / static_cast<double>(s.loc.matched) : 0.0;
                std::cout << std::left << std::setw(10) << detector_name(d)
                          << std::setw(10) << (m == 0 ? "baseline" : "candidate")
                          << std::setw(5) << c.tp << std::setw(5) << c.tn
                          << std::setw(5) << c.fp << std::setw(5) << c.fn
                          << std::setw(9) << std::fixed << std::setprecision(3) << c.sensitivity()
                          << std::setw(9) << c.specificity()
                          << std::setw(9) << c.precision()
                          << std::setw(9) << c.f1()
                          << c.repair_fp << "/" << std::fixed << std::setprecision(3) << loc_recall
                          << "/" << std::setprecision(3) << loc_err << "\n";
            }
        }
        std::cout << "edge_robustness=" << (edges_ok ? "PASS" : "FAIL")
                  << " csv=" << csv_path << "\n";
        return edges_ok ? 0 : 2;
    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << "\n";
        return 1;
    }
}
