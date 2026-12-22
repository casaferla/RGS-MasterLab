#pragma once
// Shared experimental clipping audit (NON-FQ).
// A sample peak above 1.0 is not, by itself, clipping. Declip restoration
// can legitimately reconstruct clean peaks above nominal full scale, and a
// DC offset correction can move an existing clipped plateau without creating
// clipping. Introduced clipping is a new nonzero finite flat-top equal-sample
// run (length >= 2) in output that is neither:
//   - preexisting: input is constant at the same value over the same interval;
//   - DC-shifted preexisting: input is constant over the same interval with a
//     different value (the output plateau is a vertical shift of an existing
//     flat run, e.g. DC correction moving a clipped rail);
//   - background reconstruction: immediate input neighbours on both sides are
//     bitwise-identical background samples and the output run value is strictly
//     closer to that background than every input sample inside the run. This
//     structurally recognizes legitimate repair of a short corrupted defect
//     toward an existing constant background (without an amplitude threshold or
//     tuning tolerance) and does not hide a clamped plateau on varying input.
// No relative-amplitude threshold is applied to plateau detection: a
// low-amplitude new plateau must not be hidden by a louder companion peak or
// by a heterogeneous other channel. Zero/silence runs are not clipping. Raw amplitude crossings |before|<=1,
// |after|>1 remain a separate legacy diagnostic and are never called clipping.
#include <algorithm>
#include <cmath>
#include <cstddef>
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
} // namespace detail

inline Result evaluate(const std::vector<std::vector<double>>& before,
    const std::vector<std::vector<double>>& after)
{
    Result out;
    const std::size_t channels = std::min(before.size(), after.size());
    for (std::size_t ch = 0; ch < channels; ++ch) {
        const auto& x = before[ch];
        const auto& y = after[ch];
        const std::size_t n = std::min(x.size(), y.size());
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
                    bool background_reconstruction = false;
                    if (i > 0 && j < n && std::isfinite(x[i - 1]) &&
                        x[i - 1] == x[j]) {
                        const double bg = x[i - 1];
                        const double output_distance = std::abs(v - bg);
                        bool closer_than_input = true;
                        for (std::size_t k = i; k < j; ++k)
                            if (!std::isfinite(x[k]) ||
                                !(output_distance < std::abs(x[k] - bg)))
                                closer_than_input = false;
                        background_reconstruction = closer_than_input;
                    }
                    if (background_reconstruction) {
                        ++out.reconstruction_runs;
                        out.reconstruction_samples += static_cast<long long>(j - i);
                    } else {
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
