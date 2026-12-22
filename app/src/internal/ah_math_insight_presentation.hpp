
#pragma once

// AH-02 presentation-only projection for the 80-schema AutoHeal Math Insight
// inventory. No DSP command, audition, repair or admission authority.
// Native owners supply already measured/committed evidence; unsupported,
// unverified, missing, nonfinite or stale evidence is explicitly refused.
#include "ah_math_insight_registry.hpp"
#include "ah_insight_projection.hpp"

#include <cstdio>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace rgsml::app::ah_insight {

enum class InsightState {
    unavailable,
    observation_pending,
    observation_ready,
    detected,
    proposed,
    review_only,
    applied,
    verification,
    bypassed,
    historical,
    review_vetoed,
    review_restored,
    rejected,
    abstained,
    diagnostic_hypothesis,
    diagnostic_simulation,
    contextual
};

[[nodiscard]] inline const char* insight_state_name(InsightState state) noexcept {
    switch (state) {
    case InsightState::unavailable: return "unavailable";
    case InsightState::observation_pending: return "observation_pending";
    case InsightState::observation_ready: return "observation_ready";
    case InsightState::detected: return "detected";
    case InsightState::proposed: return "proposed";
    case InsightState::review_only: return "review_only";
    case InsightState::applied: return "applied";
    case InsightState::verification: return "verification";
    case InsightState::bypassed: return "bypassed";
    case InsightState::historical: return "historical";
    case InsightState::review_vetoed: return "review_vetoed";
    case InsightState::review_restored: return "review_restored";
    case InsightState::rejected: return "rejected";
    case InsightState::abstained: return "abstained";
    case InsightState::diagnostic_hypothesis: return "diagnostic_hypothesis";
    case InsightState::diagnostic_simulation: return "diagnostic_simulation";
    case InsightState::contextual: return "contextual";
    }
    return "unavailable";
}

[[nodiscard]] inline constexpr bool is_repair_applied(InsightState state) noexcept {
    // Only actual committed intervention_applied is an executed repair.
    // review_restored is retained review history, not a new execution.
    return state == InsightState::applied;
}

[[nodiscard]] inline constexpr bool is_observation_state(InsightState state) noexcept {
    return state == InsightState::observation_pending ||
        state == InsightState::observation_ready ||
        state == InsightState::detected ||
        state == InsightState::verification ||
        state == InsightState::diagnostic_hypothesis ||
        state == InsightState::diagnostic_simulation ||
        state == InsightState::contextual;
}

[[nodiscard]] inline constexpr bool is_diagnostic_or_pending(InsightState state) noexcept {
    return is_observation_state(state) || state == InsightState::unavailable;
}

enum class ParameterUnit {
    none,
    normalized_fs,
    hertz,
    fs2_per_hz,
    frames,
    dimensionless,
    percent,
    bits,
    decibel,
    energy,
    count,
    flag
};

[[nodiscard]] inline const char* parameter_unit_name(ParameterUnit unit) noexcept {
    switch (unit) {
    case ParameterUnit::none: return "none";
    case ParameterUnit::normalized_fs: return "FS";
    case ParameterUnit::hertz: return "Hz";
    case ParameterUnit::fs2_per_hz: return "FS^2/Hz";
    case ParameterUnit::frames: return "frames";
    case ParameterUnit::dimensionless: return "1";
    case ParameterUnit::percent: return "%";
    case ParameterUnit::bits: return "bits";
    case ParameterUnit::decibel: return "dB";
    case ParameterUnit::energy: return "2^-2148";
    case ParameterUnit::count: return "count";
    case ParameterUnit::flag: return "flag";
    }
    return "none";
}

struct InsightParameter final {
    std::string name;
    std::string channel;
    double value{};
    ParameterUnit unit{ParameterUnit::none};
    bool finite{};
    bool operator==(const InsightParameter&) const = default;
};

struct InsightInterval final {
    Id first{};
    Id end{}; // half-open source frames
    Id channel_mask{};
    bool operator==(const InsightInterval&) const = default;
};

struct InsightSnapshot final {
    std::string schema_id;
    Mapping mapping; // stable diagram ID and optional intervention ID
    RunKey owner{};
    Id instance{};
    Id revision{};
    InsightState state{InsightState::unavailable};
    bool repair_applied{};
    bool stale{};
    std::optional<InsightInterval> interval;
    std::vector<InsightParameter> parameters;
    std::string source_symbol;
    std::string status;
    bool operator==(const InsightSnapshot&) const = default;
};

[[nodiscard]] inline std::string channel_label(std::size_t channel, std::size_t channels) {
    if (channels == 1) return "C";
    if (channels == 2) return channel == 0 ? "L" : channel == 1 ? "R" : "";
    return {};
}

[[nodiscard]] inline bool valid_interval(const InsightInterval& interval) noexcept {
    return interval.first < interval.end && interval.channel_mask != 0;
}

[[nodiscard]] inline bool finite_parameter(const InsightParameter& p) noexcept {
    return !p.name.empty() && p.finite && std::isfinite(p.value) &&
        p.unit != ParameterUnit::none;
}

struct DiagnosticParameterSpec final {
    const char* name;
    ParameterUnit unit;
};
struct DiagnosticBinding final {
    const char* schema_id;
    InsightState state;
    const char* source_symbol;
    std::array<DiagnosticParameterSpec, 4> parameters;
    std::size_t parameter_count;
};

// All 60 AH-02 IMPLEMENTABLE schemas receive an explicit, typed native
// diagnostic carrier (observation, diagnostic hypothesis or isolated
// diagnostic simulation). None of them is a Product intervention or admits
// applied/published PCM, repair consent, preview or Undo/Redo.
inline constexpr std::array<DiagnosticBinding, 60> kDiagnosticBindings{{
    {"DC-04", InsightState::observation_ready, "dsp::internal::dc_reference_measure",
        {{{"mean_fs", ParameterUnit::normalized_fs}, {"sample_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DC-05", InsightState::observation_ready, "dsp::internal::dc_reference_bias_interval",
        {{{"bias_lower", ParameterUnit::normalized_fs}, {"bias_upper", ParameterUnit::normalized_fs}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DC-06", InsightState::observation_ready, "dsp::internal::dc_reference_bias_interval(DcReferenceBiasState)",
        {{{"bias_lower", ParameterUnit::normalized_fs}, {"bias_upper", ParameterUnit::normalized_fs}, {"zero_compatible", ParameterUnit::flag}, {"", ParameterUnit::none}}}, 3},
    {"DC-07", InsightState::diagnostic_hypothesis, "dsp::internal::dc_ds1_grid",
        {{{"grid_plans", ParameterUnit::count}, {"scope_samples", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DC-08", InsightState::diagnostic_simulation, "dsp::internal::dc_ds_reference",
        {{{"delta_lower", ParameterUnit::energy}, {"delta_upper", ParameterUnit::energy}, {"impact_pass", ParameterUnit::flag}, {"", ParameterUnit::none}}}, 3},
    {"DC-09", InsightState::diagnostic_simulation, "dsp::internal::dc_ds_reference(DcStudyImpactRow)",
        {{{"edit_peak", ParameterUnit::normalized_fs}, {"edit_mean_square", ParameterUnit::energy}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-02", InsightState::observation_ready, "dsp::internal::dehum_reference_conditional_peaks",
        {{{"probe_frequency", ParameterUnit::hertz}, {"probe_amplitude", ParameterUnit::dimensionless}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-03", InsightState::diagnostic_hypothesis, "dsp::internal::dehum_reference_harmonic_intersection",
        {{{"interval_low_hz", ParameterUnit::hertz}, {"interval_high_hz", ParameterUnit::hertz}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-04", InsightState::diagnostic_simulation, "dsp::internal::dehum_reference_configuration_valid",
        {{{"center_hz", ParameterUnit::hertz}, {"q_factor", ParameterUnit::dimensionless}, {"depth_db", ParameterUnit::decibel}, {"", ParameterUnit::none}}}, 3},
    {"DH-05", InsightState::diagnostic_simulation, "dsp::internal::dehum_reference_materialize_group",
        {{{"section_count", ParameterUnit::count}, {"plan_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-06", InsightState::diagnostic_simulation, "dsp::internal::dehum_reference_crop(EqRouting)",
        {{{"routing_code", ParameterUnit::count}, {"channels", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-07", InsightState::diagnostic_simulation, "dsp::internal::dehum_reference_crop(DehumT1Geometry)",
        {{{"region_begin", ParameterUnit::frames}, {"region_end", ParameterUnit::frames}, {"ramp_frames", ParameterUnit::frames}, {"", ParameterUnit::none}}}, 3},
    {"DH-08", InsightState::diagnostic_hypothesis, "dsp::internal::dehum_qo_reference_epsilon/dehum_qo_reference_score_lower",
        {{{"epsilon_upper", ParameterUnit::dimensionless}, {"score_lower", ParameterUnit::dimensionless}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-09", InsightState::diagnostic_hypothesis, "dsp::internal::dehum_reference_compose_he2",
        {{{"series_profiles", ParameterUnit::count}, {"alternative_sets", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-10", InsightState::observation_ready, "dsp::internal::dehum_reference_transfer_bound",
        {{{"transfer_energy", ParameterUnit::energy}, {"transfer_upper", ParameterUnit::energy}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-11", InsightState::diagnostic_hypothesis, "dsp::internal::dehum_reference_disjoint_sets",
        {{{"band_low_hz", ParameterUnit::hertz}, {"band_high_hz", ParameterUnit::hertz}, {"alternative_sets", ParameterUnit::count}, {"", ParameterUnit::none}}}, 3},
    {"DH-12", InsightState::diagnostic_hypothesis, "dsp::internal::dehum_reference_materialize_independent",
        {{{"line_centre_hz", ParameterUnit::hertz}, {"plan_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-13", InsightState::observation_ready, "dsp::internal::dehum_reference_impact",
        {{{"window_peak", ParameterUnit::normalized_fs}, {"window_mean_square", ParameterUnit::energy}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-14", InsightState::diagnostic_hypothesis, "dsp::internal::dehum_reference_bank_count/dehum_reference_bank_ordinals",
        {{{"bank_count", ParameterUnit::count}, {"ordinal_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-15", InsightState::diagnostic_hypothesis, "dsp::internal::dehum_qo_reference_search",
        {{{"winner_upper", ParameterUnit::dimensionless}, {"pruned_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-16", InsightState::observation_ready, "dsp::internal::dehum_reference_search_budget",
        {{{"used_work_units", ParameterUnit::count}, {"cap_work_units", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-17", InsightState::diagnostic_simulation, "dsp::internal::dehum_reference_crop(DF2T)",
        {{{"kernel_output_peak", ParameterUnit::normalized_fs}, {"kernel_sections", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"DH-18", InsightState::diagnostic_simulation, "dsp::internal::dehum_reference_crop(full-origin)",
        {{{"crop_frames", ParameterUnit::frames}, {"full_origin_frames", ParameterUnit::frames}, {"exact_match", ParameterUnit::flag}, {"", ParameterUnit::none}}}, 3},
    {"CL-02", InsightState::observation_ready, "rgsml::dsp::DeclipH10GeometryIndex::context",
        {{{"region_begin", ParameterUnit::frames}, {"region_end", ParameterUnit::frames}, {"context_frames", ParameterUnit::frames}, {"", ParameterUnit::none}}}, 3},
    {"CL-03", InsightState::diagnostic_hypothesis, "dsp::internal::declip_burg_side_reference/declip_burg_predict_reference",
        {{{"coefficient_count", ParameterUnit::count}, {"prediction_frames", ParameterUnit::frames}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"CL-04", InsightState::diagnostic_simulation, "dsp::internal::declip_fusion_reference",
        {{{"fusion_samples", ParameterUnit::frames}, {"fusion_peak", ParameterUnit::normalized_fs}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"CL-05", InsightState::diagnostic_simulation, "dsp::internal::declip_hermite_stage_reference",
        {{{"prediction_frames", ParameterUnit::frames}, {"guard_peak_pass", ParameterUnit::flag}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"CL-06", InsightState::diagnostic_simulation, "dsp::internal::declip_positive_amount_reference",
        {{{"amount_percent", ParameterUnit::percent}, {"blended_peak", ParameterUnit::normalized_fs}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"CL-07", InsightState::observation_ready, "dsp::internal::declip_cc1_reference",
        {{{"envelope_low", ParameterUnit::normalized_fs}, {"envelope_high", ParameterUnit::normalized_fs}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"CL-09", InsightState::diagnostic_simulation, "dsp::internal::declip_cb1_cb2_reference",
        {{{"actual_peak", ParameterUnit::normalized_fs}, {"global_peak", ParameterUnit::normalized_fs}, {"impact_pass", ParameterUnit::flag}, {"", ParameterUnit::none}}}, 3},
    {"CL-10", InsightState::diagnostic_hypothesis, "dsp::internal::declip_burg_centered_reference/declip_burg_side_reference",
        {{{"centered_order", ParameterUnit::count}, {"reflection_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"CL-11", InsightState::observation_ready, "dsp::internal::declip_lpc_raw_guard_reference",
        {{{"prediction_peak", ParameterUnit::normalized_fs}, {"peak_bound", ParameterUnit::normalized_fs}, {"peak_pass", ParameterUnit::flag}, {"", ParameterUnit::none}}}, 3},
    {"CL-12", InsightState::diagnostic_simulation, "dsp::internal::declip_hermite_prediction_reference/declip_hermite_stage_reference",
        {{{"prediction_frames", ParameterUnit::frames}, {"missing_endpoint", ParameterUnit::flag}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"CL-13", InsightState::observation_ready, "dsp::internal::declip_hermite_raw_guard_reference",
        {{{"hermite_peak", ParameterUnit::normalized_fs}, {"energy_pass", ParameterUnit::flag}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"CL-14", InsightState::observation_ready, "dsp::internal::declip_ce1_reference/declip_ce2_native_reference",
        {{{"rail_lower", ParameterUnit::normalized_fs}, {"rail_upper", ParameterUnit::normalized_fs}, {"forced_samples", ParameterUnit::count}, {"", ParameterUnit::none}}}, 3},
    {"CL-15", InsightState::observation_ready, "dsp::internal::declip_cb1_cb2_context_reference",
        {{{"global_edit_peak", ParameterUnit::normalized_fs}, {"component_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-01", InsightState::observation_ready, "dsp::internal::NoiseReferenceGrid::create/noise_reference_profile",
        {{{"window_frames", ParameterUnit::frames}, {"hop_frames", ParameterUnit::frames}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-02", InsightState::diagnostic_hypothesis, "dsp::internal::noise_nb1_plan",
        {{{"planned_profiles", ParameterUnit::count}, {"planned_bins", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-03", InsightState::observation_ready, "dsp::internal::noise_nb1_reference",
        {{{"profile_bins", ParameterUnit::count}, {"profile_sum", ParameterUnit::dimensionless}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-04", InsightState::diagnostic_simulation, "dsp::internal::noise_reference_gain",
        {{{"amplitude_gain", ParameterUnit::dimensionless}, {"bin_energy", ParameterUnit::dimensionless}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-05", InsightState::diagnostic_simulation, "dsp::internal::dehiss_reference_weight",
        {{{"cosine_weight", ParameterUnit::dimensionless}, {"bin_hz", ParameterUnit::hertz}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-06", InsightState::diagnostic_simulation, "dsp::internal::noise_reference_crop",
        {{{"crop_samples", ParameterUnit::frames}, {"changed_samples", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-07", InsightState::observation_ready, "dsp::internal::noise_nb2_energy_reference",
        {{{"energy_lower", ParameterUnit::energy}, {"energy_upper", ParameterUnit::energy}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-08", InsightState::observation_ready, "dsp::internal::noise_nt1_reference",
        {{{"transfer_lower", ParameterUnit::energy}, {"transfer_upper", ParameterUnit::energy}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-09", InsightState::diagnostic_hypothesis, "dsp::internal::noise_nt2_plan",
        {{{"candidate_count", ParameterUnit::count}, {"alpha", ParameterUnit::dimensionless}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-10", InsightState::observation_ready, "dsp::internal::noise_ns1_reference",
        {{{"score_lower", ParameterUnit::energy}, {"score_upper", ParameterUnit::energy}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-11", InsightState::diagnostic_hypothesis, "dsp::internal::noise_ns2_reference",
        {{{"selection_status", ParameterUnit::count}, {"receipt_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-12", InsightState::observation_ready, "dsp::internal::noise_nr1_reference",
        {{{"global_peak", ParameterUnit::normalized_fs}, {"window_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-13", InsightState::observation_ready, "dsp::internal::noise_nr1_reference(M/S)",
        {{{"mid_energy", ParameterUnit::energy}, {"side_energy", ParameterUnit::energy}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-14", InsightState::observation_ready, "dsp::internal::NoiseReferenceGrid::create(canonical jH)",
        {{{"canonical_hop", ParameterUnit::frames}, {"last_grid_index", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"NO-15", InsightState::diagnostic_simulation, "dsp::internal::noise_reference_crop(neutral)",
        {{{"neutral_identity", ParameterUnit::flag}, {"neutral_samples", ParameterUnit::frames}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"IM-02", InsightState::diagnostic_hypothesis, "dsp::internal::impulse_im1_reference/impulse_im2_reference",
        {{{"hypotheses", ParameterUnit::count}, {"alternative_plans", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"IM-03", InsightState::observation_ready, "dsp::internal::impulse_ih2_reference",
        {{{"protected_overlap", ParameterUnit::count}, {"eligible_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"IM-04", InsightState::diagnostic_hypothesis, "dsp::internal::impulse_reference_least_squares",
        {{{"coefficient_count", ParameterUnit::count}, {"rcond", ParameterUnit::dimensionless}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"IM-05", InsightState::observation_ready, "dsp::internal::impulse_reference_components",
        {{{"component_count", ParameterUnit::count}, {"component_span", ParameterUnit::frames}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"IM-06", InsightState::diagnostic_simulation, "dsp::internal::impulse_reference_crop(singleton)",
        {{{"singleton_components", ParameterUnit::count}, {"changed_samples", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"IM-07", InsightState::diagnostic_simulation, "dsp::internal::impulse_reference_crop(joint)",
        {{{"selected_samples", ParameterUnit::count}, {"outside_preserved", ParameterUnit::flag}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"IM-08", InsightState::diagnostic_hypothesis, "dsp::internal::impulse_im1_reference/impulse_im2_records",
        {{{"hypothesis_sets", ParameterUnit::count}, {"expanded_plans", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2},
    {"IM-09", InsightState::observation_ready, "dsp::internal::impulse_is1_reference",
        {{{"score_lower", ParameterUnit::energy}, {"score_upper", ParameterUnit::energy}, {"score_denominator", ParameterUnit::count}}}, 3},
    {"IM-10", InsightState::observation_ready, "dsp::internal::impulse_reference_least_squares(augmented)",
        {{{"augmented_rows", ParameterUnit::count}, {"coefficient_count", ParameterUnit::count}, {"", ParameterUnit::none}, {"", ParameterUnit::none}}}, 2}
}};

[[nodiscard]] inline const DiagnosticBinding* diagnostic_binding(
    std::string_view id) noexcept
{
    for (const auto& binding : kDiagnosticBindings)
        if (binding.schema_id == id) return &binding;
    return nullptr;
}

// AH-03R isolated diagnostic carriers for the four previously BLOCKED
// schemas. They exercise only private reference predicates on explicit
// premises and never activate O2-P1, production consent, playback or a
// productive receipt.
inline constexpr std::array<DiagnosticBinding, 4> kRecoveryDiagnosticBindings{{
    {"DC-10", InsightState::diagnostic_simulation, "dsp::internal::dc_dr1_classify/dc_dr1_stage",
        {{{"route_code", ParameterUnit::count}, {"review_state_code", ParameterUnit::count},
          {"stage_predicate", ParameterUnit::flag}, {"", ParameterUnit::none}}}, 3},
    {"DC-11", InsightState::diagnostic_simulation, "dsp::internal::dc_dr1_pair",
        {{{"crop_frames", ParameterUnit::frames}, {"common_gain", ParameterUnit::dimensionless},
          {"pair_peak", ParameterUnit::normalized_fs}, {"", ParameterUnit::none}}}, 3},
    {"CL-08", InsightState::diagnostic_simulation, "dsp::internal::declip_cc2_prerequisites",
        {{{"context_status", ParameterUnit::count}, {"blocked_stage", ParameterUnit::count},
          {"full_strict", ParameterUnit::flag}, {"", ParameterUnit::none}}}, 3},
    {"CL-16", InsightState::observation_ready, "rgsml::app::ah_insight::diagnostic::declip_frame_budget_reference",
        {{{"effective_frames", ParameterUnit::frames}, {"materialized", ParameterUnit::flag},
          {"rational_floor", ParameterUnit::flag}, {"", ParameterUnit::none}}}, 3}
}};

[[nodiscard]] inline const DiagnosticBinding* recovery_binding(
    std::string_view id) noexcept
{
    for (const auto& binding : kRecoveryDiagnosticBindings)
        if (binding.schema_id == id) return &binding;
    return nullptr;
}

[[nodiscard]] inline const DiagnosticBinding* any_diagnostic_binding(
    std::string_view id) noexcept
{
    if (const auto* b = diagnostic_binding(id)) return b;
    return recovery_binding(id);
}

// AH-03R explicit contextual carriers for DC-03 and CA-01..CA-10. These
// are explanatory contracts (never events, detectors or repairs), carry
// no invented numeric parameters, and are visually available as context
// tied to a real selected owner/interval.
inline constexpr std::array<const char*, 11> kContextualBindingIds{{
    "DC-03", "CA-01", "CA-02", "CA-03", "CA-04", "CA-05",
    "CA-06", "CA-07", "CA-08", "CA-09", "CA-10"
}};

[[nodiscard]] inline bool contextual_binding(std::string_view id) noexcept
{
    for (const auto& candidate : kContextualBindingIds)
        if (std::string_view(candidate) == id) return true;
    return false;
}

[[nodiscard]] inline bool parameter_matches_schema(
    std::string_view schema, const InsightParameter& p) noexcept
{
    if (p.channel.empty()) return false;
    if (schema == "DC-01")
        return p.name == "dc_mean" && p.unit == ParameterUnit::normalized_fs;
    if (schema == "DC-02")
        return p.name == "stored_offset" && p.unit == ParameterUnit::normalized_fs;
    if (schema == "DH-01") {
        if (p.name == "requested_hz" || p.name == "measured_bin_hz")
            return p.unit == ParameterUnit::hertz;
        return p.name == "one_sided_psd" && p.unit == ParameterUnit::fs2_per_hz;
    }
    if (schema == "CL-01") {
        if (p.name == "plateau_value") return p.unit == ParameterUnit::normalized_fs;
        return p.name == "plateau_frames" && p.unit == ParameterUnit::frames;
    }
    if (schema == "IM-01")
        return p.name == "curvature_peak" && p.unit == ParameterUnit::dimensionless;
    if (const auto* diagnostic = any_diagnostic_binding(schema)) {
        for (std::size_t i = 0; i < diagnostic->parameter_count; ++i)
            if (p.name == diagnostic->parameters[i].name &&
                p.unit == diagnostic->parameters[i].unit) return true;
        return false;
    }
    return false;
}

// Verified association definitions. These are the only runtime bindings
// admitted by this presentation layer in AH-02; the remaining schemas stay
// classified and are explicitly refused as live event mappings.
struct VerifiedBinding final {
    const char* schema_id;
    Mapping mapping;
    const char* source_symbol;
    ParameterUnit primary_unit;
    bool observation;
    bool applied;
};

inline constexpr std::array<VerifiedBinding, 5> kVerifiedBindings{{
    {"DC-01", {"DC-01", ""}, "dsp::observe_dc_mean / RpRestorationObservation::from_dc",
        ParameterUnit::normalized_fs, true, false},
    {"DC-02", {"DC-02", "stored-dc"},
        "dsp::materialize_stored_dc_window_cancellable / RpOrdinaryProjectCommit::AppliedDcReceipt",
        ParameterUnit::normalized_fs, false, true},
    {"DH-01", {"DH-01", ""}, "analysis::observe_dehum_h1 / RpDehumH1Projection",
        ParameterUnit::fs2_per_hz, true, false},
    // Read-only descriptive runtime observations of already available RAW
    // shape results. These do NOT execute or claim the private CE1/CE2 or
    // IO1/IO2 reference mathematics; they are observation-only bindings.
    {"CL-01", {"CL-01", ""}, "RpRawShapeObservation::equal_runs",
        ParameterUnit::normalized_fs, true, false},
    {"IM-01", {"IM-01", ""}, "RpRawShapeObservation::curvature_peaks",
        ParameterUnit::dimensionless, true, false}
}};

[[nodiscard]] inline const VerifiedBinding* verified_binding(std::string_view id) noexcept {
    for (const auto& binding : kVerifiedBindings)
        if (binding.schema_id == id) return &binding;
    return nullptr;
}

// Returns an empty string when valid, otherwise a stable rejection reason.
[[nodiscard]] inline std::string validate_snapshot(const InsightSnapshot& snapshot) {
    const auto* schema = find_schema(snapshot.schema_id);
    if (!schema) return "unknown_schema";
    if (snapshot.owner.generation == 0 || snapshot.owner.run == 0)
        return "invalid_owner";
    if (snapshot.state == InsightState::unavailable) {
        if (snapshot.repair_applied) return "unavailable_cannot_be_applied";
        if (!snapshot.parameters.empty()) return "unavailable_parameters";
        return {};
    }
    const auto* binding = verified_binding(snapshot.schema_id);
    const auto* diagnostic = any_diagnostic_binding(snapshot.schema_id);
    const bool contextual = contextual_binding(snapshot.schema_id);
    if (!binding && !diagnostic && !contextual)
        return "unverified_schema";
    if ((binding && schema->classification != SchemaClassification::verified) ||
        (diagnostic && recovery_binding(snapshot.schema_id) != nullptr
            ? schema->classification != SchemaClassification::blocked
            : diagnostic && schema->classification != SchemaClassification::implementable) ||
        (contextual && schema->classification != SchemaClassification::not_applicable))
        return "unverified_schema";
    if (recovery_binding(snapshot.schema_id) && !binding &&
        snapshot.mapping != Mapping{snapshot.schema_id.c_str(), ""})
        return "unverified_schema";
    if (contextual && snapshot.mapping != Mapping{snapshot.schema_id.c_str(), ""})
        return "unverified_schema";
    if (snapshot.mapping != Mapping{snapshot.schema_id.c_str(), ""} &&
        !(binding && snapshot.mapping == binding->mapping))
        return "mapping_mismatch";
    if (snapshot.repair_applied != is_repair_applied(snapshot.state))
        return "repair_state_mismatch";
    if (contextual) {
        if (snapshot.state != InsightState::contextual)
            return "contextual_state_mismatch";
        if (snapshot.repair_applied)
            return "observation_cannot_be_applied";
        if (snapshot.owner.generation == 0 || snapshot.owner.run == 0 ||
            snapshot.instance == 0 || snapshot.revision == 0)
            return "invalid_identity";
        if (!snapshot.parameters.empty()) return "context_parameters_not_applicable";
        if (snapshot.interval && !valid_interval(*snapshot.interval))
            return "invalid_interval";
        return {};
    }
    if (diagnostic) {
        if (snapshot.state == InsightState::applied)
            return "applied_requires_committed_receipt";
        if (snapshot.state != diagnostic->state)
            return "diagnostic_state_mismatch";
        if (snapshot.repair_applied)
            return "observation_cannot_be_applied";
        if (snapshot.owner.generation == 0 || snapshot.owner.run == 0 ||
            snapshot.instance == 0 || snapshot.revision == 0)
            return "invalid_identity";
        if (!snapshot.interval || !valid_interval(*snapshot.interval))
            return "invalid_interval";
        if (snapshot.parameters.empty()) return "missing_parameters";
        std::array<bool, 4> seen{};
        Id seen_channels = 0;
        for (const auto& parameter : snapshot.parameters) {
            if (!finite_parameter(parameter)) return "invalid_parameter";
            if (parameter.channel != "C" && parameter.channel != "L" && parameter.channel != "R")
                return "invalid_channel";
            if (parameter.channel == "C" || parameter.channel == "L") seen_channels |= Id{1};
            else seen_channels |= Id{2};
            bool matched = false;
            for (std::size_t i = 0; i < diagnostic->parameter_count; ++i) {
                if (parameter.name == diagnostic->parameters[i].name) {
                    if (parameter.unit != diagnostic->parameters[i].unit)
                        return "parameter_unit_mismatch";
                    seen[i] = true;
                    matched = true;
                    break;
                }
            }
            if (!matched) return "parameter_unit_mismatch";
        }
        if (seen_channels != snapshot.interval->channel_mask)
            return "channel_mask_mismatch";
        for (std::size_t i = 0; i < diagnostic->parameter_count; ++i)
            if (!seen[i]) return "missing_parameters";
        return {};
    }
    if (snapshot.repair_applied != is_repair_applied(snapshot.state))
        return "repair_state_mismatch";
    if (snapshot.state == InsightState::observation_pending) {
        if (!binding->observation) return "pending_not_observation";
        if (!snapshot.parameters.empty()) return "pending_parameters";
        if (snapshot.interval) return "pending_interval";
        if (snapshot.repair_applied) return "pending_applied";
        return {};
    }
    if (snapshot.state == InsightState::observation_ready ||
        snapshot.state == InsightState::detected ||
        snapshot.state == InsightState::verification) {
        if (!binding->observation) return "observation_mapping_only";
        if (snapshot.repair_applied) return "observation_cannot_be_applied";
    } else if (snapshot.state == InsightState::applied) {
        if (!binding->applied || !snapshot.repair_applied)
            return "applied_requires_committed_receipt";
    } else if (snapshot.state == InsightState::proposed ||
               snapshot.state == InsightState::review_only ||
               snapshot.state == InsightState::bypassed ||
               snapshot.state == InsightState::historical ||
               snapshot.state == InsightState::review_vetoed ||
               snapshot.state == InsightState::review_restored ||
               snapshot.state == InsightState::rejected ||
               snapshot.state == InsightState::abstained) {
        if (snapshot.repair_applied) return "non_applied_state_claims_repair";
    } else {
        return "invalid_state";
    }
    if (!snapshot.interval || !valid_interval(*snapshot.interval))
        return "invalid_interval";
    if (snapshot.parameters.empty()) return "missing_parameters";
    for (const auto& parameter : snapshot.parameters) {
        if (!finite_parameter(parameter)) return "invalid_parameter";
        if (!parameter_matches_schema(snapshot.schema_id, parameter))
            return "parameter_unit_mismatch";
    }
    // Actual channel evidence must agree with the half-open interval mask
    // for every verified association. Channel labels are derived from the
    // native channel count, never arbitrary UI strings.
    Id seen = 0;
    for (const auto& parameter : snapshot.parameters) {
        if (parameter.channel == "C") seen |= Id{1};
        else if (parameter.channel == "L") seen |= Id{1};
        else if (parameter.channel == "R") seen |= Id{2};
        else return "invalid_channel";
    }
    if (seen == 0 || seen != snapshot.interval->channel_mask)
        return "channel_mask_mismatch";
    // Required parameter names/units per mapping (including both values for
    // an observed plateau and no fabricated values in pending/unavailable).
    if (snapshot.schema_id == "CL-01") {
        bool value = false, frames = false;
        for (const auto& p : snapshot.parameters) {
            if (p.name == "plateau_value") value = true;
            if (p.name == "plateau_frames") frames = true;
        }
        if (!value || !frames) return "missing_parameters";
    }
    if (snapshot.schema_id == "DH-01") {
        bool requested = false, measured = false, psd = false;
        for (const auto& p : snapshot.parameters) {
            if (p.name == "requested_hz") requested = true;
            if (p.name == "measured_bin_hz") measured = true;
            if (p.name == "one_sided_psd") psd = true;
        }
        if (!requested || !measured || !psd) return "missing_parameters";
    }
    return {};
}

[[nodiscard]] inline bool is_live(const InsightSnapshot& snapshot) noexcept {
    return !snapshot.stale && validate_snapshot(snapshot).empty();
}

// O1 descriptive observation builder. Pending never fabricates a number.
struct DcObservationInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    bool pending{};
    std::size_t channel_count{};
    std::array<std::optional<double>, 2> means_fs{};
    Id first{};
    Id end{};
};
[[nodiscard]] inline std::optional<InsightSnapshot> make_dc_observation(
    const DcObservationInput& input)
{
    if (input.owner.generation == 0 || input.owner.run == 0 || input.instance == 0)
        return std::nullopt;
    InsightSnapshot snapshot;
    snapshot.schema_id = "DC-01";
    snapshot.mapping = {"DC-01", ""};
    snapshot.owner = input.owner;
    snapshot.instance = input.instance;
    snapshot.revision = input.revision;
    snapshot.source_symbol = "dsp::observe_dc_mean";
    if (input.pending) {
        snapshot.state = InsightState::observation_pending;
        snapshot.status = "DC observation pending - no measurement or correction";
        return validate_snapshot(snapshot).empty() ? std::optional<InsightSnapshot>{std::move(snapshot)}
                                                   : std::nullopt;
    }
    if (input.channel_count != 1 && input.channel_count != 2)
        return std::nullopt;
    if (input.first >= input.end) return std::nullopt;
    std::vector<InsightParameter> parameters;
    Id mask = 0;
    for (std::size_t channel = 0; channel < input.channel_count; ++channel) {
        if (!input.means_fs[channel]) return std::nullopt;
        const double value = *input.means_fs[channel];
        if (!std::isfinite(value)) return std::nullopt;
        mask |= Id{1} << channel;
        parameters.push_back({"dc_mean", channel_label(channel, input.channel_count),
            value, ParameterUnit::normalized_fs, true});
    }
    snapshot.state = InsightState::observation_ready;
    snapshot.status = "O1 observation only - no correction applied";
    snapshot.interval = InsightInterval{input.first, input.end, mask};
    snapshot.parameters = std::move(parameters);
    return validate_snapshot(snapshot).empty() ? std::optional<InsightSnapshot>{std::move(snapshot)}
                                               : std::nullopt;
}

// H1 diagnostic observation builder. Each parameter is an actual measured
// value with explicit units/channel/frame support; no PSD is invented.
struct DehumH1BinInput final {
    double requested_hz{};
    double measured_bin_hz{};
    double one_sided_psd{};
};
struct DehumH1ChannelInput final {
    std::vector<DehumH1BinInput> bins;
};
struct DehumH1ObservationInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    bool pending{};
    std::size_t absolute_begin{};
    std::size_t frame_count{};
    double sample_rate_hz{};
    double bin_spacing_hz{};
    std::vector<DehumH1ChannelInput> channels;
};
[[nodiscard]] inline std::optional<InsightSnapshot> make_dehum_h1_observation(
    const DehumH1ObservationInput& input)
{
    if (input.owner.generation == 0 || input.owner.run == 0 || input.instance == 0)
        return std::nullopt;
    InsightSnapshot snapshot;
    snapshot.schema_id = "DH-01";
    snapshot.mapping = {"DH-01", ""};
    snapshot.owner = input.owner;
    snapshot.instance = input.instance;
    snapshot.revision = input.revision;
    snapshot.source_symbol = "analysis::observe_dehum_h1";
    if (input.pending) {
        snapshot.state = InsightState::observation_pending;
        snapshot.status = "H1 observation pending - no analysis or correction";
        return validate_snapshot(snapshot).empty() ? std::optional<InsightSnapshot>{std::move(snapshot)}
                                                   : std::nullopt;
    }
    if (input.channels.empty() || input.channels.size() > 2 || input.frame_count == 0 ||
        !std::isfinite(input.sample_rate_hz) || input.sample_rate_hz <= 0.0 ||
        !std::isfinite(input.bin_spacing_hz) || input.bin_spacing_hz <= 0.0 ||
        input.absolute_begin > (std::numeric_limits<Id>::max)() - input.frame_count)
        return std::nullopt;
    const auto reference_size = input.channels.front().bins.size();
    if (reference_size == 0) return std::nullopt;
    std::vector<InsightParameter> parameters;
    Id mask = 0;
    for (std::size_t channel = 0; channel < input.channels.size(); ++channel) {
        const auto& bins = input.channels[channel].bins;
        if (bins.size() != reference_size) return std::nullopt;
        mask |= Id{1} << channel;
        const auto label = channel_label(channel, input.channels.size());
        for (std::size_t i = 0; i < bins.size(); ++i) {
            const auto& bin = bins[i];
            if (!std::isfinite(bin.requested_hz) || bin.requested_hz <= 0.0 ||
                !std::isfinite(bin.measured_bin_hz) || bin.measured_bin_hz <= 0.0 ||
                !std::isfinite(bin.one_sided_psd) || bin.one_sided_psd < 0.0)
                return std::nullopt;
            if (channel != 0 && (bin.requested_hz != input.channels[0].bins[i].requested_hz ||
                bin.measured_bin_hz != input.channels[0].bins[i].measured_bin_hz))
                return std::nullopt;
            parameters.push_back({"requested_hz", label, bin.requested_hz,
                ParameterUnit::hertz, true});
            parameters.push_back({"measured_bin_hz", label, bin.measured_bin_hz,
                ParameterUnit::hertz, true});
            parameters.push_back({"one_sided_psd", label, bin.one_sided_psd,
                ParameterUnit::fs2_per_hz, true});
        }
    }
    snapshot.state = InsightState::observation_ready;
    snapshot.status = "H1 observation only - no causal inference or correction";
    snapshot.interval = InsightInterval{static_cast<Id>(input.absolute_begin),
        static_cast<Id>(input.absolute_begin + input.frame_count), mask};
    snapshot.parameters = std::move(parameters);
    return validate_snapshot(snapshot).empty() ? std::optional<InsightSnapshot>{std::move(snapshot)}
                                               : std::nullopt;
}

// DC-02 only from an authenticated committed receipt projection. A caller
// cannot manufacture applied state from an observation or pending input.
struct DcAppliedInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{};
    std::array<double, 2> stored_offset_fs{};
    std::array<bool, 2> changed_samples{};
    Id first{};
    Id end{};
    bool actual_committed_receipt{};
    bool stale{};
};
// Read-only CL-01 observation adapter over the actual RAW equal-run result
// (RpRawShapeObservation::equal_runs). This is not CE1/CE2 conditional rail
// evidence and never claims strict clipping, detection or repair.
struct ShapePlateauObservationInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{};
    std::size_t channel{};
    Id first{};
    Id end{}; // half-open source frames
    double plateau_value_fs{};
    bool stale{};
};
[[nodiscard]] inline std::optional<InsightSnapshot> make_declip_plateau_observation(
    const ShapePlateauObservationInput& input)
{
    constexpr Id max_exact_frames = Id{9007199254740992ULL}; // binary64 integer
    if (input.owner.generation == 0 || input.owner.run == 0 ||
        input.instance == 0 || input.revision == 0 ||
        (input.channel_count != 1 && input.channel_count != 2) ||
        input.channel >= input.channel_count)
        return std::nullopt;
    if (input.first >= input.end) return std::nullopt;
    const auto length = input.end - input.first;
    if (length < 2 || length > max_exact_frames) return std::nullopt;
    if (!std::isfinite(input.plateau_value_fs) || input.plateau_value_fs == 0.0)
        return std::nullopt;
    const auto label = channel_label(input.channel, input.channel_count);
    if (label.empty()) return std::nullopt;
    InsightSnapshot snapshot;
    snapshot.schema_id = "CL-01";
    snapshot.mapping = {"CL-01", ""};
    snapshot.owner = input.owner;
    snapshot.instance = input.instance;
    snapshot.revision = input.revision;
    snapshot.state = InsightState::observation_ready;
    snapshot.stale = input.stale;
    snapshot.interval = InsightInterval{input.first, input.end, Id{1} << input.channel};
    snapshot.parameters = {
        {"plateau_value", label, input.plateau_value_fs, ParameterUnit::normalized_fs, true},
        {"plateau_frames", label, static_cast<double>(length), ParameterUnit::frames, true}
    };
    snapshot.source_symbol = "RpRawShapeObservation::equal_runs";
    snapshot.status = "Observed equal-run plateau only - not strict clipping, rail evidence or repair";
    return validate_snapshot(snapshot).empty()
        ? std::optional<InsightSnapshot>{std::move(snapshot)} : std::nullopt;
}

// Read-only IM-01 observation adapter over the actual normalized curvature
// peak result (RpRawShapeObservation::curvature_peaks). The score is the
// peak-normalized second difference (chord residual) observation only; no
// IO2 compatibility bound, defect mask, causal inference or repair.
struct ShapeCurvatureObservationInput final {
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{};
    std::size_t channel{};
    Id frame{};
    double curvature_peak{};
    bool stale{};
};
[[nodiscard]] inline std::optional<InsightSnapshot> make_impulse_curvature_observation(
    const ShapeCurvatureObservationInput& input)
{
    if (input.owner.generation == 0 || input.owner.run == 0 ||
        input.instance == 0 || input.revision == 0 ||
        (input.channel_count != 1 && input.channel_count != 2) ||
        input.channel >= input.channel_count)
        return std::nullopt;
    if (input.frame >= (std::numeric_limits<Id>::max)()) return std::nullopt;
    if (!std::isfinite(input.curvature_peak) || input.curvature_peak <= 0.0 ||
        input.curvature_peak > 4.0)
        return std::nullopt;
    const auto label = channel_label(input.channel, input.channel_count);
    if (label.empty()) return std::nullopt;
    InsightSnapshot snapshot;
    snapshot.schema_id = "IM-01";
    snapshot.mapping = {"IM-01", ""};
    snapshot.owner = input.owner;
    snapshot.instance = input.instance;
    snapshot.revision = input.revision;
    snapshot.state = InsightState::observation_ready;
    snapshot.stale = input.stale;
    snapshot.interval = InsightInterval{input.frame, input.frame + 1,
        Id{1} << input.channel};
    snapshot.parameters = {
        {"curvature_peak", label, input.curvature_peak, ParameterUnit::dimensionless, true}
    };
    snapshot.source_symbol = "RpRawShapeObservation::curvature_peaks";
    snapshot.status = "Normalized chord-residual curvature observation only - no IO2 bound, defect mask or repair";
    return validate_snapshot(snapshot).empty()
        ? std::optional<InsightSnapshot>{std::move(snapshot)} : std::nullopt;
}

// Common typed diagnostic carrier builder for the 60 IMPLEMENTABLE
// schemas. It accepts only finite measured/computed parameters, a real
// owner/instance/revision identity, half-open interval and channel mask;
// it can never produce applied/repair state.
struct DiagnosticSnapshotInput final {
    std::string schema_id;
    RunKey owner{};
    Id instance{};
    Id revision{};
    std::size_t channel_count{};
    std::size_t channel{};
    Id first{};
    Id end{};
    std::vector<InsightParameter> parameters;
    std::string status;
    bool stale{};
};
[[nodiscard]] inline std::optional<InsightSnapshot> make_diagnostic_snapshot(
    const DiagnosticSnapshotInput& input)
{
    const auto* binding = any_diagnostic_binding(input.schema_id);
    if (!binding) return std::nullopt;
    if (input.owner.generation == 0 || input.owner.run == 0 ||
        input.instance == 0 || input.revision == 0)
        return std::nullopt;
    if ((input.channel_count != 1 && input.channel_count != 2) ||
        input.channel >= input.channel_count || input.first >= input.end ||
        input.parameters.empty())
        return std::nullopt;
    const auto label = channel_label(input.channel, input.channel_count);
    if (label.empty()) return std::nullopt;
    InsightSnapshot snapshot;
    snapshot.schema_id = input.schema_id;
    snapshot.mapping = {input.schema_id, ""};
    snapshot.owner = input.owner;
    snapshot.instance = input.instance;
    snapshot.revision = input.revision;
    snapshot.state = binding->state;
    snapshot.repair_applied = false;
    snapshot.stale = input.stale;
    snapshot.interval = InsightInterval{input.first, input.end, Id{1} << input.channel};
    snapshot.parameters = input.parameters;
    for (auto& parameter : snapshot.parameters)
        if (parameter.channel.empty()) parameter.channel = label;
    snapshot.source_symbol = binding->source_symbol;
    snapshot.status = input.status.empty()
        ? "Native diagnostic carrier only - no Product admission, repair or publication"
        : input.status;
    return validate_snapshot(snapshot).empty()
        ? std::optional<InsightSnapshot>{std::move(snapshot)} : std::nullopt;
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_contextual_snapshot(
    std::string schema_id, RunKey owner, Id instance, Id revision,
    Id first, Id end, Id channel_mask, std::string status, bool stale = false) {
    if (!contextual_binding(schema_id) || owner.generation == 0 || owner.run == 0 ||
        instance == 0 || revision == 0) return std::nullopt;
    InsightSnapshot snapshot;
    snapshot.schema_id = std::move(schema_id);
    snapshot.mapping = {snapshot.schema_id, ""};
    snapshot.owner = owner;
    snapshot.instance = instance;
    snapshot.revision = revision;
    snapshot.state = InsightState::contextual;
    snapshot.repair_applied = false;
    snapshot.stale = stale;
    if (first < end && channel_mask != 0)
        snapshot.interval = InsightInterval{first, end, channel_mask};
    snapshot.source_symbol = "AH-03R explicit contextual contract (no event/detector/repair)";
    snapshot.status = status.empty()
        ? "Context only - conceptual cross-module contract, not an executed event"
        : std::move(status);
    return validate_snapshot(snapshot).empty()
        ? std::optional<InsightSnapshot>{std::move(snapshot)} : std::nullopt;
}

[[nodiscard]] inline std::optional<InsightSnapshot> make_dc_applied(
    const DcAppliedInput& input)
{
    if (!input.actual_committed_receipt || input.owner.generation == 0 ||
        input.owner.run == 0 || input.instance == 0)
        return std::nullopt;
    if (input.channel_count != 1 && input.channel_count != 2)
        return std::nullopt;
    if (input.first >= input.end) return std::nullopt;
    std::vector<InsightParameter> parameters;
    Id mask = 0;
    for (std::size_t channel = 0; channel < input.channel_count; ++channel) {
        const double offset = input.stored_offset_fs[channel];
        if (!std::isfinite(offset)) return std::nullopt;
        const bool nonzero = offset != 0.0;
        if (nonzero != input.changed_samples[channel]) return std::nullopt;
        if (nonzero) {
            mask |= Id{1} << channel;
            parameters.push_back({"stored_offset", channel_label(channel, input.channel_count),
                offset, ParameterUnit::normalized_fs, true});
        }
    }
    if (mask == 0) return std::nullopt;
    InsightSnapshot snapshot;
    snapshot.schema_id = "DC-02";
    snapshot.mapping = {"DC-02", "stored-dc"};
    snapshot.owner = input.owner;
    snapshot.instance = input.instance;
    snapshot.revision = input.revision;
    snapshot.state = InsightState::applied;
    snapshot.repair_applied = true;
    snapshot.stale = input.stale;
    snapshot.interval = InsightInterval{input.first, input.end, mask};
    snapshot.parameters = std::move(parameters);
    snapshot.source_symbol = "RpDcAppliedReviewProjection / AppliedDcReceipt";
    snapshot.status = input.stale
        ? "Applied intervention stale - no longer current"
        : "Applied intervention - committed receipt";
    return validate_snapshot(snapshot).empty() ? std::optional<InsightSnapshot>{std::move(snapshot)}
                                               : std::nullopt;
}

// Existing typed projection stages mapped to explicit presentation states.
// Safety suspension is not rejection; review restore is not a new execution.
[[nodiscard]] inline std::optional<InsightState> presentation_state(Stage stage) noexcept {
    switch (stage) {
    case Stage::observation_started: return InsightState::observation_pending;
    case Stage::observation_significant: return InsightState::observation_ready;
    case Stage::observation_discarded: return InsightState::rejected;
    case Stage::candidate_started: return InsightState::proposed;
    case Stage::candidate_rejected: return InsightState::rejected;
    case Stage::intervention_applied: return InsightState::applied;
    case Stage::verification_started: return InsightState::verification;
    case Stage::verification_significant: return InsightState::verification;
    case Stage::verification_discarded: return InsightState::rejected;
    case Stage::safety_suspended: return InsightState::abstained;
    case Stage::review_veto_committed: return InsightState::review_vetoed;
    case Stage::review_restore_committed: return InsightState::review_restored;
    }
    return std::nullopt;
}

// Presentation selection with exact owner/run identity, explicit stale
// rejection, revocation and selection changes. It never emits commands.
class InsightSelection final {
public:
    [[nodiscard]] bool select(InsightSnapshot snapshot) {
        if (!validate_snapshot(snapshot).empty() || snapshot.stale) return false;
        current_ = std::move(snapshot);
        revoked_ = false;
        return true;
    }
    [[nodiscard]] bool update(InsightSnapshot snapshot) {
        if (!validate_snapshot(snapshot).empty()) return false;
        if (!current_) return select(std::move(snapshot));
        // An update cannot switch owner or schema implicitly. Selection
        // changes use explicit select(); foreign updates neither replace nor
        // revoke the current snapshot.
        if (snapshot.owner != current_->owner ||
            snapshot.schema_id != current_->schema_id)
            return false;
        // Out-of-order revisions, including a stale older revision, must not
        // replace or revoke a newer retained snapshot.
        if (snapshot.revision < current_->revision) return false;
        if (snapshot.stale) {
            current_.reset();
            revoked_ = true;
            return false;
        }
        if (snapshot.revision == current_->revision && !(snapshot == *current_))
            return false;
        current_ = std::move(snapshot);
        revoked_ = false;
        return true;
    }
    void revoke(RunKey owner) noexcept {
        if (current_ && current_->owner == owner) {
            current_.reset();
            revoked_ = true;
        }
    }
    void clear() noexcept {
        current_.reset();
        revoked_ = true;
    }
    [[nodiscard]] bool current(std::optional<InsightSnapshot>& out) const {
        if (!current_ || revoked_ || !is_live(*current_)) return false;
        out = current_;
        return true;
    }
    [[nodiscard]] const std::optional<InsightSnapshot>& raw() const noexcept {
        return current_;
    }
    [[nodiscard]] bool revoked() const noexcept { return revoked_; }
private:
    std::optional<InsightSnapshot> current_;
    bool revoked_{false};
};

// Build the compact status/parameter display projection used by QML tests
// without duplicating math in QML. Values remain absent/empty when no real
// data exists; no fabricated zero is inserted.
struct DisplaySummary final {
    std::string schema_id;
    std::string state;
    std::string diagram_asset;
    std::string headline;
    std::string parameters_text;
    bool diagram_available{};
    bool repair_claimed{};
    bool stale{};
};
[[nodiscard]] inline std::string format_number(double value) {
    if (!std::isfinite(value)) return "—";
    char buffer[64]{};
    const auto written = std::snprintf(buffer, sizeof(buffer), "%.7g", value);
    return written > 0 ? std::string(buffer, static_cast<std::size_t>(written)) : "—";
}
[[nodiscard]] inline DisplaySummary summarize_snapshot(const InsightSnapshot& snapshot) {
    DisplaySummary out;
    out.schema_id = snapshot.schema_id;
    out.state = insight_state_name(snapshot.state);
    out.stale = snapshot.stale;
    out.repair_claimed = snapshot.repair_applied;
    if (verified_binding(snapshot.schema_id) || any_diagnostic_binding(snapshot.schema_id) ||
        contextual_binding(snapshot.schema_id))
        out.diagram_asset = snapshot.schema_id; // exact identity, never DC-02 -> DC-01
    out.diagram_available = !out.diagram_asset.empty() && !snapshot.stale &&
        snapshot.state != InsightState::unavailable;
    if (snapshot.state == InsightState::unavailable) {
        out.headline = "Unavailable";
        return out;
    }
    if (snapshot.stale) {
        out.headline = "Stale · withheld";
        out.parameters_text = "No longer current";
        return out;
    }
    if (snapshot.state == InsightState::observation_pending) {
        out.headline = "Pending · no data";
        out.parameters_text = "No measured value";
        return out;
    }
    switch (snapshot.state) {
    case InsightState::applied: out.headline = "Applied intervention"; break;
    case InsightState::review_only: out.headline = "Review only"; break;
    case InsightState::bypassed: out.headline = "Bypassed"; break;
    case InsightState::historical: out.headline = "Historical"; break;
    case InsightState::review_vetoed: out.headline = "Review vetoed"; break;
    case InsightState::review_restored: out.headline = "Review restored · not re-executed"; break;
    case InsightState::rejected: out.headline = "Rejected"; break;
    case InsightState::abstained: out.headline = "Safety hold"; break;
    case InsightState::detected: out.headline = "Detected"; break;
    case InsightState::proposed: out.headline = "Proposed"; break;
    case InsightState::verification: out.headline = "Verification"; break;
    case InsightState::diagnostic_hypothesis: out.headline = "Diagnostic hypothesis"; break;
    case InsightState::diagnostic_simulation: out.headline = "Diagnostic simulation"; break;
    case InsightState::contextual: out.headline = "Context only · not an event"; break;
    default: out.headline = "Observation only"; break;
    }
    for (std::size_t i = 0; i < snapshot.parameters.size(); ++i) {
        if (i) out.parameters_text += " | ";
        const auto& p = snapshot.parameters[i];
        out.parameters_text += p.channel.empty() ? p.name : p.channel + " " + p.name;
        out.parameters_text += "=" + format_number(p.value) + " " + parameter_unit_name(p.unit);
    }
    return out;
}

} // namespace rgsml::app::ah_insight
