#pragma once
// AH-03 common native diagnostic runtime helpers. Diagnostic-only:
// immutable inputs or private copies, no SOURCE/PREPARED/PROCESSED write,
// no preview, export, consent, Undo/Redo or production admission.
#include "ah_math_insight_presentation.hpp"

#include <array>
#include <bit>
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


// Validate explicit channel identity against materialized planes.
[[nodiscard]] inline bool valid_channel_planes(std::size_t channel_count,
    std::size_t channel, const Planes& planes) {
    return (channel_count == 1 || channel_count == 2) &&
        channel < channel_count && planes.size() == channel_count &&
        !planes.empty() && !planes.front().empty();
}

// Exact nearest-even binary64 projection of a signed nonnegative
// base-2^32 magnitude divided by an explicit denominator, scaled by
// 2^quantum. Reuses the exact bit-division discipline of the DM1 mean
// projection (no floating intermediate, no double rounding). Used for
// exact squared-error mean squares (units 2^-2148) so the denominator
// cannot silently be lost.
template <std::size_t N>
[[nodiscard]] inline std::optional<double> exact_ratio_units_to_double(
    const std::array<std::uint32_t, N>& limbs, bool negative,
    std::uint64_t denominator, int quantum) {
    if (denominator == 0) return {};
    constexpr std::size_t W = (N + 1) / 2;
    std::array<std::uint64_t, W> words{};
    for (std::size_t i = 0; i < N; ++i)
        words[i / 2] |= static_cast<std::uint64_t>(limbs[i]) << ((i % 2) * 32);
    const auto bit = [&](std::size_t i) noexcept -> bool {
        return ((words[i / 64] >> (i % 64)) & 1ULL) != 0;
    };
    // Exact unsigned division words / denominator.
    std::array<std::uint64_t, W> quotient{};
    std::uint64_t remainder = 0;
    const std::size_t total_bits = W * 64;
    for (std::size_t i = total_bits; i > 0; --i) {
        const auto pos = i - 1;
        const bool incoming = bit(pos);
        bool qbit = false;
        if (remainder >= denominator - remainder) {
            remainder -= denominator - remainder;
            remainder += incoming ? 1 : 0;
            qbit = true;
        } else {
            remainder += remainder;
            remainder += incoming ? 1 : 0;
            if (remainder == denominator) { remainder = 0; qbit = true; }
        }
        if (qbit) quotient[pos / 64] |= (1ULL << (pos % 64));
    }
    const auto qbit_at = [&](std::size_t i) noexcept -> bool {
        return i < total_bits ? ((quotient[i / 64] >> (i % 64)) & 1ULL) != 0 : false;
    };
    std::size_t width = 0;
    for (std::size_t i = total_bits; i > 0; --i)
        if (qbit_at(i - 1)) { width = i; break; }
    constexpr std::uint64_t sign_mask = 1ULL << 63;
    const std::uint64_t sign = negative ? sign_mask : 0ULL;
    if (width == 0) {
        // Fractional part alone is far below the smallest subnormal when
        // quantum is -2148; for general quantum do nearest-even below.
        if (remainder == 0) return 0.0;
        const int top_exp = quantum - 1;
        if (top_exp < -1075) return 0.0;
        // Generic tiny fallback (not used by current energy callers).
        const long double frac = static_cast<long double>(remainder) /
            static_cast<long double>(denominator);
        return static_cast<double>(std::ldexp(frac, quantum));
    }
    const std::size_t h = width - 1;
    const int top_exponent = static_cast<int>(h) + quantum;
    if (top_exponent < -1022) {
        // Subnormal / underflow region: round to units of 2^-1074.
        const std::size_t shift = static_cast<std::size_t>(-1074 - quantum);
        if (h + 1 < shift) return 0.0;
        std::uint64_t n = 0;
        for (std::size_t j = 0; j <= 52 && shift + j <= h; ++j)
            if (qbit_at(shift + j)) n |= (1ULL << j);
        bool guard = shift > 0 && qbit_at(shift - 1);
        bool sticky = remainder != 0;
        if (!sticky)
            for (std::size_t j = 0; j + 1 < shift; ++j)
                if (qbit_at(j)) { sticky = true; break; }
        if (guard && (sticky || (n & 1ULL) != 0)) ++n;
        return std::bit_cast<double>(sign | n);
    }
    const std::size_t shift = h > 52 ? h - 52 : 0;
    std::uint64_t sig = 0;
    for (std::size_t j = 0; j < 53; ++j) {
        const std::size_t pos = h >= j ? h - j : 0;
        sig = (sig << 1) | (qbit_at(pos) ? 1ULL : 0ULL);
    }
    bool round_up = false;
    if (shift == 0) {
        if (remainder > denominator - remainder) round_up = true;
        else if (remainder == denominator - remainder && (sig & 1ULL)) round_up = true;
    } else {
        const bool guard = qbit_at(shift - 1);
        bool sticky = remainder != 0;
        if (!sticky)
            for (std::size_t j = 0; j + 1 < shift; ++j)
                if (qbit_at(j)) { sticky = true; break; }
        if (guard && (sticky || (sig & 1ULL) != 0)) round_up = true;
    }
    if (round_up) ++sig;
    std::size_t top = h;
    if (sig == (1ULL << 53)) { sig >>= 1; ++top; }
    const int exponent = static_cast<int>(top) + quantum;
    if (exponent >= 1024) return {}; // overflow -> no finite result
    const std::uint64_t field = static_cast<std::uint64_t>(exponent + 1023);
    const std::uint64_t fraction = sig & ((1ULL << 52) - 1ULL);
    return std::bit_cast<double>(sign | (field << 52) | fraction);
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
