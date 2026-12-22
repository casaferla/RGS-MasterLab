#pragma once
// Shared experimental clipping audit (NON-FQ).
//
// A sample peak above 1.0 is not, by itself, clipping. Declip restoration
// can legitimately reconstruct clean peaks above nominal full scale, and a
// DC offset correction can move an existing clipped plateau without creating
// clipping. Introduced clipping is reported on new nonzero finite flat-top
// equal-sample runs (length >= 2) in output that are neither:
//   - preexisting: input is constant at the same value over the same interval;
//   - DC-shifted preexisting: input is constant over the same interval with a
//     different value (the output plateau is a vertical shift of an existing
//     flat run, e.g. DC correction moving a clipped rail).
//
// AH-03R correction (supervision F3): proximity of a new output plateau to an
// adjacent input "background" is NOT evidence that the plateau is a legitimate
// reconstruction. A clean signal with variable peaks above a rail, an input
// farther from that clean signal, and an output saturated at a constant rail
// can be closer to the background than the input while still being a hard
// clipping plateau. Therefore:
//   - without a reference/operation proof, a new plateau that merely satisfies
//     the old background-proximity heuristic is classified as SUSPICIOUS (and
//     counted in `introduced`), never as "reconstruction";
//   - with an explicit immutable reference (`clean`) the audit distinguishes
//     reference-confirmed legitimate constant reconstruction (reference is
//     constant over the run and matches the output within a documented numeric
//     tolerance), reference-consistent clipping (reference varies over the run
//     and lies one-sided beyond the output plateau, for example a saturating
//     rail), and AMBIGUOUS (anything else);
//   - no causality is claimed from PCM alone: `introduced` is a suspicious or
//     reference-consistent plateau count, not a proven DSP operation receipt.
//
// No relative-amplitude threshold is applied to plateau detection: a
// low-amplitude new plateau must not be hidden by a louder companion peak or
// by a heterogeneous other channel. Zero/silence runs are not clipping. Raw
// amplitude crossings |before|<=1, |after|>1 remain a separate legacy
// diagnostic and are never called clipping.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace rgsml::autoheal_experimental::clip_audit {

struct Result final {
    long long introduced_samples = 0;
    long long introduced_runs = 0;
    long long preexisting_samples = 0;
    long long preexisting_runs = 0;
    long long dc_shifted_samples = 0;
    long long dc_shifted_runs = 0;
    long long reconstruction_samples = 0;
    long long reconstruction_runs = 0;
    // AH-03R separated classes (subsets of introduced where stated).
    long long suspicious_samples = 0;
    long long suspicious_runs = 0;
    long long ambiguous_samples = 0;
    long long ambiguous_runs = 0;
    long long reference_clipping_samples = 0;
    long long reference_clipping_runs = 0;
    // Legacy amplitude diagnostic: samples with |before|<=1 and |after|>1.
    // Reported separately; never equated with introduced clipping.
    long long over_unity_added_samples = 0;
};

namespace detail {
inline bool input_constant_over(const std::vector<double>& before,
    std::size_t begin, std::size_t end, double& value) noexcept
{
    if (begin >= end || end > before.size()) return false;
    const double x = before[begin];
    if (!std::isfinite(x)) return false;
    for (std::size_t i = begin; i < end; ++i)
        if (before[i] != x) return false;
    value = x;
    return true;
}
// Numeric tolerance used only for reference scatter comparisons. It is a
// binary64 rounding tolerance (not an amplitude/clipping threshold) so that
// legitimate reconstructions differing by a few ulp from a constant reference
// are not mislabelled, while a variable reference above a rail is clearly
// separated.
inline double reference_tolerance(double a, double b) noexcept {
    const double scale = std::max({1.0, std::abs(a), std::abs(b)});
    return 1024.0 * std::numeric_limits<double>::epsilon() * scale;
}
inline bool nearly_equal(double a, double b) noexcept {
    return std::isfinite(a) && std::isfinite(b) &&
        std::abs(a - b) <= reference_tolerance(a, b);
}
inline bool reference_constant_over(const std::vector<double>& ref,
    std::size_t begin, std::size_t end, double& value) noexcept
{
    if (begin >= end || end > ref.size()) return false;
    const double x = ref[begin];
    if (!std::isfinite(x)) return false;
    for (std::size_t i = begin; i < end; ++i)
        if (!nearly_equal(ref[i], x)) return false;
    value = x;
    return true;
}
// Old background-proximity heuristic retained only to identify a suspicious
// class, never as proof of legitimate reconstruction.
inline bool background_proximate(const std::vector<double>& before,
    const std::vector<double>& after, std::size_t i, std::size_t j) noexcept
{
    if (i == 0 || j >= before.size()) return false;
    if (!std::isfinite(before[i - 1]) || before[i - 1] != before[j]) return false;
    const double bg = before[i - 1];
    const double v = after[i];
    const double output_distance = std::abs(v - bg);
    bool closer_than_input = true;
    for (std::size_t k = i; k < j; ++k)
        if (!std::isfinite(before[k]) ||
            !(output_distance < std::abs(before[k] - bg)))
            closer_than_input = false;
    return closer_than_input;
}
inline bool reference_clipping(const std::vector<double>& ref,
    std::size_t begin, std::size_t end, double plateau) noexcept
{
    if (end > ref.size()) return false;
    bool all_above = true;
    bool all_below = true;
    bool varies = false;
    const double first = ref[begin];
    for (std::size_t k = begin; k < end; ++k) {
        if (!std::isfinite(ref[k])) return false;
        if (!nearly_equal(ref[k], first)) varies = true;
        const double tol = reference_tolerance(ref[k], plateau);
        if (!(ref[k] > plateau + tol)) all_above = false;
        if (!(ref[k] < plateau - tol)) all_below = false;
    }
    // A constant reference that merely differs from the output plateau is
    // ambiguous; reference-consistent clipping requires a variable reference
    // one-sided beyond the plateau (e.g. clean peaks beyond a saturating rail).
    return varies && (all_above || all_below);
}
inline bool partially_preexisting(const std::vector<double>& before,
    std::size_t begin, std::size_t end, double plateau) noexcept
{
    bool constant_same = false;
    for (std::size_t k = begin; k < end; ++k)
        if (before[k] == plateau && std::isfinite(before[k])) {
            constant_same = true;
            break;
        }
    return constant_same;
}
} // namespace detail

inline Result evaluate(const std::vector<std::vector<double>>& before,
    const std::vector<std::vector<double>>& after,
    const std::vector<std::vector<double>>* reference = nullptr)
{
    Result out;
    const std::size_t channels = std::min(before.size(), after.size());
    const bool has_ref = reference && reference->size() == before.size() &&
        reference->size() == after.size();
    for (std::size_t ch = 0; ch < channels; ++ch) {
        const auto& x = before[ch];
        const auto& y = after[ch];
        const auto& r = has_ref ? (*reference)[ch] : std::vector<double>{};
        const std::size_t n = std::min(x.size(), y.size());
        const bool ref_usable = has_ref && r.size() >= n;
        std::size_t i = 0;
        while (i < n) {
            const double v = y[i];
            std::size_t j = i + 1;
            while (j < n && y[j] == v) ++j;
            if (j - i >= 2U && v != 0.0 && std::isfinite(v)) {
                double input_value = 0.0;
                if (detail::input_constant_over(x, i, j, input_value)) {
                    if (input_value == v) {
                        ++out.preexisting_runs;
                        out.preexisting_samples += static_cast<long long>(j - i);
                    } else {
                        ++out.dc_shifted_runs;
                        out.dc_shifted_samples += static_cast<long long>(j - i);
                    }
                } else {
                    bool classified = false;
                    if (ref_usable) {
                        double ref_value = 0.0;
                        if (detail::reference_constant_over(r, i, j, ref_value) &&
                            detail::nearly_equal(ref_value, v)) {
                            ++out.reconstruction_runs;
                            out.reconstruction_samples += static_cast<long long>(j - i);
                            classified = true;
                        } else if (detail::reference_clipping(r, i, j, v)) {
                            ++out.reference_clipping_runs;
                            out.reference_clipping_samples += static_cast<long long>(j - i);
                            ++out.introduced_runs;
                            out.introduced_samples += static_cast<long long>(j - i);
                            classified = true;
                        }
                    }
                    if (!classified) {
                        // A new plateau is never exonerated solely by proximity
                        // to a background or by improved distance to a clean
                        // reference. With a reference that does not confirm
                        // legitimate reconstruction or one-sided saturation the
                        // plateau is ambiguous; without a reference distinguish
                        // structural suspicion from unresolved ambiguity. Both
                        // are counted as introduced so clipping is not hidden.
                        if (ref_usable) {
                            ++out.ambiguous_runs;
                            out.ambiguous_samples += static_cast<long long>(j - i);
                        } else {
                            const bool partial = detail::partially_preexisting(x, i, j, v);
                            const bool proximate = detail::background_proximate(x, y, i, j);
                            if (partial || proximate) {
                                ++out.suspicious_runs;
                                out.suspicious_samples += static_cast<long long>(j - i);
                            } else {
                                ++out.ambiguous_runs;
                                out.ambiguous_samples += static_cast<long long>(j - i);
                            }
                        }
                        ++out.introduced_runs;
                        out.introduced_samples += static_cast<long long>(j - i);
                    }
                }
            }
            i = j;
        }
        for (std::size_t k = 0; k < n; ++k)
            if (std::abs(y[k]) > 1.0 && !(std::abs(x[k]) > 1.0))
                ++out.over_unity_added_samples;
    }
    return out;
}

} // namespace rgsml::autoheal_experimental::clip_audit
