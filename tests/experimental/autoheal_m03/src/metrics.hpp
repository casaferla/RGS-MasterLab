#pragma once

#include "common.hpp"

namespace autoheal_m03 {

struct Thresholds {
    double review{1.0};
    double repair{1.0};
};

inline Decision classify(double score, const Thresholds& t) noexcept {
    if (!std::isfinite(score) || score < t.review) return Decision::Bypass;
    if (score < t.repair) return Decision::ReviewOnly;
    return Decision::RepairCandidate;
}

struct Confusion {
    int tp{0}, tn{0}, fp{0}, fn{0};
    int review_fp{0}, repair_fp{0};
    int review_tp{0}, repair_tp{0};
    int invalid{0};
    int total() const noexcept { return tp + tn + fp + fn + invalid; }
    double sensitivity() const noexcept {
        return (tp + fn) > 0 ? static_cast<double>(tp) / static_cast<double>(tp + fn) : 0.0;
    }
    double specificity() const noexcept {
        return (tn + fp) > 0 ? static_cast<double>(tn) / static_cast<double>(tn + fp) : 0.0;
    }
    double precision() const noexcept {
        return (tp + fp) > 0 ? static_cast<double>(tp) / static_cast<double>(tp + fp) : 0.0;
    }
    double f1() const noexcept {
        return (2 * tp + fp + fn) > 0
            ? (2.0 * static_cast<double>(tp)) /
              static_cast<double>(2 * tp + fp + fn)
            : 0.0;
    }
    double accuracy() const noexcept {
        const int denom = tp + tn + fp + fn;
        return denom > 0 ? static_cast<double>(tp + tn) / static_cast<double>(denom) : 0.0;
    }
};

inline Thresholds select_thresholds(const std::vector<double>& scores,
    const std::vector<bool>& truth) {
    Thresholds out;
    std::vector<double> finite_scores;
    finite_scores.reserve(scores.size());
    for (double s : scores) if (std::isfinite(s)) finite_scores.push_back(s);
    if (finite_scores.empty()) return out;
    std::sort(finite_scores.begin(), finite_scores.end());
    finite_scores.erase(std::unique(finite_scores.begin(), finite_scores.end()), finite_scores.end());
    if (finite_scores.size() < 2U) {
        out.review = finite_scores.front();
        out.repair = out.review * 1.1 + 1e-12;
        return out;
    }
    double best_t = finite_scores.back() + 1.0;
    double best_j = -2.0, best_f1 = -1.0, best_margin = -1.0;
    int best_fp = std::numeric_limits<int>::max();
    const auto evaluate = [&](double t) {
        int tp = 0, tn = 0, fp = 0, fn = 0;
        for (std::size_t i = 0; i < scores.size(); ++i) {
            if (!std::isfinite(scores[i])) continue;
            const bool pred = scores[i] >= t;
            const bool gt = truth[i];
            if (gt && pred) ++tp;
            else if (gt && !pred) ++fn;
            else if (!gt && pred) ++fp;
            else ++tn;
        }
        const double tpr = (tp + fn) > 0 ? static_cast<double>(tp) / static_cast<double>(tp + fn) : 0.0;
        const double fpr = (tn + fp) > 0 ? static_cast<double>(fp) / static_cast<double>(tn + fp) : 0.0;
        const double j = tpr - fpr;
        const double f1 = (2 * tp + fp + fn) > 0
            ? (2.0 * static_cast<double>(tp)) / static_cast<double>(2 * tp + fp + fn) : 0.0;
        double margin = std::numeric_limits<double>::max();
        for (double s : finite_scores) margin = std::min(margin, std::abs(s - t));
        const bool better = (j > best_j + 1e-12) ||
            (std::abs(j - best_j) <= 1e-12 && f1 > best_f1 + 1e-12) ||
            (std::abs(j - best_j) <= 1e-12 && std::abs(f1 - best_f1) <= 1e-12 &&
                (fp < best_fp || (fp == best_fp && margin > best_margin + 1e-12)));
        if (better) {
            best_j = j; best_f1 = f1; best_fp = fp; best_margin = margin; best_t = t;
        }
    };
    // Threshold below the minimum (all positive) and above maximum (all negative).
    evaluate(finite_scores.front() - 1.0);
    evaluate(finite_scores.back() + 1.0);
    for (std::size_t i = 1; i < finite_scores.size(); ++i) {
        const double t = 0.5 * (finite_scores[i - 1U] + finite_scores[i]);
        evaluate(t);
    }
    out.review = best_t;
    // Repair threshold is stricter than review and above all calibration
    // negative scores where separable. This protects against false repairs.
    double max_neg = 0.0;
    bool has_neg = false;
    std::vector<double> pos_above;
    for (std::size_t i = 0; i < scores.size(); ++i) {
        if (!std::isfinite(scores[i])) continue;
        if (!truth[i]) {
            max_neg = has_neg ? std::max(max_neg, scores[i]) : scores[i];
            has_neg = true;
        }
    }
    for (std::size_t i = 0; i < scores.size(); ++i) {
        if (std::isfinite(scores[i]) && truth[i] && (!has_neg || scores[i] > max_neg)) {
            pos_above.push_back(scores[i]);
        }
    }
    double repair = out.review * 1.02 + 1e-12;
    if (has_neg) repair = std::max(repair, max_neg * 1.02 + 1e-12);
    if (!pos_above.empty()) {
        const double max_pos = *std::max_element(pos_above.begin(), pos_above.end());
        const double target = std::max(max_neg * 1.02 + 1e-12,
            out.review + 0.25 * std::max(0.0, max_pos - out.review));
        repair = std::max(repair, target);
        if (max_pos > out.review) repair = std::min(repair, max_pos);
    }
    if (repair <= out.review) repair = out.review * 1.02 + 1e-12;
    out.repair = repair;
    return out;
}

struct LocalizationAggregate {
    int cases{0};
    std::size_t expected{0};
    std::size_t matched{0};
    double error_ms_sum{0.0};
};

struct CaseLocalization {
    bool applicable{false};
    int expected{0};
    int matched{0};
    double recall{0.0};
    double mean_error_ms{0.0};
};

inline CaseLocalization evaluate_localization(const Case& c, Detector d,
    const ScoreResult& result, Decision decision) {
    CaseLocalization out;
    if (d != Detector::Declick && d != Detector::Decrackle) return out;
    if (!c.metrics_eligible) return out;
    const auto& expected = c.expected_events[static_cast<std::size_t>(d)];
    if (expected.empty() || !decision_flags(decision)) return out;
    out.applicable = true;
    out.expected = static_cast<int>(expected.size());
    const double tolerance = (d == Detector::Declick) ? 0.005 : 0.015;
    // Unique channel-aware matching; prefer the closest available pair.
    struct Match { std::size_t truth, prediction; double error; };
    std::vector<Match> matches;
    for (std::size_t i = 0; i < expected.size(); ++i)
        for (std::size_t j = 0; j < result.events.size(); ++j) {
            const auto& p = result.events[j];
            if (p.channel != expected[i].channel || p.strength <= 0.0 ||
                !std::isfinite(p.center_s())) continue;
            const double error = std::abs(p.center_s() - expected[i].center_s());
            if (error <= tolerance) matches.push_back({i, j, error});
        }
    std::stable_sort(matches.begin(), matches.end(),
        [](const Match& a, const Match& b) { return a.error < b.error; });
    std::vector<bool> used_truth(expected.size()), used_prediction(result.events.size());
    double error_sum = 0.0;
    int matched = 0;
    for (const auto& m : matches) {
        if (used_truth[m.truth] || used_prediction[m.prediction]) continue;
        used_truth[m.truth] = used_prediction[m.prediction] = true;
        ++matched;
        error_sum += m.error * 1000.0;
    }
    out.matched = matched;
    out.recall = expected.empty() ? 0.0 : static_cast<double>(matched) / static_cast<double>(expected.size());
    out.mean_error_ms = matched > 0 ? error_sum / static_cast<double>(matched) : 0.0;
    return out;
}

} // namespace autoheal_m03
