#pragma once
// AH-03 common native diagnostic runtime helpers. Diagnostic-only:
// immutable inputs or private copies, no SOURCE/PREPARED/PROCESSED write,
// no preview, export, consent, Undo/Redo or production admission.
#include "ah_math_insight_presentation.hpp"

#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace rgsml::app::ah_insight::diagnostic {

using Planes = std::vector<std::vector<double>>;

[[nodiscard]] inline std::vector<std::span<const double>> const_spans(const Planes& p) {
    std::vector<std::span<const double>> out;
    out.reserve(p.size());
    for (const auto& c : p) out.emplace_back(c);
    return out;
}

[[nodiscard]] inline std::span<const std::span<const double>> span_of(
    const std::vector<std::span<const double>>& v) {
    return {v.data(), v.size()};
}

[[nodiscard]] inline bool finite_planes(const Planes& p) {
    if (p.empty() || p.front().empty()) return false;
    for (const auto& c : p) {
        if (c.size() != p.front().size()) return false;
        for (double v : c) if (!std::isfinite(v)) return false;
    }
    return true;
}

[[nodiscard]] inline double peak_abs(const Planes& p) {
    double peak = 0.0;
    for (const auto& c : p) for (double v : c) peak = std::max(peak, std::abs(v));
    return peak;
}

[[nodiscard]] inline bool all_finite(const std::span<const std::span<const double>> p) {
    if (p.empty() || p.front().empty()) return false;
    for (const auto c : p) {
        if (c.size() != p.front().size()) return false;
        for (double v : c) if (!std::isfinite(v)) return false;
    }
    return true;
}

// Exact signed 34-limb units of 2^-1074 to a finite display/scalar double.
[[nodiscard]] inline double signed_units_to_double(const std::uint64_t* limbs,
    std::size_t count, bool negative) {
    long double value = 0.0L;
    for (std::size_t i = count; i > 0; --i)
        value = value * 18446744073709551616.0L + static_cast<long double>(limbs[i - 1]);
    value = std::ldexp(value, -1074);
    return static_cast<double>(negative ? -value : value);
}

template <std::size_t N>
[[nodiscard]] inline double units32_to_double(const std::array<std::uint32_t, N>& limbs,
    bool negative, int quantum_exponent) {
    long double value = 0.0L;
    for (std::size_t i = N; i > 0; --i)
        value = value * 4294967296.0L + static_cast<long double>(limbs[i - 1]);
    return static_cast<double>(std::ldexp(negative ? -value : value, quantum_exponent));
}

[[nodiscard]] inline double signed_exact_to_double(const std::uint64_t* limbs,
    std::size_t count, bool negative, int quantum_exponent = -1074) {
    long double value = 0.0L;
    for (std::size_t i = count; i > 0; --i)
        value = value * 18446744073709551616.0L + static_cast<long double>(limbs[i - 1]);
    return static_cast<double>(std::ldexp(negative ? -value : value, quantum_exponent));
}

[[nodiscard]] inline InsightParameter param(std::string name, double value, ParameterUnit unit) {
    return InsightParameter{std::move(name), "", value, unit, std::isfinite(value)};
}

[[nodiscard]] inline std::optional<InsightSnapshot> build(
    std::string schema, RunKey owner, Id instance, Id revision,
    std::size_t channel_count, std::size_t channel, Id first, Id end,
    std::vector<InsightParameter> parameters, std::string status, bool stale = false) {
    DiagnosticSnapshotInput in;
    in.schema_id = std::move(schema);
    in.owner = owner;
    in.instance = instance;
    in.revision = revision;
    in.channel_count = channel_count;
    in.channel = channel;
    in.first = first;
    in.end = end;
    in.parameters = std::move(parameters);
    in.status = std::move(status);
    in.stale = stale;
    return make_diagnostic_snapshot(in);
}

[[nodiscard]] inline std::optional<InsightSnapshot> build_single_channel(
    std::string schema, RunKey owner, Id instance, Id revision,
    std::size_t channel_count, std::size_t channel, Id first, Id end,
    std::vector<InsightParameter> parameters, std::string status, bool stale = false) {
    return build(std::move(schema), owner, instance, revision, channel_count,
        channel, first, end, std::move(parameters), std::move(status), stale);
}

} // namespace rgsml::app::ah_insight::diagnostic
