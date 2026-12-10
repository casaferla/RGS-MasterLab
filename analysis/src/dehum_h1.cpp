#include <rgsml/analysis/dehum_h1.hpp>
#include <rgsml/analysis/fft.hpp>
#include <rgsml/analysis/hann.hpp>

#include <cmath>
#include <complex>
#include <limits>
#include <utility>

namespace rgsml::analysis {

std::optional<DehumH1Observation> observe_dehum_h1(
    std::span<const double> channel, std::size_t absolute_begin,
    double sample_rate_hz, std::size_t fft_size,
    std::span<const double> requested_hz,
    const std::atomic<bool>* cancellation)
{
    const auto cancelled = [cancellation] {
        return cancellation && cancellation->load(std::memory_order_acquire);
    };
    const auto n = channel.size();
    // Require a full caller-selected support; no fabricated padding support.
    // Prevent overflow in the existing radix-2 loop and frame coordinates.
    if (cancelled() || n < 3 || fft_size < n ||
        (fft_size & (fft_size - 1)) != 0 ||
        fft_size > (std::numeric_limits<std::size_t>::max)() / 2 ||
        absolute_begin > (std::numeric_limits<std::size_t>::max)() - n ||
        !std::isfinite(sample_rate_hz) || sample_rate_hz <= 0.0 ||
        requested_hz.empty()) {
        return std::nullopt;
    }
    const double spacing = sample_rate_hz / static_cast<double>(fft_size);
    if (!std::isfinite(spacing) || spacing <= 0.0) return std::nullopt;
    for (const double f : requested_hz) {
        if (cancelled() || !std::isfinite(f) || f <= 0.0 ||
            f >= sample_rate_hz / 2.0) return std::nullopt;
        const double bin = std::round(f / spacing);
        // DC/Nyquist bins do not describe an interior-frequency observation.
        if (!std::isfinite(bin) || bin < 1.0 ||
            bin >= static_cast<double>(fft_size / 2)) return std::nullopt;
    }
    const auto hann = HannWindow::create(n);
    const double normalization = sample_rate_hz * hann.sum_w2;
    if (!std::isfinite(normalization) || normalization <= 0.0) return std::nullopt;
    std::vector<double> windowed(n);
    for (std::size_t i = 0; i < n; ++i) {
        if (cancelled() || !std::isfinite(channel[i])) return std::nullopt;
        windowed[i] = channel[i] * hann.window[i];
    }
    if (cancelled()) return std::nullopt;
    const Radix2Fft fft(fft_size);
    std::vector<std::complex<double>> spectrum(fft_size);
    if (cancelled()) return std::nullopt;
    fft.forward(windowed.data(), n, spectrum.data());
    if (cancelled()) return std::nullopt;
    DehumH1Observation result{absolute_begin, n, sample_rate_hz, spacing, {}};
    result.bins.reserve(requested_hz.size());
    for (const double f : requested_hz) {
        if (cancelled()) return std::nullopt;
        const auto k = static_cast<std::size_t>(std::round(f / spacing));
        const double psd = 2.0 * std::norm(spectrum[k]) / normalization;
        if (!std::isfinite(psd) || psd < 0.0) return std::nullopt;
        result.bins.push_back({f, static_cast<double>(k) * spacing, psd});
    }
    if (cancelled()) return std::nullopt;
    return result;
}

} // namespace rgsml::analysis
