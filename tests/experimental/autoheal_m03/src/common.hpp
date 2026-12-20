#pragma once

// RGS MasterLab - AutoHeal M03 experimental detector suite.
// Standalone C++17 experiment only. No productive source is modified.
// This file is deliberately independent of Qt, FFmpeg and ONNX Runtime.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace autoheal_m03 {

inline constexpr double kPi = 3.14159265358979323846;

enum class Detector : std::size_t {
    Dehum = 0,
    Dehiss,
    Declick,
    Decrackle,
    Denoise,
    DcOffset,
    Declip,
    Count
};

inline constexpr std::size_t kDetectorCount = static_cast<std::size_t>(Detector::Count);

inline const char* detector_name(Detector d) noexcept {
    switch (d) {
    case Detector::Dehum: return "Dehum";
    case Detector::Dehiss: return "Dehiss";
    case Detector::Declick: return "Declick";
    case Detector::Decrackle: return "Decrackle";
    case Detector::Denoise: return "Denoise";
    case Detector::DcOffset: return "DcOffset";
    case Detector::Declip: return "Declip";
    default: return "Invalid";
    }
}

enum class Decision { Bypass, ReviewOnly, RepairCandidate };

inline const char* decision_name(Decision d) noexcept {
    switch (d) {
    case Decision::Bypass: return "BYPASS";
    case Decision::ReviewOnly: return "REVIEW_ONLY";
    case Decision::RepairCandidate: return "REPAIR_CANDIDATE";
    default: return "INVALID";
    }
}

inline bool decision_flags(Decision d) noexcept {
    return d != Decision::Bypass;
}

struct EventSpan {
    double start_s{0.0};
    double end_s{0.0};
    int channel{0};
    double strength{0.0};

    double center_s() const noexcept { return 0.5 * (start_s + end_s); }
};

struct ScoreResult {
    bool valid{true};
    double score{0.0};
    std::vector<EventSpan> events;
};

struct Case {
    std::string id;
    std::string split;       // "calibration" or "test"
    std::string scenario;
    int sample_rate{48000};
    int channels{2};
    double duration_s{2.0};
    std::string level{"medium"};
    std::vector<std::vector<double>> channels_pcm; // [channel][frame]
    std::array<bool, kDetectorCount> truth{};
    std::array<std::vector<EventSpan>, kDetectorCount> expected_events;
    bool metrics_eligible{true};
};

// Deterministic SplitMix64 PRNG. Same seed -> identical signal everywhere.
class Rng final {
public:
    explicit Rng(std::uint64_t seed) : state_(seed) {}
    std::uint64_t next_u64() noexcept {
        std::uint64_t z = (state_ += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30U)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27U)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31U);
    }
    double uniform() noexcept { // [0, 1)
        return static_cast<double>(next_u64() >> 11U) * (1.0 / 9007199254740992.0);
    }
    double sym() noexcept { return uniform() * 2.0 - 1.0; }
    double range(double lo, double hi) noexcept { return lo + (hi - lo) * uniform(); }
    bool chance(double p) noexcept { return uniform() < p; }
    std::size_t index(std::size_t n) noexcept {
        return n == 0U ? 0U : static_cast<std::size_t>(next_u64() % n);
    }
    double gaussian() noexcept {
        // Sum of uniforms is sufficient for synthetic tests and fully portable.
        double s = 0.0;
        for (int i = 0; i < 8; ++i) s += uniform();
        return (s - 4.0) * 1.73205080756887719318;
    }
private:
    std::uint64_t state_;
};

inline double clampd(double v, double lo, double hi) noexcept {
    return std::max(lo, std::min(hi, v));
}

inline bool finite_signal(const Case& c) noexcept {
    for (const auto& ch : c.channels_pcm) {
        for (double v : ch) {
            if (!std::isfinite(v)) return false;
        }
    }
    return true;
}

inline double max_abs(const std::vector<double>& x) noexcept {
    double m = 0.0;
    for (double v : x) m = std::max(m, std::abs(v));
    return m;
}

inline double rms(const std::vector<double>& x) noexcept {
    if (x.empty()) return 0.0;
    double s = 0.0;
    for (double v : x) s += v * v;
    return std::sqrt(s / static_cast<double>(x.size()));
}

inline double median(std::vector<double> v) {
    if (v.empty()) return 0.0;
    const auto mid = v.size() / 2U;
    std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(mid), v.end());
    double m = v[mid];
    if ((v.size() % 2U) == 0U) {
        const auto maxLow = std::max_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(mid));
        m = 0.5 * (m + *maxLow);
    }
    return m;
}

inline double percentile(std::vector<double> v, double p) {
    if (v.empty()) return 0.0;
    p = clampd(p, 0.0, 1.0);
    const double pos = p * static_cast<double>(v.size() - 1U);
    const auto lo = static_cast<std::size_t>(std::floor(pos));
    const auto hi = static_cast<std::size_t>(std::ceil(pos));
    std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(lo), v.end());
    const double a = v[lo];
    if (lo == hi) return a;
    std::nth_element(v.begin() + static_cast<std::ptrdiff_t>(lo), v.begin() + static_cast<std::ptrdiff_t>(hi), v.end());
    const double b = v[hi];
    return a + (b - a) * (pos - static_cast<double>(lo));
}

// Portable iterative radix-2 FFT for experimental candidate detectors.
// The productive baseline calls the repository's actual Radix2Fft via
// observe_dehum_h1; this helper is only for experimental candidates.
class ExperimentFft final {
public:
    explicit ExperimentFft(std::size_t n) : n_(n), rev_(n), twiddle_(n / 2U) {
        std::size_t bits = 0;
        while ((std::size_t{1} << bits) < n_) ++bits;
        for (std::size_t i = 0; i < n_; ++i) {
            std::size_t r = 0;
            for (std::size_t b = 0; b < bits; ++b) {
                if ((i >> b) & 1U) r |= (std::size_t{1} << (bits - 1U - b));
            }
            rev_[i] = r;
        }
        for (std::size_t k = 0; k < n_ / 2U; ++k) {
            const double angle = -2.0 * 3.14159265358979323846 *
                static_cast<double>(k) / static_cast<double>(n_);
            twiddle_[k] = std::complex<double>(std::cos(angle), std::sin(angle));
        }
    }

    std::size_t size() const noexcept { return n_; }

    // input has n_ samples; output receives n_ complex bins.
    void forward(const double* input, std::complex<double>* output) const {
        for (std::size_t i = 0; i < n_; ++i) {
            output[rev_[i]] = std::complex<double>(input[i], 0.0);
        }
        for (std::size_t len = 2; len <= n_; len <<= 1U) {
            const std::size_t half = len / 2U;
            const std::size_t step = n_ / len;
            for (std::size_t i = 0; i < n_; i += len) {
                for (std::size_t j = 0; j < half; ++j) {
                    const auto u = output[i + j];
                    const auto v = output[i + j + half] * twiddle_[j * step];
                    output[i + j] = u + v;
                    output[i + j + half] = u - v;
                }
            }
        }
    }

    // Windowed power spectrum. The Hann window is generated per call to
    // keep the class small; n is typically 2k..32k and frame counts bounded.
    void power_spectrum(const double* input, std::size_t stride, double* power) const {
        thread_local std::vector<double> window;
        thread_local std::size_t cached_n = 0;
        if (cached_n != n_) {
            window.resize(n_);
            for (std::size_t i = 0; i < n_; ++i) {
                window[i] = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 *
                    static_cast<double>(i) / static_cast<double>(n_));
            }
            cached_n = n_;
        }
        std::vector<double> buf(n_);
        for (std::size_t i = 0; i < n_; ++i) buf[i] = input[i * stride] * window[i];
        std::vector<std::complex<double>> spec(n_);
        forward(buf.data(), spec.data());
        const std::size_t half = n_ / 2U + 1U;
        for (std::size_t k = 0; k < half; ++k) power[k] = std::norm(spec[k]);
    }

private:
    std::size_t n_;
    std::vector<std::size_t> rev_;
    std::vector<std::complex<double>> twiddle_;
};

inline std::size_t next_power_of_two(std::size_t v) noexcept {
    std::size_t p = 1;
    while (p < v && p < (std::size_t{1} << 30U)) p <<= 1U;
    return p;
}

} // namespace autoheal_m03
