// Clipping metrics and the sample/true peak distinction are documented in
// the shared non-FQ audit header used by both M02 and M05.
#include "m05.hpp"
#include "../../autoheal_common/clip_audit.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace autoheal_m05 {

ClippingAuditMetrics evaluate_clipping_audit(
    const std::vector<std::vector<double>>& before,
    const std::vector<std::vector<double>>& after,
    const std::vector<std::vector<double>>* reference) {
    const auto r = rgsml::autoheal_experimental::clip_audit::evaluate(before, after, reference);
    return ClippingAuditMetrics{r.introduced_samples, r.introduced_runs,
        r.preexisting_samples, r.preexisting_runs, r.dc_shifted_samples,
        r.dc_shifted_runs, r.reconstruction_samples, r.reconstruction_runs,
        r.suspicious_samples, r.suspicious_runs, r.ambiguous_samples, r.ambiguous_runs,
        r.reference_clipping_samples, r.reference_clipping_runs,
        r.over_unity_added_samples};
}

} // namespace autoheal_m05

namespace autoheal_m05 {
namespace {

std::uint64_t bits_of(double v) noexcept {
    std::uint64_t u = 0;
    std::memcpy(&u, &v, sizeof(u));
    return u;
}
bool bit_equal(double a, double b) noexcept { return bits_of(a) == bits_of(b); }

bool all_finite(const std::vector<std::vector<double>>& planes) {
    for (const auto& p : planes) for (double v : p) if (!std::isfinite(v)) return false;
    return true;
}

std::optional<double> rms_diff(const std::vector<std::vector<double>>& a,
    const std::vector<std::vector<double>>& b, bool& defined) {
    defined = false;
    if (a.size() != b.size() || a.empty() || a[0].size() != b[0].size()) return std::nullopt;
    double ss = 0.0;
    std::size_t count = 0;
    for (std::size_t ch = 0; ch < a.size(); ++ch) {
        for (std::size_t i = 0; i < a[ch].size(); ++i) {
            const double d = a[ch][i] - b[ch][i];
            if (!std::isfinite(d)) return std::nullopt;
            ss += d * d;
            ++count;
        }
    }
    if (count == 0) return std::nullopt;
    const double v = std::sqrt(ss / static_cast<double>(count));
    if (!std::isfinite(v)) return std::nullopt;
    defined = true;
    return v;
}

std::optional<double> to_db(double v) {
    if (!std::isfinite(v) || !(v > 0.0)) return std::nullopt;
    const double d = 20.0 * std::log10(v);
    return std::isfinite(d) ? std::optional<double>(d) : std::nullopt;
}

bool within_regions(std::size_t ch, std::size_t frame, const std::vector<RegionTruth>& regions) {
    for (const auto& r : regions) {
        if ((r.channel == static_cast<int>(ch) || r.channel == -1) &&
            frame >= r.begin && frame < r.end) return true;
    }
    return false;
}

} // namespace

std::vector<RegionTruth> merge_regions(std::vector<RegionTruth> in) {
    std::sort(in.begin(), in.end(), [](const RegionTruth& a, const RegionTruth& b) {
        return a.channel != b.channel ? a.channel < b.channel : a.begin < b.begin;
    });
    std::vector<RegionTruth> out;
    for (const auto& r : in) {
        if (r.begin >= r.end) continue;
        if (!out.empty() && out.back().channel == r.channel && r.begin <= out.back().end) {
            out.back().end = std::max(out.back().end, r.end);
            out.back().full_channel = out.back().full_channel && r.full_channel;
        } else out.push_back(r);
    }
    return out;
}

std::string csv_escape(const std::string& s) {
    if (s.find_first_of(",\"\n\r") == std::string::npos) return s;
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\"\"";
        else out += c;
    }
    out += '"';
    return out;
}

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8U);
    for (const unsigned char c : s) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20U) {
                std::ostringstream os;
                os << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c);
                out += os.str();
            } else out += static_cast<char>(c);
        }
    }
    return out;
}

std::string format_num(const std::optional<double>& v, int precision) {
    if (!v || !std::isfinite(*v)) return "NA";
    std::ostringstream os;
    os << std::setprecision(precision) << *v;
    return os.str();
}

std::string format_num(double v, int precision) {
    if (!std::isfinite(v)) return "NA";
    std::ostringstream os;
    os << std::setprecision(precision) << v;
    return os.str();
}

namespace {

CaseEvaluation finalize_evaluation(const M05Case& c, const Detection& d, const Thresholds& t,
    Decision decision, AppliedInfo applied, Pcm output, double elapsed_ms) {
    CaseEvaluation ev;
    ev.c = &c;
    ev.decision = decision;
    ev.detection = d;
    ev.thresholds = t;
    ev.applied = std::move(applied);
    ev.output = std::move(output);
    ev.elapsed_ms = elapsed_ms;
    const auto n = c.frames();
    const std::size_t chn = static_cast<std::size_t>(c.channels);
    const bool shape = ev.output.fs == c.fs && chn > 0 &&
        c.input.size() == chn && ev.output.ch.size() == chn &&
        std::all_of(c.input.begin(), c.input.end(), [&](const auto& plane) { return plane.size() == n; }) &&
        std::all_of(ev.output.ch.begin(), ev.output.ch.end(), [&](const auto& plane) { return plane.size() == n; });
    ev.finite = shape && all_finite(ev.output.ch);
    // Bit-exact and changed/outside metrics.
    ev.changed_samples = 0;
    ev.outside_max_abs = 0.0;
    ev.bit_exact_outside = true;
    if (shape) {
        for (std::size_t ch = 0; ch < chn; ++ch) {
            for (std::size_t i = 0; i < n; ++i) {
                const double a = c.input[ch][i];
                const double b = ev.output.ch[ch][i];
                if (bit_equal(a, b)) continue;
                ++ev.changed_samples;
                if (!ev.applied.allowed_all_channels && !within_regions(ch, i, ev.applied.allowed_regions)) {
                    ev.bit_exact_outside = false;
                    ev.outside_max_abs = std::max(ev.outside_max_abs, std::abs(b - a));
                }
            }
        }
    }
    ev.bit_exact_input = shape && ev.changed_samples == 0;
    if (shape) {
        bool before_def = false, after_def = false;
        ev.rms_before = rms_diff(c.input, c.clean, before_def);
        ev.rms_after = rms_diff(ev.output.ch, c.clean, after_def);
        if (ev.rms_before && ev.rms_after) {
            const auto db_before = to_db(*ev.rms_before);
            const auto db_after = to_db(*ev.rms_after);
            if (db_before && db_after && std::isfinite(*db_before - *db_after))
                ev.rms_improvement_db = *db_before - *db_after;
        }
        double pb = 0.0, pa = 0.0;
        for (std::size_t ch = 0; ch < chn; ++ch) {
            for (std::size_t i = 0; i < n; ++i) {
                pb = std::max(pb, std::abs(c.input[ch][i]));
                pa = std::max(pa, std::abs(ev.output.ch[ch][i]));
            }
        }
        ev.peak_before = pb;
        ev.peak_after = pa;
        const auto clipAudit = evaluate_clipping_audit(c.input, ev.output.ch, &c.clean);
        ev.clipping_introduced = clipAudit.introduced_samples;
        ev.clipping_runs_introduced = clipAudit.introduced_runs;
        ev.clipping_preexisting_runs = clipAudit.preexisting_runs;
        ev.clipping_dc_shifted_runs = clipAudit.dc_shifted_runs;
        ev.clipping_reconstruction_runs = clipAudit.reconstruction_runs;
        ev.clipping_suspicious_runs = clipAudit.suspicious_runs;
        ev.clipping_ambiguous_runs = clipAudit.ambiguous_runs;
        ev.clipping_reference_runs = clipAudit.reference_clipping_runs;
        ev.over_unity_added_samples = clipAudit.over_unity_added_samples;
        // True Peak is measured separately with the existing production
        // M16 4x FIR. It is not sample peak and is not Gate G qualified here.
        Pcm beforePcm;
        beforePcm.fs = c.fs;
        beforePcm.ch = c.input;
        const auto tpBefore = bridge_true_peak(beforePcm);
        if (tpBefore.ok) {
            ev.true_peak_before = tpBefore.linear_peak;
            if (tpBefore.has_db) ev.true_peak_db_before = tpBefore.db_tp;
        }
        const auto tpAfter = bridge_true_peak(ev.output);
        if (tpAfter.ok) {
            ev.true_peak_after = tpAfter.linear_peak;
            if (tpAfter.has_db) ev.true_peak_db_after = tpAfter.db_tp;
        }
    } else {
        ev.clipping_introduced = 0;
        ev.clipping_runs_introduced = 0;
        ev.clipping_preexisting_runs = 0;
        ev.clipping_dc_shifted_runs = 0;
        ev.clipping_reconstruction_runs = 0;
        ev.clipping_suspicious_runs = 0;
        ev.clipping_ambiguous_runs = 0;
        ev.clipping_reference_runs = 0;
        ev.over_unity_added_samples = 0;
    }

    // Event-level metrics (Declick / Decrackle).
    if (c.family == "Declick" || c.family == "Decrackle") {
        ev.event_expected = static_cast<int>(c.events.size());
        struct Pred { double t; int ch; };
        std::vector<Pred> preds;
        if (decision != Decision::Bypass) {
            for (const auto& r : d.impulse_records) {
                if (!r.selected) continue;
                const double t = 0.5 * (static_cast<double>(r.begin) + static_cast<double>(r.end - 1)) / c.fs;
                preds.push_back({t, static_cast<int>(r.channel)});
            }
        }
        struct Candidate { int truth; int pred; double err; };
        std::vector<Candidate> matches;
        const double tol = c.family == "Declick" ? 0.005 : 0.015;
        for (std::size_t i = 0; i < c.events.size(); ++i) {
            for (std::size_t j = 0; j < preds.size(); ++j) {
                if (preds[j].ch != c.events[i].channel) continue;
                const double err = std::abs(preds[j].t - c.events[i].time_s);
                if (err <= tol) matches.push_back({static_cast<int>(i), static_cast<int>(j), err});
            }
        }
        std::sort(matches.begin(), matches.end(), [](const Candidate& a, const Candidate& b) {
            return a.err < b.err;
        });
        std::vector<bool> used_t(c.events.size(), false), used_p(preds.size(), false);
        double err_sum = 0.0;
        for (const auto& m : matches) {
            if (used_t[static_cast<std::size_t>(m.truth)] || used_p[static_cast<std::size_t>(m.pred)])
                continue;
            used_t[static_cast<std::size_t>(m.truth)] = used_p[static_cast<std::size_t>(m.pred)] = true;
            ++ev.event_matched;
            err_sum += m.err * 1000.0;
        }
        ev.event_fp = static_cast<int>(preds.size()) - ev.event_matched;
        ev.event_recall = c.events.empty() ? 0.0 :
            static_cast<double>(ev.event_matched) / static_cast<double>(c.events.size());
        if (ev.event_matched > 0) ev.event_mean_error_ms = err_sum / static_cast<double>(ev.event_matched);
    }

    // Confusion metrics (two distinct definitions, never aggregated).
    const bool truth_screen = c.defect_present || c.clean_ambiguous;
    const bool pred_screen = decision != Decision::Bypass;
    ev.screening_tp = truth_screen && pred_screen;
    ev.screening_fn = truth_screen && !pred_screen;
    ev.screening_fp = !truth_screen && pred_screen;
    ev.screening_tn = !truth_screen && !pred_screen;
    const bool repair_changed = decision == Decision::RepairCandidate && shape && ev.finite &&
        ev.changed_samples > 0;
    const bool repair_improved = repair_changed && ev.rms_before && ev.rms_after &&
        *ev.rms_after < *ev.rms_before;
    const bool repair_worsened = repair_changed && ev.rms_before && ev.rms_after &&
        *ev.rms_after >= *ev.rms_before;
    const bool truth_repair = c.repair_expected;
    ev.repair_tp = repair_changed && repair_improved && c.defect_present;
    ev.repair_fp = repair_changed && (!c.defect_present || repair_worsened);
    ev.repair_fn = truth_repair && !ev.repair_tp;
    ev.repair_tn = !ev.repair_tp && !ev.repair_fp;

    bool truth_scope_ok = true;
    std::string truth_scope_why;
    auto changed_outside_truth = [&](int only_channel) {
        for (std::size_t ch = 0; ch < chn; ++ch) {
            if (only_channel >= 0 && static_cast<int>(ch) != only_channel) {
                for (std::size_t i = 0; i < n; ++i)
                    if (!bit_equal(c.input[ch][i], ev.output.ch[ch][i])) return true;
                continue;
            }
        }
        return false;
    };
    if (shape && ev.changed_samples > 0) {
        if (c.expected_scope == "left" && changed_outside_truth(0)) {
            truth_scope_ok = false; truth_scope_why = "ground-truth protected right channel modified";
        } else if (c.expected_scope == "right" && changed_outside_truth(1)) {
            truth_scope_ok = false; truth_scope_why = "ground-truth protected left channel modified";
        }
        if (c.localized && !c.regions.empty()) {
            for (std::size_t ch = 0; ch < chn && truth_scope_ok; ++ch) {
                for (std::size_t i = 0; i < n; ++i) {
                    if (bit_equal(c.input[ch][i], ev.output.ch[ch][i])) continue;
                    if (!within_regions(ch, i, c.regions)) {
                        truth_scope_ok = false;
                        truth_scope_why = "ground-truth localized region outside changed";
                        break;
                    }
                }
            }
        }
        if ((c.family == "Declick" || c.family == "Decrackle")) {
            for (std::size_t ch = 0; ch < chn && truth_scope_ok; ++ch) {
                bool has_event = false;
                std::size_t min_b = n, max_e = 0;
                for (const auto& e : c.events) {
                    if (e.channel != static_cast<int>(ch)) continue;
                    const double centre = e.time_s * c.fs;
                    const double len = static_cast<double>(e.length);
                    const double begin = std::max(0.0, centre - (len > 1.0 ? 0.5 * (len - 1.0) : 0.0) - 1.5);
                    const double end = std::min(static_cast<double>(n), centre +
                        (len > 1.0 ? 0.5 * (len + 1.0) : 1.0) + 1.5);
                    min_b = std::min(min_b, static_cast<std::size_t>(std::floor(begin)));
                    max_e = std::max(max_e, static_cast<std::size_t>(std::ceil(end)));
                    has_event = true;
                }
                for (std::size_t i = 0; i < n; ++i) {
                    if (bit_equal(c.input[ch][i], ev.output.ch[ch][i])) continue;
                    if (!has_event || i < min_b || i >= max_e) {
                        truth_scope_ok = false;
                        truth_scope_why = "impulse modification outside ground-truth event/channel";
                        break;
                    }
                }
            }
        }
    }

    // Status and anti-damage criteria.
    auto fail = [&](const std::string& why) {
        ev.status = RowStatus::Fail;
        ev.failure_reason = why;
    };
    if (!shape) {
        fail("output shape mismatch");
    } else if (!ev.finite) {
        fail("nonfinite output PCM");
    } else if (!truth_scope_ok) {
        fail(truth_scope_why);
    } else if (!ev.bit_exact_outside) {
        fail("modified samples outside allowed scope/channel");
    } else if (decision == Decision::Bypass) {
        if (!ev.bit_exact_input) fail("BYPASS did not preserve input bits");
        else if (c.repair_expected && !c.allow_abstain) fail("required repair missed (BYPASS)");
        else if (!c.defect_present && !c.clean_ambiguous) ev.status = RowStatus::Bypass;
        else ev.status = RowStatus::Pass;
    } else if (decision == Decision::ReviewOnly) {
        if (!ev.bit_exact_input) fail("REVIEW_ONLY changed PCM");
        else if (c.repair_expected && !c.allow_abstain) fail("required repair missed (REVIEW_ONLY)");
        else ev.status = RowStatus::Pass;
    } else { // RepairCandidate
        if (!ev.applied.production_ok) {
            fail("production primitive refused/failed: " + ev.applied.error);
        } else if (ev.changed_samples == 0) {
            if (c.repair_expected && !c.allow_abstain)
                fail("repair decision produced no numeric change (declined/neutral)");
            else if (!c.defect_present && !c.clean_ambiguous) fail("repair decision on clean input produced no-op?");
            else ev.status = RowStatus::Pass;
            ev.notes += "production_declined_or_neutral;";
        } else {
            if (!c.defect_present && !c.clean_ambiguous) {
                fail("false repair modified clean/confounder input");
            } else if (ev.rms_before && ev.rms_after) {
                if (*ev.rms_after > *ev.rms_before + 1e-15) {
                    fail("repair worsened RMS error vs clean reference");
                } else if (c.repair_expected && !(*ev.rms_after < *ev.rms_before)) {
                    fail("required repair did not improve RMS error");
                } else if (c.must_not_worsen && !(*ev.rms_after <= *ev.rms_before)) {
                    fail("repair worsened RMS error");
                } else {
                    ev.status = RowStatus::Pass;
                }
            } else {
                // check_clean zero denominator: before 0 and after >0 impossible valid repair.
                if (!ev.rms_after || !ev.rms_before) fail("RMS metric undefined after repair");
                else ev.status = RowStatus::Pass;
            }
        }
    }
    return ev;
}

} // namespace

// Helper only used in the placeholder above; deliberately absent in real fields.
// (Defined through a small free function to keep CaseEvaluation layout explicit.)
CaseEvaluation evaluate_case(const M05Case& c, const Detection& d, const Thresholds& t) {
    const auto t0 = std::chrono::steady_clock::now();
    const auto decision = decide_with_thresholds(d, t);
    AppliedInfo applied;
    Pcm output;
    if (decision == Decision::RepairCandidate) {
        apply_repair(c, d, applied, output);
    } else {
        output = Pcm{};
        output.fs = c.fs;
        output.ch = c.input;
    }
    const double ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - t0).count();
    return finalize_evaluation(c, d, t, decision, applied, output, ms);
}

CaseEvaluation evaluate_combined_case(const M05Case& c,
    const std::map<std::string, Thresholds>& thresholds) {
    const auto t0 = std::chrono::steady_clock::now();
    M05Case work = c;
    Detection combined_detection;
    combined_detection.score = 0.0;
    combined_detection.repair_constructible = true;
    combined_detection.reason = "combined sequential pipeline";
    AppliedInfo total_applied;
    total_applied.attempted = true;
    total_applied.production_ok = true;
    total_applied.allowed_all_channels = true;
    total_applied.method = "combined:";
    std::ostringstream notes;
    bool any_repair = false;
    bool stage_ok = true;
    for (const auto& stage : c.sequence) {
        auto tit = thresholds.find(stage);
        if (tit == thresholds.end()) { stage_ok = false; notes << stage << ":no_threshold;"; continue; }
        M05Case sub = work;
        sub.family = stage;
        sub.id = c.id + "/" + stage;
        sub.sequence.clear();
        const auto det = analyze_case(sub);
        const auto dec = decide_with_thresholds(det, tit->second);
        combined_detection.score = std::max(combined_detection.score, det.score);
        notes << stage << "=" << decision_name(dec) << "[" << det.reason << "]";
        if (dec == Decision::RepairCandidate) {
            AppliedInfo ai;
            Pcm out;
            apply_repair(sub, det, ai, out);
            notes << "{" << ai.method << ":" << (ai.production_ok ? "ok" : ai.error) << "," << ai.params << "}";
            const bool geometry_ok = out.fs == work.fs && out.ch.size() == work.input.size() &&
                std::all_of(out.ch.begin(), out.ch.end(), [&](const auto& ch) {
                    return ch.size() == work.input.front().size() &&
                        std::all_of(ch.begin(),ch.end(),[](double x){return std::isfinite(x);});
                });
            if (!ai.production_ok || !geometry_ok) stage_ok = false;
            if (ai.production_ok && geometry_ok) {
                work.input = out.ch;
                any_repair = true;
            }
        }
        notes << ";";
    }
    total_applied.production_ok = stage_ok;
    total_applied.error = stage_ok ? "" : "combined stage failure";
    total_applied.params = notes.str();
    total_applied.allowed_all_channels = true;
    const Decision decision = any_repair ? Decision::RepairCandidate : Decision::Bypass;
    Pcm output;
    output.fs = c.fs;
    output.ch = work.input;
    // Run finalize with a synthetic clean/defect truth from the original case,
    // then set combined-specific acceptance rules.
    auto ev = finalize_evaluation(c, combined_detection, Thresholds{}, decision,
        total_applied, output, 0.0);
    ev.notes += total_applied.params;
    // Combined stage status recomputed with its own criterion.
    if (!ev.finite || !ev.bit_exact_outside) ev.status = RowStatus::Fail;
    else if (!stage_ok) { ev.status = RowStatus::Fail; ev.failure_reason = "combined stage infrastructure failure"; }
    else if (!c.defect_present) {
        if (ev.changed_samples == 0) ev.status = RowStatus::Bypass;
        else { ev.status = RowStatus::Fail; ev.failure_reason = "combined clean input modified"; }
    } else if (!any_repair) {
        ev.status = (c.allow_abstain ? RowStatus::Pass : RowStatus::Fail);
        if (!c.allow_abstain) ev.failure_reason = "combined defects not repaired";
    } else if (ev.rms_before && ev.rms_after && *ev.rms_after < *ev.rms_before) {
        ev.status = RowStatus::Pass;
    } else if (c.allow_abstain) {
        ev.status = RowStatus::Pass;
        ev.notes += "combined partial/neutral; abstention allowed;";
    } else {
        ev.status = RowStatus::Fail;
        ev.failure_reason = "combined repair did not improve RMS";
    }
    ev.elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - t0).count();
    return ev;
}

} // namespace autoheal_m05
