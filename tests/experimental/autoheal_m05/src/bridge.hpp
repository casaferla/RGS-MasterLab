#pragma once
// C++17-facing bridge to the real 709 AutoHeal analysis/DSP primitives.
// Every function calls unmodified production code; no detector threshold,
// default, admission, authority or simplified repair substitute lives here.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace autoheal_m05 {

struct Pcm final {
    double fs = 48000.0;
    std::vector<std::vector<double>> ch;
    [[nodiscard]] int channels() const noexcept { return static_cast<int>(ch.size()); }
    [[nodiscard]] std::size_t frames() const noexcept { return ch.empty() ? 0U : ch[0].size(); }
};

struct PcmResult final {
    bool ok = false;
    std::string error;
    Pcm pcm;
};

struct DcObs final {
    bool ok = false;
    std::string error;
    std::vector<double> means; // one per channel
};

struct TruePeakResult final {
    bool ok = false;
    std::string error;
    double linear_peak = 0.0;
    bool has_db = false;
    double db_tp = 0.0;
};

struct H1Bin final { double requested_hz = 0.0, measured_hz = 0.0, psd = 0.0; };
struct H1Obs final {
    bool ok = false;
    std::string error;
    std::size_t begin = 0, frames = 0;
    double spacing_hz = 0.0;
    std::vector<H1Bin> bins;
};

struct RawSpectral final {
    bool valid = false;
    std::size_t begin = 0, length = 0;
    double flatness = 0.0, high_fraction = 0.0, curvature_outlier_density = 0.0;
};

struct RawShapeChannel final {
    bool ok = false;
    std::size_t frames = 0;
    double peak_fs = 0.0;
    std::size_t peak_frame = 0, peak_run_length = 0;
    std::size_t zero_frames = 0;
    double max_normalized_curvature = 0.0;
    std::size_t curvature_frame = 0;
    struct Run { std::size_t begin = 0, length = 0; double value = 0.0; };
    struct Curv { std::size_t frame = 0; double score = 0.0; };
    std::vector<Run> equal_runs;
    std::vector<Curv> curvature_peaks;
    std::vector<RawSpectral> spectral;
};
struct RawShapeObs final {
    bool ok = false;
    std::size_t channels = 0, frames = 0;
    std::vector<RawShapeChannel> ch;
};

struct NoiseProfileResult final {
    bool ok = false;
    std::string error;
    std::vector<double> profile;
};

struct EventRecord final { std::size_t channel = 0; std::int64_t begin = 0, end = 0; bool selected = false; };
struct ImpulseDomain final { std::size_t channel = 0; std::int64_t begin = 0, end = 0; };
struct ImpulseResult final {
    bool ok = false;
    std::string error;
    Pcm pcm;
};

struct DeclipRegionSpec final { std::size_t channel = 0; std::int64_t begin = 0, end = 0; int polarity = 0; };
struct DeclipRenderResult final {
    bool ok = false;
    bool declined = false;
    std::string error;
    int route = -1; // 0 hermite_support, 1 burg_bilateral, 2 hermite_local_fit, 3 hermite_lpc_guard
    Pcm pcm;
};

struct SelfTestResult final { std::string name; bool pass = false; std::string detail; };

DcObs bridge_observe_dc_mean(const Pcm& pcm, std::size_t begin, std::size_t end);
TruePeakResult bridge_true_peak(const Pcm& pcm);
PcmResult bridge_materialize_dc(const Pcm& input, std::size_t scope_begin, std::size_t scope_end,
    const std::vector<double>& offsets);
H1Obs bridge_observe_h1(const std::vector<double>& channel, std::size_t absolute_begin,
    double fs, std::size_t fft_size, const std::vector<double>& requested_hz);
RawShapeObs bridge_observe_raw_shape(const Pcm& pcm);
RawSpectral bridge_observe_spectral_window(const std::vector<double>& channel, std::size_t begin, double fs);

NoiseProfileResult bridge_noise_profile(const Pcm& pcm, std::int64_t window,
    std::int64_t support_begin, std::int64_t support_end, const std::vector<std::int64_t>& starts);
PcmResult bridge_noise_crop(const Pcm& pcm, std::int64_t window, const std::vector<double>& profile,
    double gmin, bool has_band, double band_lo, double band_hi);

PcmResult bridge_dehum_render(const Pcm& pcm, int routing, const std::vector<double>& freqs,
    double q, std::size_t region_begin, std::size_t region_end,
    std::int64_t left_ramp, std::int64_t right_ramp);

ImpulseResult bridge_impulse_render(const Pcm& pcm, const std::vector<EventRecord>& records,
    const std::vector<ImpulseDomain>& domains, bool singleton_record, bool decrackle_mode = false);

DeclipRenderResult bridge_declip_region(const Pcm& current, const std::vector<DeclipRegionSpec>& all_regions,
    std::size_t ordinal, const std::vector<double>& latent_lower, const std::vector<double>& latent_upper,
    const std::vector<double>& radii, const std::vector<double>& rail_magnitudes,
    std::size_t context_cap, std::size_t support_ratio, double ridge_relative,
    double hermite_peak_ratio, double hermite_energy_ratio,
    double fallback_peak_ratio, double fallback_energy_ratio);

// Real production protection/negative self-tests (cancellation, nonfinite,
// NEUTRAL bitwise identity, geometry refusal). No emulation or mock result.
std::vector<SelfTestResult> bridge_run_self_tests();
std::string bridge_sha256_hex(const std::string& text);

} // namespace autoheal_m05
