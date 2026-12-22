#pragma once
#include <optional>

namespace rgsml::dsp::internal {
// NK1 scalar reference only. E and P are pooled raw FFT squared
// magnitude, not PSD. No profile, detector, STFT, local scope or policy.
[[nodiscard]] std::optional<double> noise_reference_gain(double energy,
    double profile,double minimum_gain,double frequency_weight) noexcept;
[[nodiscard]] std::optional<double> dehiss_reference_weight(double bin_hz,
    double sample_rate_hz,double low_hz,double high_hz) noexcept;
}
