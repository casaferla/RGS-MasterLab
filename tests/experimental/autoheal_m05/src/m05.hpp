#pragma once
// AutoHeal M05 — standalone experimental E2E corpus, detector/decision/parameter
// policy and validation suite. NON-FQ. Not connected to the Product owner.
#include "bridge.hpp"
#include "../../autoheal_m03/src/common.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace autoheal_m05 {

using autoheal_m03::Rng;
using autoheal_m03::kPi;
using autoheal_m03::clampd;
using autoheal_m03::median;
using autoheal_m03::percentile;
using autoheal_m03::next_power_of_two;

enum class Decision { Bypass, ReviewOnly, RepairCandidate };
enum class RowStatus { Pass, Fail, Bypass, Skip, Unavailable };

const char* decision_name(Decision d) noexcept;
const char* status_name(RowStatus s) noexcept;
const char* decision_token(Decision d) noexcept;
bool decision_parse(const std::string& s, Decision& out) noexcept;

struct EventTruth final {
    double time_s = 0.0; // event center (sample / fs)
    int channel = 0;
    int length = 1;
    double amplitude = 0.0;
};

struct RegionTruth final {
    int channel = 0;
    std::size_t begin = 0, end = 0;
    bool full_channel = false;
};

struct M05Case final {
    std::string id, family, scenario, split;
    std::uint64_t seed = 0;
    double fs = 48000.0;
    int channels = 1;
    std::vector<std::vector<double>> clean;
    std::vector<std::vector<double>> input;
    bool defect_present = false;
    bool repair_expected = false; // auto-repair expected by acceptance
    bool allow_abstain = false;   // defect expected to be screened but abstention is motivated/acceptable
    bool clean_ambiguous = false; // clean confounder where REVIEW_ONLY is acceptable (no repair)
    bool must_not_worsen = true;
    bool localized = false;
    std::vector<EventTruth> events;
    std::vector<RegionTruth> regions;
    std::vector<double> hum_freqs;
    std::array<double, 2> true_offset{0.0, 0.0};
    std::vector<std::string> sequence; // combined-defect stage order
    std::string defect_desc;
    std::string expected_scope; // full, left, right, region, local_tail, ...
    std::string notes;

    std::size_t frames() const noexcept { return input.empty() ? 0U : input[0].size(); }
    double duration_s() const noexcept { return fs > 0.0 ? static_cast<double>(frames()) / fs : 0.0; }
};

// The detector and repair planner receive only signal geometry and samples.
struct PolicyInput final {
    const std::string& family;
    double fs;
    int channels;
    const std::vector<std::vector<double>>& input;
    std::size_t frames() const noexcept { return input.empty() ? 0U : input[0].size(); }
    double duration_s() const noexcept { return fs > 0.0 ? static_cast<double>(frames()) / fs : 0.0; }
};
inline PolicyInput policy_input(const M05Case& c) { return {c.family,c.fs,c.channels,c.input}; }

struct Thresholds final {
    double review = 1.0;
    double repair = 1.0;
};
struct CalibrationSample final {
    const M05Case* c = nullptr;
    double screen_score = 0.0;
    double repair_score = 0.0;
};

struct EventRecordM05 final {
    std::size_t channel = 0;
    std::int64_t begin = 0, end = 0;
    bool selected = false;
    double strength = 0.0;
};

struct Detection final {
    double score = 0.0;
    bool hard_abstain = false;    // policy returns BYPASS regardless of score
    bool review_only_cap = false; // policy caps at REVIEW_ONLY (ambiguous pure line etc.)
    bool repair_constructible = false;
    std::string reason;
    std::string feature_summary;

    // Family-specific parameters produced from input only (no oracle).
    int dehum_routing = 0; // 0 stereo,1 left,2 right
    std::vector<double> dehum_freqs;
    double dehum_q = 30.0;
    std::size_t dehum_region_begin = 0, dehum_region_end = 0;
    std::int64_t dehum_left_ramp = 0, dehum_right_ramp = 0;

    std::vector<double> dc_offsets;
    std::size_t dc_scope_begin = 0, dc_scope_end = 0;

    std::int64_t noise_window = 256;
    std::vector<double> noise_profile;
    std::vector<std::int64_t> noise_starts;
    std::int64_t noise_support_begin = 0, noise_support_end = 0;
    double noise_gmin = 0.1;
    bool noise_has_band = false;
    double noise_band_lo = 0.0, noise_band_hi = 0.0;

    std::vector<EventRecordM05> impulse_records;
    std::vector<ImpulseDomain> impulse_domains;
    bool impulse_singleton = false;
    bool impulse_decrackle = false;

    std::vector<DeclipRegionSpec> declip_regions;
    // Per-region detector-supplied latent interval inputs (parallel to regions)
    std::vector<std::vector<double>> declip_latent_lo;
    std::vector<std::vector<double>> declip_latent_hi;
    std::vector<std::vector<double>> declip_radii;
    std::vector<double> declip_rail;
    std::size_t declip_context_cap = 64;
    std::size_t declip_support_ratio = 2;
    double declip_ridge = 1.0e-4;
    double declip_hermite_peak = 2.0;
    double declip_hermite_energy = 4.0;
    double declip_fallback_peak = 2.0;
    double declip_fallback_energy = 4.0;
};

struct AppliedInfo final {
    bool attempted = false;
    bool production_ok = false;
    bool declined = false;
    std::string error;
    std::string method;
    std::string params;
    std::vector<RegionTruth> allowed_regions; // permitted modifications
    bool allowed_all_channels = false;
    std::size_t declip_repaired = 0, declip_declined = 0;
    std::array<int, 4> declip_routes{{0, 0, 0, 0}};
    std::size_t impulse_selected = 0;
    bool impulse_rejected = false;
};

struct ClippingAuditMetrics final {
    long long introduced_samples = 0;
    long long introduced_runs = 0;
    long long preexisting_samples = 0;
    long long preexisting_runs = 0;
    long long dc_shifted_samples = 0;
    long long dc_shifted_runs = 0;
    long long reconstruction_samples = 0;
    long long reconstruction_runs = 0;
    long long suspicious_samples = 0;
    long long suspicious_runs = 0;
    long long ambiguous_samples = 0;
    long long ambiguous_runs = 0;
    long long reference_clipping_samples = 0;
    long long reference_clipping_runs = 0;
    long long over_unity_added_samples = 0;
};

struct CaseEvaluation final {
    const M05Case* c = nullptr;
    Decision expected_max_decision = Decision::Bypass;
    Decision decision = Decision::Bypass;
    RowStatus status = RowStatus::Fail;
    Detection detection;
    Thresholds thresholds;
    Pcm output;
    AppliedInfo applied;
    bool finite = false;
    bool bit_exact_input = false;
    bool bit_exact_outside = true;
    double outside_max_abs = 0.0;
    std::size_t changed_samples = 0;
    std::optional<double> rms_before, rms_after, rms_improvement_db;
    std::optional<double> peak_before, peak_after; // sample peaks, not true peak
    std::optional<double> true_peak_before, true_peak_after; // linear 4x TP
    std::optional<double> true_peak_db_before, true_peak_db_after;
    long long clipping_introduced = 0; // samples in new flat-top runs, not amplitude>1
    long long clipping_runs_introduced = 0;
    long long clipping_preexisting_runs = 0;
    long long clipping_dc_shifted_runs = 0;
    long long clipping_reconstruction_runs = 0;
    long long clipping_suspicious_runs = 0;
    long long clipping_ambiguous_runs = 0;
    long long clipping_reference_runs = 0;
    long long over_unity_added_samples = 0; // legacy diagnostic, never clipping by itself
    int event_expected = 0, event_matched = 0, event_fp = 0;
    double event_mean_error_ms = 0.0;
    double event_recall = 0.0;
    bool screening_tp = false, screening_fp = false, screening_tn = false, screening_fn = false;
    bool repair_tp = false, repair_fp = false, repair_tn = false, repair_fn = false;
    std::string failure_reason;
    std::string notes;
    double elapsed_ms = 0.0;
};

// corpus.cpp
std::vector<M05Case> build_corpus(const std::string& mode, std::uint64_t seed,
    const std::string& split);
std::uint64_t stable_fnv1a_64(const std::string& s) noexcept;
std::string holdout_manifest(const std::vector<M05Case>& holdout);

// policies.cpp
Detection analyze_case(const PolicyInput& c);
inline Detection analyze_case(const M05Case& c) { return analyze_case(policy_input(c)); }
void apply_repair(const PolicyInput& c, const Detection& d, AppliedInfo& info, Pcm& output);
inline void apply_repair(const M05Case& c, const Detection& d, AppliedInfo& info, Pcm& output) { apply_repair(policy_input(c),d,info,output); }
Thresholds calibrate_thresholds(const std::string& family,
    const std::vector<CalibrationSample>& scored);
Decision decide_with_thresholds(const Detection& d, const Thresholds& t);

// Shared clipping audit: introduced flat-top clipping only, separate from
// amplitude>1 restoration and sample/true peak reporting.
ClippingAuditMetrics evaluate_clipping_audit(
    const std::vector<std::vector<double>>& before,
    const std::vector<std::vector<double>>& after,
    const std::vector<std::vector<double>>* reference = nullptr);

// evaluation.cpp
CaseEvaluation evaluate_case(const M05Case& c, const Detection& d, const Thresholds& t);
CaseEvaluation evaluate_combined_case(const M05Case& c,
    const std::map<std::string, Thresholds>& thresholds);
std::vector<RegionTruth> merge_regions(std::vector<RegionTruth> in);
std::string csv_escape(const std::string& s);
std::string json_escape(const std::string& s);
std::string format_num(const std::optional<double>& v, int precision = 9);
std::string format_num(double v, int precision = 9);

struct SummaryCounts final {
    int total = 0, pass = 0, fail = 0, bypass = 0, skip = 0, unavailable = 0;
};
struct FamilySplitMetrics final {
    std::string family, split;
    int cases = 0, defect_cases = 0, clean_cases = 0;
    int screening_tp = 0, screening_fp = 0, screening_tn = 0, screening_fn = 0;
    int repair_tp = 0, repair_fp = 0, repair_tn = 0, repair_fn = 0;
    int repair_expected_cases = 0, repaired_cases = 0, repair_success_cases = 0;
    int repair_declined_cases = 0;
    int status_pass = 0, status_fail = 0, status_bypass = 0;
    double mean_rms_improvement_db = 0.0;
    int rms_improvement_count = 0;
    int event_expected = 0, event_matched = 0, event_fp = 0;
    int pure_fp_repairs = 0;
    int worsening_cases = 0;
};
struct EdgeResult final {
    std::string name, status, detail;
};
struct EdgeCheck {
    std::vector<EdgeResult> results;
    bool all_pass = true;
};

} // namespace autoheal_m05
