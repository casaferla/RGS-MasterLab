#pragma once
// Shared experimental clipping audit (NON-FQ).
// A sample peak above 1.0 is not, by itself, clipping. Declip restoration
// can legitimately reconstruct clean peaks above nominal full scale, and a
// DC offset correction can move an existing clipped plateau without creating
// clipping. Introduced clipping is a new flat-top equal-sample run (length>=2,
// nonzero, finite, at least 25% of the channel output peak) that is not
// contained in an input equal-sample run at the same interval. Preexisting
// plateaus that remain, move by an added DC amount, or are shortened are not
// counted as introduced.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace rgsml::autoheal_experimental::clip_audit {

struct Result final {
    long long introduced_samples = 0;
    long long introduced_runs = 0;
    // Legacy amplitude diagnostic: samples with |before|<=1 and |after|>1.
    // Reported separately; never equated with introduced clipping.
    long long over_unity_added_samples = 0;
};

namespace detail {
inline bool contained_in_input_flat_run(const std::vector<double>& before,
    std::size_t begin, std::size_t end) noexcept
{
    if (begin >= end || end > before.size()) return false;
    const double x = before[begin];
    if (!std::isfinite(x)) return false;
    for (std::size_t i = begin; i < end; ++i)
        if (before[i] != x) return false;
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
        double peak = 0.0;
        for (std::size_t k = 0; k < n; ++k)
            if (std::isfinite(y[k])) peak = std::max(peak, std::abs(y[k]));
        std::size_t i = 0;
        while (i < n) {
            const double v = y[i];
            std::size_t j = i + 1;
            while (j < n && y[j] == v) ++j;
            if (j - i >= 2U && v != 0.0 && std::isfinite(v) &&
                std::abs(v) >= 0.25 * peak &&
                !detail::contained_in_input_flat_run(x, i, j)) {
                ++out.introduced_runs;
                out.introduced_samples += static_cast<long long>(j - i);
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
