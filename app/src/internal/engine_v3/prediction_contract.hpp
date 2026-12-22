#pragma once
// Experimental V3 prediction-only value contract. No Qt, renderer, native
// receipt, owner mutation, safety admission or Apply interface is available.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace rgsml::app::l3_automatch::engine_v3 {

inline constexpr std::uint32_t prediction_contract_version = 1U;
using Fingerprint = std::array<std::uint8_t, 32>;

[[nodiscard]] constexpr bool present(const Fingerprint& id) noexcept {
    return std::any_of(id.begin(), id.end(),
                       [](std::uint8_t x) { return x != 0U; });
}

[[nodiscard]] constexpr bool supported_rate(std::uint32_t rate) noexcept {
    return rate == 44100U || rate == 48000U || rate == 88200U ||
           rate == 96000U || rate == 176400U || rate == 192000U;
}

// Digest fields are caller-supplied identity carriers, not authentication.
// The future host adapter must derive them from authoritative data. A stage
// identity is deliberately separate from final Fixed PCM and original pair.
struct PredictionContext final {
    Fingerprint original_pair{};
    Fingerprint fixed_graph{};
    Fingerprint metric_definitions{};
    Fingerprint stage_input_pcm{};
    Fingerprint target_policy{}; // Amount, requested domains, protection policy and ceiling
    Fingerprint stage_boundary{}; // reset/history/lookahead/boundary semantics
    std::uint32_t sample_rate{};
    std::uint64_t frames{};
    std::uint32_t channels{};
    std::uint32_t insertion_index{};
    std::uint32_t fixed_module_count{};

    [[nodiscard]] constexpr bool valid() const noexcept {
        return present(original_pair) && present(fixed_graph) &&
               present(metric_definitions) && present(stage_input_pcm) &&
               present(target_policy) && present(stage_boundary) &&
               supported_rate(sample_rate) && frames > 0U &&
               (channels == 1U || channels == 2U) &&
               insertion_index <= fixed_module_count;
    }
    friend constexpr bool operator==(const PredictionContext&,
                                     const PredictionContext&) = default;
};

enum class Quantity : std::uint8_t {
    decibels, linear_amplitude, linear_mean_square, dimensionless, seconds
};
[[nodiscard]] constexpr bool valid_quantity(Quantity q) noexcept {
    switch (q) {
    case Quantity::decibels: case Quantity::linear_amplitude:
    case Quantity::linear_mean_square: case Quantity::dimensionless:
    case Quantity::seconds: return true;
    }
    return false;
}

// IDs are internal provisional carriers; they do not mint official metrics.
// The eventual host adapter must map them to the frozen metric definitions.
// A cell estimates an absolute local quantity; do not silently mix with deltas.
struct FeatureKey final {
    std::uint32_t binding{};
    std::uint32_t component{};
    Quantity quantity{Quantity::dimensionless};
    friend constexpr bool operator==(const FeatureKey&, const FeatureKey&) = default;
};

enum class Support : std::uint8_t { unavailable, exact_local_model, approximate_local_model };
enum class Refusal : std::uint8_t {
    none, missing_evidence, unsupported_topology, outside_model,
    numerical_failure, cancelled
};
enum class RadiusKind : std::uint8_t { analytic_bound, empirical_radius };

struct ErrorRadius final {
    double absolute{};
    RadiusKind kind{RadiusKind::empirical_radius};
    Fingerprint evidence{};
    [[nodiscard]] bool valid() const noexcept {
        return std::isfinite(absolute) && absolute >= 0.0 && present(evidence) &&
               (kind == RadiusKind::analytic_bound || kind == RadiusKind::empirical_radius);
    }
};

// Exact-local describes the mathematical model only, NOT full-chain truth,
// floating-point exactness, a measured PCM value or a safety decision.
// An empirical radius is not a confidence level or a proven upper bound.
struct PredictionCell final {
    FeatureKey feature{};
    Support support{Support::unavailable};
    Refusal refusal{Refusal::missing_evidence};
    std::optional<double> estimate;
    std::optional<ErrorRadius> radius;

    [[nodiscard]] bool valid() const noexcept {
        if (!valid_quantity(feature.quantity)) return false;
        switch (support) {
        case Support::unavailable:
            if (estimate || radius) return false;
            switch (refusal) {
            case Refusal::missing_evidence: case Refusal::unsupported_topology:
            case Refusal::outside_model: case Refusal::numerical_failure:
            case Refusal::cancelled: return true;
            case Refusal::none: return false;
            }
            return false;
        case Support::exact_local_model:
            return refusal == Refusal::none && estimate &&
                   std::isfinite(*estimate) && !radius;
        case Support::approximate_local_model:
            return refusal == Refusal::none && estimate &&
                   std::isfinite(*estimate) &&
                   (!radius || (radius->valid() &&
                     std::isfinite(*estimate - radius->absolute) &&
                     std::isfinite(*estimate + radius->absolute)));
        }
        return false;
    }
    [[nodiscard]] bool available() const noexcept {
        return valid() && support != Support::unavailable;
    }
};

struct Prediction final {
    PredictionContext context{};
    Fingerprint candidate_graph{};
    Fingerprint model{};
    std::uint32_t version{prediction_contract_version};
    PredictionCell cell{};

    [[nodiscard]] bool valid() const noexcept {
        return version == prediction_contract_version && context.valid() &&
               present(candidate_graph) && present(model) && cell.valid();
    }
    [[nodiscard]] bool available() const noexcept {
        return valid() && cell.available();
    }
    [[nodiscard]] constexpr bool authorizes_apply() const noexcept { return false; }
};

// Same quantity/context is a necessary comparison precondition, not a
// calibrated ranking rule. Models/candidate graphs may intentionally differ.
[[nodiscard]] inline bool same_quantity_context(const Prediction& a,
                                                const Prediction& b) noexcept {
    return a.available() && b.available() && a.context == b.context &&
           a.cell.feature == b.cell.feature;
}

} // namespace rgsml::app::l3_automatch::engine_v3
