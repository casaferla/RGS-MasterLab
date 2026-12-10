#pragma once
#include <atomic>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace rgsml::dsp::internal {
// Deliberately slow, isolated direct-DFT reference, not a production
// backend. Caller supplies an explicit computational window cap.
// No profile extraction policy, source binding or repair authority.
using NoiseReferenceBand=std::pair<double,double>;
[[nodiscard]] std::optional<std::vector<double>> noise_reference_profile(
    std::span<const std::span<const double>> input,double fs,
    std::int64_t window,std::int64_t support_begin,std::int64_t support_end,
    std::span<const std::int64_t> starts,std::int64_t window_cap,
    const std::atomic<bool>* cancellation=nullptr);
[[nodiscard]] std::optional<std::vector<std::vector<double>>> noise_reference_crop(
    std::span<const std::span<const double>> input,double fs,
    std::int64_t window,std::span<const double> profile,double minimum_gain,
    std::optional<NoiseReferenceBand> dehiss_band,std::int64_t crop_begin,
    std::int64_t crop_end,std::int64_t window_cap,
    const std::atomic<bool>* cancellation=nullptr);
}
