#pragma once
// AH-03 common native diagnostic runtime helpers. Diagnostic-only:
// immutable inputs or private copies, no SOURCE/PREPARED/PROCESSED write,
// no preview, export, consent, Undo/Redo or production admission.
#include "ah_math_insight_presentation.hpp"

#include <algorithm>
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

namespace detail {

// Exact nonnegative integer limbs in little-endian 64-bit words scaled by
// 2^quantum_exponent to nearest-even binary64. No floating intermediate is
// used, so this is independent of whether long double has extended exponent
// range (MSVC long double is binary64). Finite overflow yields +/-infinity.
[[nodiscard]] inline double exact_magnitude_to_double(
    std::span<const std::uint64_t> words, bool negative, int quantum_exponent) noexcept {
    constexpr std::uint64_t sign_mask = std::uint64_t{1} << 63;
    constexpr std::uint64_t infinity_bits = std::uint64_t{0x7ff} << 52;
    constexpr std::uint64_t fraction_mask = (std::uint64_t{1} << 52) - 1;
    const auto bit_at = [&](std::size_t index) noexcept -> bool {
        const std::size_t word = index / 64;
        if (word >= words.size()) return false;
        return ((words[word] >> (index % 64)) & 1ULL) != 0;
    };
    std::size_t width = 0;
    for (std::size_t i = words.size(); i > 0; --i) {
        if (words[i - 1] != 0) {
            width = (i - 1) * 64 +
                static_cast<std::size_t>(std::bit_width(words[i - 1]));
            break;
        }
    }
    const std::uint64_t sign = negative ? sign_mask : std::uint64_t{0};
    if (width == 0) return std::bit_cast<double>(sign);
    const std::size_t top = width - 1;
    const auto round_shifted = [&](std::size_t shift) noexcept -> std::uint64_t {
        std::uint64_t out = 0;
        if (shift < width) {
            const std::size_t count = width - shift;
            for (std::size_t j = 0; j < count; ++j)
                if (bit_at(shift + j)) out |= std::uint64_t{1} << j;
        }
        const bool guard = shift > 0 && bit_at(shift - 1);
        bool sticky = false;
        if (guard) {
            const std::size_t low_count = std::min(shift - 1, width);
            for (std::size_t j = 0; j < low_count; ++j)
                if (bit_at(j)) { sticky = true; break; }
        }
        if (guard && (sticky || (out & 1ULL) != 0)) ++out;
        return out;
    };
    const auto exact_shifted = [&](std::size_t left) noexcept -> std::uint64_t {
        std::uint64_t out = 0;
        for (std::size_t j = 0; j < width; ++j)
            if (bit_at(j)) out |= std::uint64_t{1} << (left + j);
        return out;
    };
    const auto biased_power = static_cast<long long>(top) +
        static_cast<long long>(quantum_exponent);
    if (biased_power >= -1022) {
        const std::uint64_t significand = top >= 52
            ? round_shifted(top - 52)
            : exact_shifted(52 - top);
        long long exponent = biased_power;
        std::uint64_t normalized = significand;
        if (normalized == (std::uint64_t{1} << 53)) {
            normalized >>= 1;
            ++exponent;
        }
        if (exponent >= 1024)
            return std::bit_cast<double>(sign | infinity_bits);
        const auto field = static_cast<std::uint64_t>(exponent + 1023);
        return std::bit_cast<double>(
            sign | (field << 52) | (normalized & fraction_mask));
    }
    const long long left = static_cast<long long>(quantum_exponent) + 1074;
    const std::uint64_t subnormal = left >= 0
        ? exact_shifted(static_cast<std::size_t>(left))
        : round_shifted(static_cast<std::size_t>(-left));
    if (subnormal == (std::uint64_t{1} << 52))
        return std::bit_cast<double>(sign | (std::uint64_t{1} << 52));
    return std::bit_cast<double>(sign | subnormal);
}

// Exact nearest-even binary64 projection of a signed nonnegative integer
// magnitude divided by an explicit denominator and scaled by 2^quantum.
// All integer/fractional bits come from exact long division; no floating
// intermediate or double rounding is used.
[[nodiscard]] inline std::optional<double> exact_ratio_words_to_double(
    std::span<const std::uint64_t> words, bool negative,
    std::uint64_t denominator, int quantum_exponent) {
    if (denominator == 0) return {};
    const std::size_t total_bits = words.size() * 64;
    const auto bit = [&](std::size_t i) noexcept -> bool {
        if (i >= total_bits) return false;
        return ((words[i / 64] >> (i % 64)) & 1ULL) != 0;
    };
    std::vector<std::uint64_t> quotient(words.size(), 0);
    std::uint64_t remainder = 0;
    for (std::size_t i = total_bits; i > 0; --i) {
        const auto pos = i - 1;
        const bool incoming = bit(pos);
        bool qbit = false;
        if (remainder >= denominator - remainder) {
            remainder -= denominator - remainder;
            remainder += incoming ? 1ULL : 0ULL;
            qbit = true;
        } else {
            remainder += remainder;
            remainder += incoming ? 1ULL : 0ULL;
            if (remainder == denominator) {
                remainder = 0;
                qbit = true;
            }
        }
        if (qbit)
            quotient[pos / 64] |= std::uint64_t{1} << (pos % 64);
    }
    const auto qbit_at = [&](std::size_t i) noexcept -> bool {
        return i < total_bits &&
            ((quotient[i / 64] >> (i % 64)) & 1ULL) != 0;
    };
    std::size_t width = 0;
    for (std::size_t i = total_bits; i > 0; --i)
        if (qbit_at(i - 1)) {
            width = i;
            break;
        }
    constexpr std::uint64_t sign_mask = std::uint64_t{1} << 63;
    constexpr std::uint64_t fraction_mask = (std::uint64_t{1} << 52) - 1;
    const std::uint64_t sign = negative ? sign_mask : std::uint64_t{0};
    const std::uint64_t original_remainder = remainder;
    std::uint64_t fraction_remainder = remainder;
    std::vector<std::uint8_t> fraction_bits;
    const auto next_fraction_bit = [&]() -> bool {
        bool qbit = false;
        if (fraction_remainder >= denominator - fraction_remainder) {
            fraction_remainder -= denominator - fraction_remainder;
            qbit = true;
        } else {
            fraction_remainder += fraction_remainder;
        }
        fraction_bits.push_back(qbit ? std::uint8_t{1} : std::uint8_t{0});
        return qbit;
    };
    const auto fraction_bit = [&](std::size_t index) -> bool {
        while (fraction_bits.size() <= index) (void)next_fraction_bit();
        return fraction_bits[index] != 0;
    };
    const auto ensure_fraction_bits = [&](std::size_t count) {
        while (fraction_bits.size() < count) (void)next_fraction_bit();
    };
    long long h = 0;
    if (width != 0) {
        h = static_cast<long long>(width - 1);
    } else {
        if (remainder == 0) return std::bit_cast<double>(sign);
        std::size_t leading = 0;
        while (!fraction_bit(leading)) ++leading;
        h = -static_cast<long long>(leading) - 1;
    }
    const auto bit_of_value = [&](long long position) -> bool {
        if (position >= 0)
            return qbit_at(static_cast<std::size_t>(position));
        return fraction_bit(static_cast<std::size_t>(-position - 1));
    };
    const auto sticky_below = [&](long long position) -> bool {
        if (position > 0) {
            const auto limit = static_cast<std::size_t>(position);
            const auto check = std::min(limit, total_bits);
            for (std::size_t i = 0; i < check; ++i)
                if (qbit_at(i)) return true;
            return original_remainder != 0;
        }
        const auto threshold = static_cast<std::size_t>(-position);
        ensure_fraction_bits(threshold);
        for (std::size_t i = threshold; i < fraction_bits.size(); ++i)
            if (fraction_bits[i] != 0) return true;
        return fraction_remainder != 0;
    };
    const long long exponent =
        h + static_cast<long long>(quantum_exponent);
    if (exponent >= -1022) {
        long long top_exponent = exponent;
        const long long lsb_position = h - 52;
        std::uint64_t significand = 0;
        for (long long p = h; p >= lsb_position; --p)
            significand = (significand << 1) |
                (bit_of_value(p) ? 1ULL : 0ULL);
        const long long guard_position = lsb_position - 1;
        const bool guard = bit_of_value(guard_position);
        const bool sticky = sticky_below(guard_position);
        if (guard && (sticky || (significand & 1ULL) != 0))
            ++significand;
        if (significand == (std::uint64_t{1} << 53)) {
            significand >>= 1;
            ++top_exponent;
        }
        if (top_exponent >= 1024) return {};
        const auto field = static_cast<std::uint64_t>(top_exponent + 1023);
        return std::bit_cast<double>(
            sign | (field << 52) | (significand & fraction_mask));
    }
    const long long lsb_position =
        -static_cast<long long>(quantum_exponent) - 1074;
    std::uint64_t subnormal = 0;
    if (lsb_position <= h) {
        for (long long p = h; p >= lsb_position; --p)
            subnormal = (subnormal << 1) |
                (bit_of_value(p) ? 1ULL : 0ULL);
    }
    const long long guard_position = lsb_position - 1;
    const bool guard = bit_of_value(guard_position);
    const bool sticky = sticky_below(guard_position);
    if (guard && (sticky || (subnormal & 1ULL) != 0))
        ++subnormal;
    return std::bit_cast<double>(sign | subnormal);
}

} // namespace detail

// Exact signed 34-limb units of 2^-1074 to a finite display/scalar double.
[[nodiscard]] inline double signed_units_to_double(const std::uint64_t* limbs,
    std::size_t count, bool negative) {
    return detail::exact_magnitude_to_double(
        std::span<const std::uint64_t>(limbs, count), negative, -1074);
}

template <std::size_t N>
[[nodiscard]] inline double units32_to_double(const std::array<std::uint32_t, N>& limbs,
    bool negative, int quantum_exponent) {
    std::array<std::uint64_t, (N + 1) / 2> words{};
    for (std::size_t i = 0; i < N; ++i)
        words[i / 2] |= static_cast<std::uint64_t>(limbs[i]) << ((i % 2) * 32);
    return detail::exact_magnitude_to_double(words, negative, quantum_exponent);
}

[[nodiscard]] inline double signed_exact_to_double(const std::uint64_t* limbs,
    std::size_t count, bool negative, int quantum_exponent = -1074) {
    return detail::exact_magnitude_to_double(
        std::span<const std::uint64_t>(limbs, count), negative, quantum_exponent);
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
// exact squared-error mean squares (units 2^-2148) and other exact ratios
// so the denominator cannot silently be lost or rounded twice.
template <std::size_t N>
[[nodiscard]] inline std::optional<double> exact_ratio_units_to_double(
    const std::array<std::uint32_t, N>& limbs, bool negative,
    std::uint64_t denominator, int quantum) {
    if (denominator == 0) return {};
    constexpr std::size_t W = (N + 1) / 2;
    std::array<std::uint64_t, W> words{};
    for (std::size_t i = 0; i < N; ++i)
        words[i / 2] |= static_cast<std::uint64_t>(limbs[i]) << ((i % 2) * 32);
    return detail::exact_ratio_words_to_double(
        std::span<const std::uint64_t>(words.data(), words.size()),
        negative, denominator, quantum);
}

template <std::size_t N>
[[nodiscard]] inline std::optional<double> exact_ratio_units_to_double(
    const std::array<std::uint64_t, N>& limbs, bool negative,
    std::uint64_t denominator, int quantum) {
    return detail::exact_ratio_words_to_double(
        std::span<const std::uint64_t>(limbs.data(), limbs.size()),
        negative, denominator, quantum);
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
