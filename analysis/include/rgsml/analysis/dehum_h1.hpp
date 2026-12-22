#pragma once

#include <atomic>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::analysis {

// H1 development observation, not a hum detector or a filter request.
// Absolute support is supplied by the caller via the selected channel span
// and its native starting frame. FFT bins describe a measurement grid only.
struct DehumH1Bin final {
    double requested_hz{};
    double measured_bin_hz{};
    double one_sided_psd{};
};

struct DehumH1Observation final {
    std::size_t absolute_begin{};
    std::size_t frame_count{};
    double sample_rate_hz{};
    double bin_spacing_hz{};
    std::vector<DehumH1Bin> bins;
};

// Scratch ownership and admission remain with the future Product coordinator.
// fft_size is a caller-provided bound, not an adopted window-size policy.
// No implicit frequency list, harmonics, classifier, routing, or PCM writes.
[[nodiscard]] std::optional<DehumH1Observation> observe_dehum_h1(
    std::span<const double> channel, std::size_t absolute_begin,
    double sample_rate_hz, std::size_t fft_size,
    std::span<const double> requested_hz,
    const std::atomic<bool>* cancellation = nullptr);

} // namespace rgsml::analysis
