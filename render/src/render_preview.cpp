#include <rgsml/render/render_preview.hpp>
#include <rgsml/render/compressor_telemetry_collector.hpp>
#include <rgsml/render/stereo_ms_execution_signature.hpp>

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/core/checked_integer.hpp>
#include <rgsml/core/error.hpp>
#include <rgsml/dsp/compressor_module.hpp>
#include <rgsml/dsp/compressor_parameters.hpp>
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/dynamic_eq_module.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/transient_shaper_module.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/imodule.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/stereo_ms_module.hpp>
#include <rgsml/dsp/streaming_true_peak_limiter_parameters.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace rgsml::render {
namespace {

constexpr auto kGainTypeId = "rgsml.dsp.gain";
constexpr auto kEqTypeId = "rgsml.dsp.parametric-eq";
constexpr auto kMbeqTypeId = "rgsml.dsp.multiband-eq";
constexpr auto kDynamicEqTypeId = "rgsml.dsp.dynamic-eq";
constexpr auto kTransientTypeId = "rgsml.dsp.transient-shaper";
constexpr auto kCompressorTypeId = "rgsml.dsp.compressor";
constexpr auto kStereoMsTypeId = "rgsml.dsp.stereo-ms";
constexpr auto kTruePeakLimiterTypeId = "rgsml.dsp.true-peak-limiter";
constexpr auto kStreamingTruePeakTypeId = "rgsml.dsp.streaming-true-peak-limiter";

struct PreparedModule final {
    std::unique_ptr<rgsml::dsp::IModule> instance;
    rgsml::dsp::ModuleInstanceId instance_id;
    std::string type_id;
    std::int64_t algorithmic_latency_frames{0};
    std::int64_t look_ahead_frames{0};
    std::int64_t effective_tail_frames{0};
};

[[nodiscard]] rgsml::core::Error render_error(
    rgsml::core::ErrorCode code,
    std::string category,
    std::string message)
{
    return rgsml::core::Error{
        code, std::move(message), {{"category", std::move(category)}}};
}

[[nodiscard]] const rgsml::dsp::ModuleExecutionBinding* find_binding(
    const RenderRequest& request,
    const rgsml::dsp::ModuleInstanceId& id) noexcept
{
    const auto bindings = request.bindings();
    const auto iterator = std::find_if(
        bindings.begin(),
        bindings.end(),
        [&id](const rgsml::dsp::ModuleExecutionBinding& binding) {
            return binding.instance_id == id;
        });
    return iterator == bindings.end() ? nullptr : std::addressof(*iterator);
}

[[nodiscard]] ModuleExecutionSignature make_dynamic_eq_signature(
    const rgsml::dsp::ModuleDescriptor& descriptor,
    const rgsml::dsp::ModuleInstanceId& id,
    const rgsml::dsp::DynamicEqParameters& parameters,
    bool bypass)
{
    std::vector<DynamicEqBandExecutionSignaturePayload> active;
    for(const auto& band:parameters.bands()) {
        const auto& spec=band.spec();
        if(spec.enabled)
            active.push_back(DynamicEqBandExecutionSignaturePayload{
                spec.filter_type,spec.routing,spec.shape,spec.control});
    }
    return ModuleExecutionSignature{
        id,std::string{kDynamicEqTypeId},
        std::string{descriptor.algorithm_version().value_or("1.0.0")},
        std::string{descriptor.parameter_schema_id().value_or(
            "rgsml.dsp.dynamic-eq.parameters/1.0.0")},
        bypass?ModuleExecutionDisposition::BYPASS_IDENTITY:
               ModuleExecutionDisposition::PROCESSED,
        DynamicEqExecutionSignaturePayload{std::move(active)}};
}

[[nodiscard]] ModuleExecutionSignature make_transient_shaper_signature(
    const rgsml::dsp::ModuleDescriptor& descriptor,
    const rgsml::dsp::ModuleInstanceId& id,
    const rgsml::dsp::TransientShaperParameters& p,bool bypass)
{
    return ModuleExecutionSignature{
        id,std::string{kTransientTypeId},
        std::string{descriptor.algorithm_version().value_or("1.0.0")},
        std::string{descriptor.parameter_schema_id().value_or(
            "rgsml.dsp.transient-shaper.parameters/1.0.0")},
        bypass?ModuleExecutionDisposition::BYPASS_IDENTITY:
               ModuleExecutionDisposition::PROCESSED,
        TransientShaperExecutionSignaturePayload{
            p.attack_amount_db()==0.0?0.0:p.attack_amount_db(),
            p.sustain_amount_db()==0.0?0.0:p.sustain_amount_db()}};
}

// Direct, integer Grid100 evaluation avoids cumulative rounding drift at
// non-10-divisible sample rates (e.g. 44105 Hz hop 4410, 4411, 4411, 4410).
[[nodiscard]] std::optional<std::int64_t> correlation_grid_offset(
    std::uint64_t index,
    std::uint64_t sample_rate) noexcept
{
    if (sample_rate == 0 ||
        index > std::numeric_limits<std::uint64_t>::max() / sample_rate) {
        return std::nullopt;
    }
    const auto numerator = index * sample_rate;
    auto rounded = numerator / 10U;
    const auto remainder = numerator % 10U;
    if (remainder > 5U || (remainder == 5U && (rounded % 2U) == 1U)) {
        ++rounded;
    }
    if (rounded > static_cast<std::uint64_t>(
                      std::numeric_limits<std::int64_t>::max())) {
        return std::nullopt;
    }
    return static_cast<std::int64_t>(rounded);
}

[[nodiscard]] StereoMsCorrelationWindow measure_centered_correlation(
    std::int64_t begin,
    std::int64_t end,
    std::span<const double> left,
    std::span<const double> right) noexcept
{
    StereoMsCorrelationWindow result{begin, end};
    const auto n = left.size();
    if (n == 0 || n != right.size()) {
        return result;
    }
    // Both passes use the same exact complete window; removing the local
    // means is mandatory, unlike raw Side-energy or RMS measurement.
    long double mean_left = 0.0L;
    long double mean_right = 0.0L;
    for (std::size_t i = 0; i < n; ++i) {
        mean_left += static_cast<long double>(left[i]);
        mean_right += static_cast<long double>(right[i]);
    }
    mean_left /= static_cast<long double>(n);
    mean_right /= static_cast<long double>(n);
    long double energy_l = 0.0L;
    long double energy_r = 0.0L;
    long double covariance = 0.0L;
    for (std::size_t i = 0; i < n; ++i) {
        const auto l = static_cast<long double>(left[i]) - mean_left;
        const auto r = static_cast<long double>(right[i]) - mean_right;
        energy_l += l * l;
        energy_r += r * r;
        covariance += l * r;
    }
    const auto denominator = std::sqrt(energy_l) * std::sqrt(energy_r);
    if (energy_l / static_cast<long double>(n) < 1e-10L
        || energy_r / static_cast<long double>(n) < 1e-10L
        || denominator < 1e-20L
        || !std::isfinite(denominator)) {
        return result;
    }
    long double value = covariance / denominator;
    if (std::isfinite(value) && (value < -1.0L || value > 1.0L)) {
        // At the exact +/-1 endpoints sqrt(E_L)*sqrt(E_R) can round
        // below |C| on either toolchain. Re-evaluate using the equivalent
        // nonnegative squared-distance identity, not a numeric clamp:
        // rho = sign(C) * (1 - sum((L' - sign(C)*sqrt(E_L/E_R)*R')^2)/(2*E_L)).
        const long double sign = covariance < 0.0L ? -1.0L : 1.0L;
        const long double scale = std::sqrt(energy_l / energy_r);
        long double squared_distance = 0.0L;
        if (std::isfinite(scale)) {
            for (std::size_t i = 0; i < n; ++i) {
                const auto l = static_cast<long double>(left[i]) - mean_left;
                const auto r = static_cast<long double>(right[i]) - mean_right;
                const auto difference = l - sign * scale * r;
                squared_distance += difference * difference;
            }
            value = sign * (1.0L - squared_distance / (2.0L * energy_l));
        }
    }
    if (!std::isfinite(value) || value < -1.0L || value > 1.0L) {
        // Bad arithmetic remains invalid; never silently clamp a
        // genuinely out-of-range result to a plausible correlation.
        return result;
    }
    result.validity = StereoMsCorrelationWindowValidity::VALID;
    result.rho = static_cast<double>(value);
    return result;
}

// Canonical Grid20 starts are anchored to the source's frame-zero domain.
// Round ties to even directly for each index; never sum rounded hops.
[[nodiscard]] std::optional<std::int64_t> density_grid_offset(
    std::uint64_t index, std::uint64_t fs) noexcept
{
    if (fs == 0 || index > std::numeric_limits<std::uint64_t>::max() / fs) {
        return std::nullopt;
    }
    const auto numerator = index * fs;
    auto rounded = numerator / 20U;
    const auto rem = numerator % 20U;
    if (rem > 10U || (rem == 10U && (rounded % 2U) == 1U)) {
        ++rounded;
    }
    if (rounded > static_cast<std::uint64_t>(
                      std::numeric_limits<std::int64_t>::max())) {
        return std::nullopt;
    }
    return static_cast<std::int64_t>(rounded);
}

void collect_stage_density(
    StereoMsStageOutputSidecar& capture,
    rgsml::audio::AudioBufferView output,
    std::int64_t source_origin,
    std::size_t max_telemetry_bytes)
{
    const auto fs = static_cast<std::uint64_t>(capture.sample_rate_hz);
    const auto requested_begin = capture.requested_begin_frame;
    const auto requested_end = capture.requested_end_frame;
    if (fs == 0 || source_origin > requested_begin
        || requested_begin >= requested_end || !output.channel(0)
        || !output.channel(1)) {
        return;
    }
    const auto first = output.absolute_start_frame().value();
    const auto last = output.absolute_end_frame().value();
    if (requested_begin < first || requested_end > last) {
        return; // no fabricated padding/partial prehistory
    }
    constexpr std::size_t kMaxDensityBytes = 32U * 1024U * 1024U;
    const auto used = capture.output_lr_frames.size() * sizeof(std::array<double, 2>)
        + capture.correlation_windows.size() * sizeof(StereoMsCorrelationWindow)
        + capture.side_low_windows.size() * sizeof(StereoMsSideLowWindow);
    const auto left_budget = max_telemetry_bytes > used
        ? max_telemetry_bytes - used : std::size_t{0};
    const auto capacity = std::min(kMaxDensityBytes, left_budget)
        / sizeof(StereoMsDensityBucket);
    if (capacity == 0) return;

    const auto left = *output.channel(0).value();
    const auto right = *output.channel(1).value();
    const auto delta = static_cast<std::uint64_t>(requested_begin - source_origin);
    const auto seconds = delta / fs;
    if (seconds > std::numeric_limits<std::uint64_t>::max() / 20U) return;
    auto j = seconds * 20U;
    // Conservative count estimate without multiplying huge absolute frame
    // ranges by 20 (which could overflow the timeline integer type).
    const auto support = static_cast<std::uint64_t>(
        requested_end - requested_begin);
    const auto whole_seconds = support / fs;
    const auto whole_buckets = whole_seconds >
        (std::numeric_limits<std::uint64_t>::max() - 24U) / 20U
        ? std::numeric_limits<std::uint64_t>::max()
        : whole_seconds * 20U + 24U;
    const auto nominal_count = static_cast<std::size_t>(
        std::min<std::uint64_t>(whole_buckets, capacity));
    capture.density_buckets.reserve(nominal_count);
    const double a = std::sqrt(2.0);
    const double inv_root2 = 1.0 / std::sqrt(2.0);
    bool omitted = false;
    while (true) {
        const auto off0 = density_grid_offset(j, fs);
        if (!off0 || j == std::numeric_limits<std::uint64_t>::max()) break;
        const auto off1 = density_grid_offset(j + 1U, fs);
        if (!off1) break;
        const auto start = rgsml::core::checked_add(source_origin, *off0);
        const auto stop = rgsml::core::checked_add(source_origin, *off1);
        if (!start || !stop) break;
        const auto begin = *start.value();
        const auto end = *stop.value();
        if (begin >= requested_end || end > requested_end) break;
        if (begin >= requested_begin && begin >= first && end <= last
            && begin < end) {
            if (capture.density_buckets.size() >= capacity) {
                omitted = true;
                break;
            }
            StereoMsDensityBucket bucket;
            bucket.begin_frame = begin;
            bucket.end_frame = end;
            const auto offset = static_cast<std::size_t>(begin - first);
            const auto count = static_cast<std::size_t>(end - begin);
            bucket.frame_count = static_cast<std::uint32_t>(count);
            double min_side = std::numeric_limits<double>::infinity();
            double max_side = -std::numeric_limits<double>::infinity();
            double min_mid = std::numeric_limits<double>::infinity();
            double max_mid = -std::numeric_limits<double>::infinity();
            double max_radius = -1.0;
            bool invalid = false;
            for (std::size_t k = 0; k < count; ++k) {
                const double l = left[offset + k];
                const double r = right[offset + k];
                const double side = (l - r) * inv_root2;
                const double mid = (l + r) * inv_root2;
                if (!std::isfinite(l) || !std::isfinite(r)
                    || !std::isfinite(side) || !std::isfinite(mid)) {
                    ++bucket.invalid_count;
                    invalid = true;
                    break;
                }
                ++bucket.valid_frame_count;
                if (std::abs(l) > 1.0 || std::abs(r) > 1.0) {
                    ++bucket.channel_overrange_count;
                }
                const auto absolute_frame = begin + static_cast<std::int64_t>(k);
                auto witness = [&](std::size_t slot) {
                    bucket.witnesses[slot] = {absolute_frame, side, mid, true};
                };
                // Silence remains a real mathematical extremum; only
                // display-side origin intensity suppresses zero vectors.
                if (side < min_side) { min_side = side; witness(0); }
                if (side > max_side) { max_side = side; witness(1); }
                if (mid < min_mid) { min_mid = mid; witness(2); }
                if (mid > max_mid) { max_mid = mid; witness(3); }
                const auto radius = std::hypot(side, mid);
                if (!std::isfinite(radius)) {
                    ++bucket.invalid_count;
                    invalid = true;
                    break;
                }
                if (radius > max_radius) { max_radius = radius; witness(4); }
                if (!bucket.witnesses[5].valid &&
                    ((l < 0.0 && r > 0.0) || (l > 0.0 && r < 0.0))) {
                    witness(5);
                }
                if (std::abs(side) > a || std::abs(mid) > a) {
                    ++bucket.overflow_count;
                    continue;
                }
                const double sx = std::floor(16.0 * side / a + 16.5);
                const double my = std::floor(16.0 * mid / a + 16.5);
                if (sx < 0.0 || sx > 32.0 || my < 0.0 || my > 32.0) {
                    ++bucket.invalid_count;
                    invalid = true;
                    break;
                }
                const auto x = static_cast<std::size_t>(sx);
                const auto y = static_cast<std::size_t>(my);
                ++bucket.occupancy[y * StereoMsDensityBucket::kGridSide + x];
                if (l == 0.0 && r == 0.0) ++bucket.zero_vector_count;
            }
            // A nonfinite sample or inconsistent quantizer fails closed
            // for this observation, without modifying the successful PCM.
            if (invalid) {
                capture.density_buckets.clear();
                capture.density_status = StereoMsDensityStatus::UNAVAILABLE;
                return;
            }
            capture.density_buckets.push_back(std::move(bucket));
        }
        ++j;
    }
    if (!capture.density_buckets.empty()) {
        capture.density_status = omitted
            ? StereoMsDensityStatus::PARTIAL : StereoMsDensityStatus::COMPLETE;
    }
}

void collect_stage_correlation(
    StereoMsStageOutputSidecar& capture,
    rgsml::audio::AudioBufferView output,
    std::int64_t source_origin,
    std::size_t max_telemetry_bytes)
{
    const auto fs = static_cast<std::uint64_t>(capture.sample_rate_hz);
    const auto requested_begin = capture.requested_begin_frame;
    const auto requested_end = capture.requested_end_frame;
    if (fs == 0 || source_origin > requested_begin
        || requested_begin >= requested_end || !output.channel(0)
        || !output.channel(1)) {
        return;
    }
    constexpr std::size_t kMaxCorrelationBytes = 64U * 1024U;
    const auto used_capture_bytes =
        capture.output_lr_frames.size() * sizeof(std::array<double, 2>);
    const auto remaining_budget = max_telemetry_bytes > used_capture_bytes
        ? max_telemetry_bytes - used_capture_bytes : 0U;
    const auto capacity = std::min(kMaxCorrelationBytes, remaining_budget)
        / sizeof(StereoMsCorrelationWindow);
    if (capacity == 0) {
        return;
    }
    const auto count = static_cast<std::int64_t>((2U * fs + 2U) / 5U);
    if (count < 1 || requested_end - requested_begin < count) {
        return;
    }

    const auto left = *output.channel(0).value();
    const auto right = *output.channel(1).value();
    const auto origin = output.absolute_start_frame().value();
    const auto upper = output.absolute_end_frame().value();
    const auto delta = static_cast<std::uint64_t>(requested_begin - source_origin);
    // Start near the first eligible grid point without iterating the whole
    // track's history (a preview can begin far beyond the source start).
    const auto whole_seconds = delta / fs;
    if (whole_seconds > std::numeric_limits<std::uint64_t>::max() / 10U) {
        return;
    }
    auto j = whole_seconds * 10U;
    capture.correlation_windows.reserve(std::min<std::size_t>(capacity, 256U));
    bool omitted_windows = false;
    while (true) {
        const auto hop = correlation_grid_offset(j, fs);
        if (!hop) {
            break;
        }
        const auto absolute_start = rgsml::core::checked_add(
            source_origin, *hop);
        if (!absolute_start) {
            break;
        }
        const auto begin = *absolute_start.value();
        if (begin >= requested_end || requested_end - begin < count) {
            break;
        }
        if (begin >= requested_begin && begin >= origin
            && upper - begin >= count) {
            if (capture.correlation_windows.size() >= capacity) {
                omitted_windows = true;
                break;
            }
            const auto offset = static_cast<std::size_t>(begin - origin);
            const auto n = static_cast<std::size_t>(count);
            capture.correlation_windows.push_back(
                measure_centered_correlation(
                    begin, begin + count,
                    left.subspan(offset, n), right.subspan(offset, n)));
        }
        if (j == std::numeric_limits<std::uint64_t>::max()) {
            break;
        }
        ++j;
    }
    if (!capture.correlation_windows.empty()) {
        capture.correlation_status = omitted_windows
            ? StereoMsCorrelationStatus::PARTIAL
            : StereoMsCorrelationStatus::COMPLETE;
    }
}

// Source-timeline Side Low RMS; the ring is 400 ms, not full audio PCM.
// All memory is reserved BEFORE the DSP process loop and callbacks are noexcept.
class SideLowWindowCollector final : public rgsml::dsp::IStereoMsSideLowTelemetrySink {
public:
    SideLowWindowCollector(std::int64_t origin, std::int64_t requested_begin,
        std::int64_t requested_end, std::uint32_t fs, std::size_t budget)
        : origin_(origin), requested_begin_(requested_begin),
          requested_end_(requested_end), sample_rate_(fs), expected_frame_(origin)
    {
        constexpr std::size_t kMaxRingBytes = 4U * 1024U * 1024U;
        constexpr std::size_t kMaxResultsBytes = 64U * 1024U;
        constexpr std::size_t kEarlierSidecarBudget = 128U * 1024U;
        if (fs == 0 || requested_end <= requested_begin) {
            return;
        }
        const auto count = (2ULL * fs + 2ULL) / 5ULL;
        if (count == 0 || count > kMaxRingBytes / sizeof(std::array<double, 2>)
            || requested_end - requested_begin < static_cast<std::int64_t>(count)) {
            return;
        }
        const auto ring_bytes = static_cast<std::size_t>(count) * sizeof(std::array<double, 2>);
        if (budget <= kEarlierSidecarBudget || ring_bytes > budget - kEarlierSidecarBudget) {
            return;
        }
        const auto remaining = budget - kEarlierSidecarBudget - ring_bytes;
        capacity_ = std::min(kMaxResultsBytes, remaining) / sizeof(StereoMsSideLowWindow);
        if (capacity_ == 0) {
            return;
        }
        try {
            ring_.resize(static_cast<std::size_t>(count));
            windows_.reserve(capacity_);
            enabled_ = true;
        } catch (...) {
            ring_.clear();
            windows_.clear();
            enabled_ = false;
        }
    }

    void push_side_low_frame(
        std::int64_t frame, double before, double after) noexcept override
    {
        if (!enabled_) return;
        if (frame != expected_frame_ || !std::isfinite(before) || !std::isfinite(after)
            || frame == std::numeric_limits<std::int64_t>::max()) {
            enabled_ = false;
            windows_.clear();
            return;
        }
        ++expected_frame_;
        ring_[cursor_] = {before, after};
        cursor_ = (cursor_ + 1) % ring_.size();
        if (seen_ < ring_.size()) ++seen_;
        if (seen_ < ring_.size()) return;

        // The earliest complete 400-ms window closes at origin + N.
        // Each later start is computed directly from Grid100, never by
        // adding rounded hop values to a previous frame.
        while (!truncated_) {
            const auto offset = correlation_grid_offset(grid_index_, sample_rate_);
            if (!offset || *offset < 0 ||
                origin_ > std::numeric_limits<std::int64_t>::max() - *offset) {
                enabled_ = false;
                windows_.clear();
                return;
            }
            const auto start = origin_ + *offset;
            const auto duration = static_cast<std::int64_t>(ring_.size());
            if (start > std::numeric_limits<std::int64_t>::max() - duration) {
                enabled_ = false;
                windows_.clear();
                return;
            }
            const auto end = start + duration;
            if (end > expected_frame_) break;
            if (start >= requested_begin_ && end <= requested_end_) {
                if (windows_.size() == capacity_) {
                    truncated_ = true;
                    break;
                }
                long double before_square_sum = 0.0L;
                long double after_square_sum = 0.0L;
                for (const auto& point : ring_) {
                    const auto b = static_cast<long double>(point[0]);
                    const auto a = static_cast<long double>(point[1]);
                    before_square_sum += b * b;
                    after_square_sum += a * a;
                }
                const auto n = static_cast<long double>(ring_.size());
                const double rms_before = static_cast<double>(
                    std::sqrt(before_square_sum / n));
                const double rms_after = static_cast<double>(
                    std::sqrt(after_square_sum / n));
                if (!std::isfinite(rms_before) || !std::isfinite(rms_after)) {
                    enabled_ = false;
                    windows_.clear();
                    return;
                }
                windows_.push_back(
                    StereoMsSideLowWindow{start, end, rms_before, rms_after});
            }
            if (grid_index_ == std::numeric_limits<std::uint64_t>::max()) {
                enabled_ = false;
                windows_.clear();
                return;
            }
            ++grid_index_;
        }
    }

    [[nodiscard]] StereoMsSideLowStatus status() const noexcept
    {
        if (!enabled_ || windows_.empty()) return StereoMsSideLowStatus::UNAVAILABLE;
        return truncated_ ? StereoMsSideLowStatus::PARTIAL
                          : StereoMsSideLowStatus::COMPLETE;
    }

    [[nodiscard]] std::vector<StereoMsSideLowWindow> take_windows() noexcept
    {
        return std::move(windows_);
    }

private:
    std::int64_t origin_{0}, requested_begin_{0}, requested_end_{0};
    std::uint64_t sample_rate_{0};
    std::int64_t expected_frame_{0};
    std::uint64_t grid_index_{0};
    std::vector<std::array<double, 2>> ring_;
    std::vector<StereoMsSideLowWindow> windows_;
    std::size_t cursor_{0}, seen_{0}, capacity_{0};
    bool enabled_{false}, truncated_{false};
};

[[nodiscard]] rgsml::core::Status copy_audio(
    rgsml::audio::AudioBufferView input,
    rgsml::audio::MutableAudioBufferView output)
{
    if (input.format() != output.format()
        || input.frame_count() != output.frame_count()) {
        return rgsml::core::Status::failure(render_error(
            rgsml::core::ErrorCode::InvalidArgument,
            "INVALID_RENDER_COPY",
            "Render Preview copy views do not match."));
    }
    for (std::size_t channel = 0; channel < input.format().channel_count(); ++channel) {
        const auto source = *input.channel(channel).value();
        auto destination = *output.channel(channel).value();
        std::copy(source.begin(), source.end(), destination.begin());
    }
    return rgsml::core::Status::success();
}

}  // namespace

rgsml::core::Result<RenderResult> render_preview(
    const RenderRequest& request,
    const rgsml::dsp::ModuleRegistry& registry)
{
    try {
        const auto source = request.source();
        const auto window = request.render_window();
        const auto range_length = window.length();
        if (!range_length) {
            return rgsml::core::Result<RenderResult>::failure(*range_length.error());
        }

        std::vector<PreparedModule> modules;
        std::vector<ModuleExecutionSignature> signatures;
        modules.reserve(request.chain_instances().size());
        signatures.reserve(request.bindings().size());

        const rgsml::dsp::DspProcessSpec process_spec{
            source.format(),
            source.timebase().frame_domain_id(),
            request.maximum_block_frames()};

        std::int64_t cumulative_latency = 0;

        for (const auto& instance : request.chain_instances()) {
            const auto descriptor = registry.find_descriptor(instance.module_type_id());
            if (!descriptor) {
                return rgsml::core::Result<RenderResult>::failure(*descriptor.error());
            }

            // M17 Core-first has a real factory, but that does NOT authorize
            // execution in Source-processing-rate Render Preview. The core
            // requires OUTPUT_RATE input and strict EOS D-frame drain; this
            // renderer has neither the terminal typed-binding authority nor
            // the proven post-trim/GR realization owner yet. Fail *before*
            // factory creation, even if someone mistakenly activates M17.
            // Its bypassed terminal node remains an exact audio identity.
            if (instance.module_type_id() == kTruePeakLimiterTypeId
                && instance.active()) {
                return rgsml::core::Result<RenderResult>::failure(render_error(
                    rgsml::core::ErrorCode::UnsupportedOperation,
                    "M17_OUTPUT_RATE_RENDER_NOT_INTEGRATED",
                    "Active True Peak Limiter requires the qualified terminal OUTPUT_RATE renderer, typed Ceiling binding and real EOS/GR provenance."));
            }

            // M15-B2c: Stereo/M-S uses only its exact immutable typed binding.
            // Never call the generic default factory for this module.
            const bool is_gain = (instance.module_type_id() == kGainTypeId);
            const bool is_mbeq = (instance.module_type_id() == kMbeqTypeId);
            const bool is_eq = (instance.module_type_id() == kEqTypeId);
            const bool is_dynamic_eq = (instance.module_type_id() == kDynamicEqTypeId);
            const bool is_transient = (instance.module_type_id() == kTransientTypeId);
            const bool is_compressor = (instance.module_type_id() == kCompressorTypeId);
            const bool is_stereo_ms = (instance.module_type_id() == kStereoMsTypeId);
            const bool is_streaming_p2 = (instance.module_type_id() == kStreamingTruePeakTypeId);
            const bool is_parameterized = is_gain || is_eq || is_mbeq || is_dynamic_eq || is_transient || is_compressor
                || is_stereo_ms || is_streaming_p2;

            if (!instance.active() && is_streaming_p2) {
            const auto* binding = find_binding(request, instance.instance_id());
            const auto* parameters = binding
                ? std::get_if<rgsml::dsp::StreamingTruePeakLimiterParameters>(&binding->parameters)
                : nullptr;
            if (!parameters) {
                return rgsml::core::Result<RenderResult>::failure(render_error(
                    rgsml::core::ErrorCode::InvalidArgument,
                    "MISSING_P2_PARAMETER_BINDING",
                    "Streaming True Peak Limiter must have an authentic typed P2 binding."));
            }
            signatures.push_back(ModuleExecutionSignature{
                instance.instance_id(),
                std::string{kStreamingTruePeakTypeId},
                std::string{descriptor.value()->get().algorithm_version().value_or("0.1.0-preview")},
                std::string{descriptor.value()->get().parameter_schema_id().value_or(
                    "rgsml.dsp.streaming-true-peak-limiter.parameters/0.1.0")},
                ModuleExecutionDisposition::BYPASS_IDENTITY,
                StreamingTruePeakLimiterExecutionSignaturePayload{
                    parameters->ceiling_db_tp(),parameters->drive_db(),
                    parameters->margin_percent()}});
            continue;
            }

            if (!instance.active()) {
                if (is_parameterized) {
                    const auto* binding = find_binding(request, instance.instance_id());
                    if (binding == nullptr) {
                        return rgsml::core::Result<RenderResult>::failure(render_error(
                            rgsml::core::ErrorCode::InvalidArgument,
                            "MISSING_PARAMETER_BINDING",
                            "A bypassed parameterized module has no immutable binding."));
                    }
                    if (is_stereo_ms) {
                        const auto* parameters = std::get_if<rgsml::dsp::StereoMsParameters>(
                            &binding->parameters);
                        if (parameters == nullptr) {
                            return rgsml::core::Result<RenderResult>::failure(render_error(
                                rgsml::core::ErrorCode::InvalidArgument,
                                "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                                "Stereo/M-S requires a typed StereoMsParameters binding."));
                        }
                        auto signature = make_stereo_ms_execution_signature(
                            descriptor.value()->get(), instance.instance_id(),
                            *parameters, source.format().channel_layout(), true);
                        if (!signature) {
                            return rgsml::core::Result<RenderResult>::failure(*signature.error());
                        }
                        signatures.push_back(std::move(*signature.value()));
                    } else if (is_gain) {
                        const auto* gain_params = std::get_if<rgsml::dsp::GainParameters>(&binding->parameters);
                        signatures.push_back(ModuleExecutionSignature{
                            instance.instance_id(),
                            std::string{kGainTypeId},
                            std::string{descriptor.value()->get().algorithm_version().value_or("1.0.0")},
                            std::string{descriptor.value()->get().parameter_schema_id().value_or("rgsml.dsp.gain.parameters/1.0.0")},
                            ModuleExecutionDisposition::BYPASS_IDENTITY,
                            GainExecutionSignaturePayload{gain_params->gain_db()}});
                    } else if (is_mbeq) {
                        const auto* params = std::get_if<rgsml::dsp::MultiBandEqParameters>(&binding->parameters);
                        if (!params || !descriptor.value()->get().algorithm_version() ||
                            !descriptor.value()->get().parameter_schema_id())
                            return rgsml::core::Result<RenderResult>::failure(render_error(
                                rgsml::core::ErrorCode::InvalidArgument, "MBEQ_TYPED_SIGNATURE_INVALID",
                                "MBEQ requires typed parameters and exact descriptor identity."));
                        std::vector<EqBandSignaturePayload> enabled_bands;
                        for (const auto& band : params->bands())
                            if (band.enabled())
                                enabled_bands.push_back({band.filter_type(),band.routing(),band.payload()});
                        signatures.push_back(ModuleExecutionSignature{
                            instance.instance_id(),std::string{kMbeqTypeId},
                            std::string{*descriptor.value()->get().algorithm_version()},
                            std::string{*descriptor.value()->get().parameter_schema_id()},
                            ModuleExecutionDisposition::BYPASS_IDENTITY,
                            ParametricEqExecutionSignaturePayload{std::move(enabled_bands)}});
                    } else if (is_eq) {
                        const auto* eq_params = std::get_if<rgsml::dsp::ParametricEqParameters>(&binding->parameters);
                        std::vector<EqBandSignaturePayload> enabled_bands;
                        for (const auto& band : eq_params->bands()) {
                            if (band.enabled()) {
                                enabled_bands.push_back(EqBandSignaturePayload{
                                    band.filter_type(),
                                    band.routing(),
                                    band.payload()});
                            }
                        }
                        signatures.push_back(ModuleExecutionSignature{
                            instance.instance_id(),
                            std::string{kEqTypeId},
                            std::string{descriptor.value()->get().algorithm_version().value_or("1.0.0")},
                            std::string{descriptor.value()->get().parameter_schema_id().value_or("rgsml.dsp.parametric-eq.parameters/1.0.0")},
                            ModuleExecutionDisposition::BYPASS_IDENTITY,
                            ParametricEqExecutionSignaturePayload{std::move(enabled_bands)}});
                    } else if (is_dynamic_eq) {
                        const auto* parameters=std::get_if<rgsml::dsp::DynamicEqParameters>(
                            &binding->parameters);
                        if(!parameters)
                            return rgsml::core::Result<RenderResult>::failure(render_error(
                                rgsml::core::ErrorCode::InvalidArgument,
                                "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                                "Bypassed Dynamic EQ requires typed parameters."));
                        signatures.push_back(make_dynamic_eq_signature(
                            descriptor.value()->get(),instance.instance_id(),
                            *parameters,true));
                    } else if (is_transient) {
                        const auto* params=std::get_if<rgsml::dsp::TransientShaperParameters>(
                            &binding->parameters);
                        if(!params)return rgsml::core::Result<RenderResult>::failure(
                            render_error(rgsml::core::ErrorCode::InvalidArgument,
                                "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                                "Bypassed Transient Shaper needs two-control typed binding."));
                        signatures.push_back(make_transient_shaper_signature(
                            descriptor.value()->get(),instance.instance_id(),
                            *params,true));
                    } else if (is_compressor) {
                        const auto* comp_params = std::get_if<rgsml::dsp::CompressorParameters>(&binding->parameters);
                        const bool is_mono = (source.format().channel_layout() == rgsml::audio::ChannelLayout::MONO_C);
                        // Keep the variant construction fully initialized; mono has no effective link.
                        signatures.push_back(ModuleExecutionSignature{
                            instance.instance_id(),
                            std::string{kCompressorTypeId},
                            std::string{descriptor.value()->get().algorithm_version().value_or("1.0.0")},
                            std::string{descriptor.value()->get().parameter_schema_id().value_or("rgsml.dsp.compressor.parameters/1.0.0")},
                            ModuleExecutionDisposition::BYPASS_IDENTITY,
                            CompressorExecutionSignaturePayload{
                                comp_params->detector_mode(),
                                std::optional<rgsml::dsp::CompressorChannelLink>{comp_params->channel_link()},
                                comp_params->threshold_dbfs(),
                                comp_params->ratio(),
                                comp_params->knee_db(),
                                comp_params->attack_ms(),
                                comp_params->release_ms(),
                                comp_params->rms_time_constant_ms(),
                                comp_params->look_ahead_ms(),
                                comp_params->mix_percent(),
                                comp_params->makeup_gain_db()}});
                        if (is_mono) {
                            std::get<CompressorExecutionSignaturePayload>(signatures.back().payload).channel_link.reset();
                        }
                    }
                }
                continue;
            }

            if (!registry.has_factory(instance.module_type_id())) {
                return rgsml::core::Result<RenderResult>::failure(render_error(
                    rgsml::core::ErrorCode::UnsupportedOperation,
                    "MODULE_IMPLEMENTATION_UNAVAILABLE",
                    "An active chain node has no production implementation."));
            }

            const auto* binding = find_binding(request, instance.instance_id());
            if (is_parameterized && binding == nullptr) {
                return rgsml::core::Result<RenderResult>::failure(render_error(
                    rgsml::core::ErrorCode::UnsupportedOperation,
                    "MODULE_IMPLEMENTATION_UNAVAILABLE",
                    "An active chain node has no parameter binding."));
            }

            auto module = (binding != nullptr)
                ? registry.create_module(instance.module_type_id(), binding->parameters)
                : registry.create_module(instance.module_type_id());
            if (!module) {
                return rgsml::core::Result<RenderResult>::failure(*module.error());
            }

            // Enabled C01 has conditional, state/input-bound finite-memory
            // certificates. This renderer cannot claim a fabricated 0-frame
            // pre-context for a selected region. The only valid opt-in path
            // here is exact execution from genuine programme frame zero
            // through its true end, with no approximate random-access seek.
            if (is_dynamic_eq && (source.absolute_start_frame().value()!=0
                || window!=source.absolute_range())) {
                return rgsml::core::Result<RenderResult>::failure(render_error(
                    rgsml::core::ErrorCode::UnsupportedOperation,
                    "DYNAMIC_EQ_FULL_PREFIX_REQUIRED",
                    "Active C01 RenderPreview requires exact full-programme source from frame zero; arbitrary partial-region context is not certified."));
            }
            if(is_transient &&(source.absolute_start_frame().value()!=0
                ||window!=source.absolute_range())) {
                return rgsml::core::Result<RenderResult>::failure(
                    render_error(rgsml::core::ErrorCode::UnsupportedOperation,
                        "TRANSIENT_SHAPER_EXACT_PREFIX_REQUIRED",
                        "M03 causal modulation requires the real source prefix; this offline adapter only accepts whole-programme replay."));
            }
            // Local full-prefix scheduler bounds. These are NOT module
            // DYN_EQ_EFFECTIVE_MEMORY_V1 certificate values and MUST NOT
            // be reused by arbitrary seek/region/tail rendering. C01's
            // accepted latency/lookahead is zero and programme N->N.
            const auto z=*rgsml::core::FrameCount::create(0).value();
            auto requirements=is_dynamic_eq
                ?rgsml::core::Result<rgsml::dsp::DspRuntimeRequirements>::success(
                    rgsml::dsp::DspRuntimeRequirements{
                        rgsml::dsp::DspExecutionModel::STREAMING_CAUSAL,
                        z,z,z,z,z,false})
                :(*module.value())->runtime_requirements(process_spec);
            if (!requirements) {
                return rgsml::core::Result<RenderResult>::failure(*requirements.error());
            }
            const auto& required = *requirements.value();
            if (required.execution_model != rgsml::dsp::DspExecutionModel::STREAMING_CAUSAL
                || required.requires_prepass) {
                return rgsml::core::Result<RenderResult>::failure(render_error(
                    rgsml::core::ErrorCode::UnsupportedOperation,
                    "UNSUPPORTED_RENDER_REQUIREMENTS",
                    "Render Preview accepts only streaming-causal modules without prepass."));
            }

            const auto module_latency = required.algorithmic_latency_frames.value();

            const auto next_cum_res = rgsml::core::checked_add(cumulative_latency, module_latency);
            if (!next_cum_res) {
                return rgsml::core::Result<RenderResult>::failure(*next_cum_res.error());
            }
            cumulative_latency = *next_cum_res.value();

            // Only an explicitly observed, active native instance receives a
            // borrowed render-local sink. Ordinary search requests have none.
            if(auto* observation=request.linked_activity()) {
                if(is_dynamic_eq) {
                    if(auto* typed=dynamic_cast<rgsml::dsp::DynamicEqModule*>(
                            module.value()->get()))
                        static_cast<void>(typed->set_activity_sink(
                            observation->dynamic_eq_sink(instance.instance_id())));
                } else if(is_transient) {
                    if(auto* typed=dynamic_cast<rgsml::dsp::TransientShaperModule*>(
                            module.value()->get()))
                        static_cast<void>(typed->set_activity_sink(
                            observation->transient_shaper_sink(instance.instance_id())));
                }
            }
            auto prepared = (*module.value())->prepare(process_spec);
            if (!prepared) {
                return rgsml::core::Result<RenderResult>::failure(*prepared.error());
            }
            (*module.value())->reset();
            modules.push_back(PreparedModule{
                std::move(*module.value()),
                instance.instance_id(),
                std::string{instance.module_type_id()},
                required.algorithmic_latency_frames.value(),
                required.look_ahead_frames.value(),
                required.effective_tail_frames.value()});


            if (is_streaming_p2) {
                const auto* parameters = binding
                    ? std::get_if<rgsml::dsp::StreamingTruePeakLimiterParameters>(&binding->parameters)
                    : nullptr;
                if (!parameters) {
                    return rgsml::core::Result<RenderResult>::failure(render_error(
                        rgsml::core::ErrorCode::InvalidArgument,
                        "MISSING_P2_PARAMETER_BINDING",
                        "Active P2 lacks a typed source-bound parameter payload."));
                }
                signatures.push_back(ModuleExecutionSignature{
                    instance.instance_id(),std::string{kStreamingTruePeakTypeId},
                    std::string{descriptor.value()->get().algorithm_version().value_or("0.1.0-preview")},
                    std::string{descriptor.value()->get().parameter_schema_id().value_or(
                        "rgsml.dsp.streaming-true-peak-limiter.parameters/0.1.0")},
                    ModuleExecutionDisposition::PROCESSED,
                    StreamingTruePeakLimiterExecutionSignaturePayload{
                        parameters->ceiling_db_tp(),parameters->drive_db(),
                        parameters->margin_percent()}});
            }

            if (is_stereo_ms) {
                const auto* parameters = std::get_if<rgsml::dsp::StereoMsParameters>(
                    &binding->parameters);
                if (parameters == nullptr) {
                    return rgsml::core::Result<RenderResult>::failure(render_error(
                        rgsml::core::ErrorCode::InvalidArgument,
                        "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                        "Stereo/M-S requires a typed StereoMsParameters binding."));
                }
                auto signature = make_stereo_ms_execution_signature(
                    descriptor.value()->get(), instance.instance_id(),
                    *parameters, source.format().channel_layout(), false);
                if (!signature) {
                    return rgsml::core::Result<RenderResult>::failure(*signature.error());
                }
                signatures.push_back(std::move(*signature.value()));
            } else if (is_gain) {
                const auto* gain_params = std::get_if<rgsml::dsp::GainParameters>(&binding->parameters);
                signatures.push_back(ModuleExecutionSignature{
                    instance.instance_id(),
                    std::string{kGainTypeId},
                    std::string{descriptor.value()->get().algorithm_version().value_or("1.0.0")},
                    std::string{descriptor.value()->get().parameter_schema_id().value_or("rgsml.dsp.gain.parameters/1.0.0")},
                    ModuleExecutionDisposition::PROCESSED,
                    GainExecutionSignaturePayload{gain_params->gain_db()}});
            } else if (is_mbeq) {
                const auto* params = std::get_if<rgsml::dsp::MultiBandEqParameters>(&binding->parameters);
                if (!params || !descriptor.value()->get().algorithm_version() ||
                    !descriptor.value()->get().parameter_schema_id())
                    return rgsml::core::Result<RenderResult>::failure(render_error(
                        rgsml::core::ErrorCode::InvalidArgument, "MBEQ_TYPED_SIGNATURE_INVALID",
                        "MBEQ requires typed parameters and exact descriptor identity."));
                std::vector<EqBandSignaturePayload> enabled_bands;
                for (const auto& band : params->bands())
                    if (band.enabled())
                        enabled_bands.push_back({band.filter_type(),band.routing(),band.payload()});
                signatures.push_back(ModuleExecutionSignature{
                    instance.instance_id(),std::string{kMbeqTypeId},
                    std::string{*descriptor.value()->get().algorithm_version()},
                    std::string{*descriptor.value()->get().parameter_schema_id()},
                    ModuleExecutionDisposition::PROCESSED,
                    ParametricEqExecutionSignaturePayload{std::move(enabled_bands)}});
            } else if (is_eq) {
                const auto* eq_params = std::get_if<rgsml::dsp::ParametricEqParameters>(&binding->parameters);
                std::vector<EqBandSignaturePayload> enabled_bands;
                for (const auto& band : eq_params->bands()) {
                    if (band.enabled()) {
                        enabled_bands.push_back(EqBandSignaturePayload{
                            band.filter_type(),
                            band.routing(),
                            band.payload()});
                    }
                }
                signatures.push_back(ModuleExecutionSignature{
                    instance.instance_id(),
                    std::string{kEqTypeId},
                    std::string{descriptor.value()->get().algorithm_version().value_or("1.0.0")},
                    std::string{descriptor.value()->get().parameter_schema_id().value_or("rgsml.dsp.parametric-eq.parameters/1.0.0")},
                    ModuleExecutionDisposition::PROCESSED,
                    ParametricEqExecutionSignaturePayload{std::move(enabled_bands)}});
            } else if (is_dynamic_eq) {
                const auto* parameters=std::get_if<rgsml::dsp::DynamicEqParameters>(
                    &binding->parameters);
                if(!parameters)
                    return rgsml::core::Result<RenderResult>::failure(render_error(
                        rgsml::core::ErrorCode::InvalidArgument,
                        "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                        "Active Dynamic EQ requires typed parameters."));
                signatures.push_back(make_dynamic_eq_signature(
                    descriptor.value()->get(),instance.instance_id(),
                    *parameters,false));
            } else if (is_transient) {
                const auto* params=std::get_if<rgsml::dsp::TransientShaperParameters>(
                    &binding->parameters);
                if(!params)return rgsml::core::Result<RenderResult>::failure(
                    render_error(rgsml::core::ErrorCode::InvalidArgument,
                        "MODULE_PARAMETER_PAYLOAD_MISMATCH",
                        "Active Transient Shaper needs typed two-control binding."));
                signatures.push_back(make_transient_shaper_signature(
                    descriptor.value()->get(),instance.instance_id(),
                    *params,false));
            } else if (is_compressor) {
                const auto* comp_params = std::get_if<rgsml::dsp::CompressorParameters>(&binding->parameters);
                const bool is_mono = (source.format().channel_layout() == rgsml::audio::ChannelLayout::MONO_C);
                // Keep the variant construction fully initialized; mono has no effective link.
                signatures.push_back(ModuleExecutionSignature{
                    instance.instance_id(),
                    std::string{kCompressorTypeId},
                    std::string{descriptor.value()->get().algorithm_version().value_or("1.0.0")},
                    std::string{descriptor.value()->get().parameter_schema_id().value_or("rgsml.dsp.compressor.parameters/1.0.0")},
                    ModuleExecutionDisposition::PROCESSED,
                    CompressorExecutionSignaturePayload{
                        comp_params->detector_mode(),
                        std::optional<rgsml::dsp::CompressorChannelLink>{comp_params->channel_link()},
                        comp_params->threshold_dbfs(),
                        comp_params->ratio(),
                        comp_params->knee_db(),
                        comp_params->attack_ms(),
                        comp_params->release_ms(),
                        comp_params->rms_time_constant_ms(),
                        comp_params->look_ahead_ms(),
                        comp_params->mix_percent(),
                        comp_params->makeup_gain_db()}});
                if (is_mono) {
                    std::get<CompressorExecutionSignaturePayload>(signatures.back().payload).channel_link.reset();
                }
            }
        }

        auto result_buffer = rgsml::audio::AudioBuffer::create(
            source.format(),
            source.timebase().frame_domain_id(),
            window.begin(),
            *range_length.value());
        if (!result_buffer) {
            return rgsml::core::Result<RenderResult>::failure(*result_buffer.error());
        }

        const auto max_block_size = request.maximum_block_frames().value();
        const auto source_start = source.absolute_start_frame().value();
        const auto source_end = source.absolute_end_frame().value();
        const auto total_latency_val = cumulative_latency;

        const auto target_raw_end_res = rgsml::core::checked_add(window.end().value(), total_latency_val);
        if (!target_raw_end_res) {
            return rgsml::core::Result<RenderResult>::failure(*target_raw_end_res.error());
        }
        const auto target_raw_end = *target_raw_end_res.value();
        const auto needed_source_end = std::min(source_end, target_raw_end);
        const auto source_read_count = needed_source_end - source_start;

        std::optional<CompressorTelemetrySidecar> compressor_sidecar;
        std::vector<StereoMsStageOutputSidecar> stereo_ms_stage_captures;

        if (modules.empty()) {
            auto source_chunk = source.subview(
                window.begin(),
                *range_length.value());
            if (!source_chunk) {
                return rgsml::core::Result<RenderResult>::failure(render_error(
                    rgsml::core::ErrorCode::InvalidFrameRange,
                    "INVALID_RENDER_CHUNK",
                    "Render Preview could not materialize a validated chunk range."));
            }
            auto copied = copy_audio(*source_chunk.value(), result_buffer.value()->mutable_view());
            if (!copied) {
                return rgsml::core::Result<RenderResult>::failure(*copied.error());
            }
        } else {
            // Stage 0 source initial buffer
            const auto initial_count = *rgsml::core::FrameCount::create(source_read_count).value();
            auto current_buffer = rgsml::audio::AudioBuffer::create(
                source.format(),
                source.timebase().frame_domain_id(),
                source.absolute_start_frame(),
                initial_count);
            if (!current_buffer) {
                return rgsml::core::Result<RenderResult>::failure(*current_buffer.error());
            }

            if (source_read_count > 0) {
                auto source_chunk = source.subview(
                    source.absolute_start_frame(),
                    initial_count);
                if (!source_chunk) {
                    return rgsml::core::Result<RenderResult>::failure(render_error(
                        rgsml::core::ErrorCode::InvalidFrameRange,
                        "INVALID_RENDER_CHUNK",
                        "Render Preview could not materialize a validated source chunk."));
                }
                auto copied = copy_audio(*source_chunk.value(), current_buffer.value()->mutable_view());
                if (!copied) {
                    return rgsml::core::Result<RenderResult>::failure(*copied.error());
                }
            }

            std::int64_t stage_start = source_start;
            std::int64_t stage_end = needed_source_end;
            bool stream_eos_reached = (needed_source_end == source_end);
            std::int64_t stage_accumulated_latency = 0;

            for (std::size_t m = 0; m < modules.size(); ++m) {
                // This module's stage samples live in the accumulated
                // latency domain, not necessarily the final playback domain.
                stage_accumulated_latency += modules[m].algorithmic_latency_frames;
                const auto in_count = stage_end - stage_start;
                const bool is_latency_or_lookahead_bearing =
                    (modules[m].algorithmic_latency_frames > 0 || modules[m].look_ahead_frames > 0);
                const bool will_finalize =
                    stream_eos_reached && is_latency_or_lookahead_bearing && (modules[m].effective_tail_frames > 0);
                const auto drain_length = will_finalize ? modules[m].effective_tail_frames : 0;

                const auto out_count_res = rgsml::core::checked_add(in_count, drain_length);
                if (!out_count_res) {
                    return rgsml::core::Result<RenderResult>::failure(*out_count_res.error());
                }

                const auto out_frame_count = *rgsml::core::FrameCount::create(*out_count_res.value()).value();

                std::unique_ptr<CompressorTelemetryCollector> collector;
                auto* comp_mod = dynamic_cast<rgsml::dsp::CompressorModule*>(modules[m].instance.get());
                if (comp_mod != nullptr) {
                    const auto* binding = find_binding(request, modules[m].instance_id);
                    if (binding != nullptr) {
                        if (const auto* comp_params = std::get_if<rgsml::dsp::CompressorParameters>(&binding->parameters)) {
                            const std::int64_t total_mod_frames = out_frame_count.value();
                            const auto sample_rate_val = static_cast<std::uint32_t>(source.format().sample_rate().value());
                            collector = std::make_unique<CompressorTelemetryCollector>(
                                stage_start,
                                total_mod_frames,
                                sample_rate_val,
                                source.format().channel_layout(),
                                comp_params->channel_link(),
                                modules[m].instance_id,
                                request.chain_revision(),
                                request.max_telemetry_bytes().value_or(128U * 1024U * 1024U),
                                request.realization_id());
                            comp_mod->set_telemetry_sink(collector.get());
                        }
                    }
                }

                std::unique_ptr<SideLowWindowCollector> side_low_collector;
                auto* ms_mod = dynamic_cast<rgsml::dsp::StereoMsModule*>(
                    modules[m].instance.get());
                if (ms_mod != nullptr
                    && source.format().channel_layout()
                        == rgsml::audio::ChannelLayout::STEREO_LR
                    && !ms_mod->parameters().side_muted()
                    && ms_mod->parameters().mono_bass_mode()
                        != rgsml::dsp::MonoBassMode::OFF) {
                    const auto stage_origin = rgsml::core::checked_add(
                        source_start, stage_accumulated_latency);
                    const auto supported_begin = rgsml::core::checked_add(
                        window.begin().value(), stage_accumulated_latency);
                    const auto supported_end = rgsml::core::checked_add(
                        window.end().value(), stage_accumulated_latency);
                    if (stage_origin && supported_begin && supported_end) {
                        side_low_collector = std::make_unique<SideLowWindowCollector>(
                            *stage_origin.value(), *supported_begin.value(),
                            *supported_end.value(),
                            static_cast<std::uint32_t>(
                                source.format().sample_rate().value()),
                            request.max_telemetry_bytes().value_or(
                                128U * 1024U * 1024U));
                        ms_mod->set_side_low_telemetry_sink(side_low_collector.get());
                    }
                }

                auto next_buffer = rgsml::audio::AudioBuffer::create(
                    source.format(),
                    source.timebase().frame_domain_id(),
                    rgsml::core::FrameIndex{stage_start},
                    out_frame_count);
                if (!next_buffer) {
                    return rgsml::core::Result<RenderResult>::failure(*next_buffer.error());
                }

                // Step A: Process input frames
                std::int64_t cursor = stage_start;
                while (cursor < stage_end) {
                    const auto chunk_size = std::min(stage_end - cursor, max_block_size);
                    const auto chunk_count = *rgsml::core::FrameCount::create(chunk_size).value();
                    const rgsml::core::FrameIndex chunk_start{cursor};
                    const rgsml::core::FrameIndex chunk_end{cursor + chunk_size};
                    const auto chunk_range = *rgsml::core::FrameRange::create(
                        chunk_start, chunk_end).value();

                    auto in_chunk = current_buffer.value()->view().subview(chunk_start, chunk_count);
                    auto out_chunk = next_buffer.value()->mutable_view().subview(chunk_start, chunk_count);
                    if (!in_chunk || !out_chunk) {
                        return rgsml::core::Result<RenderResult>::failure(render_error(
                            rgsml::core::ErrorCode::InvalidFrameRange,
                            "INVALID_RENDER_CHUNK",
                            "Render Preview could not materialize a validated process chunk range."));
                    }

                    const bool is_begins = (cursor == source_start);
                    const bool is_ends = (cursor + chunk_size == stage_end && stream_eos_reached && !will_finalize);
                    const rgsml::dsp::DspProcessContext context{
                        chunk_range,
                        is_begins,
                        is_ends};

                    auto processed = modules[m].instance->process(*in_chunk.value(), *out_chunk.value(), context);
                    if (!processed) {
                        return rgsml::core::Result<RenderResult>::failure(*processed.error());
                    }
                    cursor += chunk_size;
                }

                // Step B: Finalize tail emission if at EOS and module is latency/lookahead bearing
                if (will_finalize) {
                    std::int64_t fin_cursor = stage_end;
                    const auto fin_end_res = rgsml::core::checked_add(stage_end, drain_length);
                    if (!fin_end_res) {
                        return rgsml::core::Result<RenderResult>::failure(*fin_end_res.error());
                    }
                    const std::int64_t fin_end = *fin_end_res.value();
                    while (fin_cursor < fin_end) {
                        const auto chunk_size = std::min(fin_end - fin_cursor, max_block_size);
                        const auto chunk_count = *rgsml::core::FrameCount::create(chunk_size).value();
                        const rgsml::core::FrameIndex chunk_start{fin_cursor};
                        const rgsml::core::FrameIndex chunk_end{fin_cursor + chunk_size};
                        const auto chunk_range = *rgsml::core::FrameRange::create(
                            chunk_start, chunk_end).value();

                        auto out_chunk = next_buffer.value()->mutable_view().subview(chunk_start, chunk_count);
                        if (!out_chunk) {
                            return rgsml::core::Result<RenderResult>::failure(render_error(
                                rgsml::core::ErrorCode::InvalidFrameRange,
                                "INVALID_RENDER_CHUNK",
                                "Render Preview could not materialize a validated finalize chunk range."));
                        }

                        const bool is_begins = (fin_cursor == stage_end && cursor == stage_start);
                        const bool is_ends = (fin_cursor + chunk_size == fin_end);
                        const rgsml::dsp::DspProcessContext context{
                            chunk_range,
                            is_begins,
                            is_ends};

                        auto finalized = modules[m].instance->finalize(*out_chunk.value(), context);
                        if (!finalized) {
                            return rgsml::core::Result<RenderResult>::failure(*finalized.error());
                        }
                        fin_cursor += chunk_size;
                    }
                }

                if (comp_mod != nullptr && collector != nullptr) {
                    comp_mod->set_telemetry_sink(nullptr);
                    compressor_sidecar = collector->build_sidecar();
                }
                if (ms_mod != nullptr && side_low_collector != nullptr) {
                    ms_mod->set_side_low_telemetry_sink(nullptr);
                }

                if (modules[m].type_id == kStereoMsTypeId
                    && source.format().channel_layout()
                        == rgsml::audio::ChannelLayout::STEREO_LR) {
                    StereoMsStageOutputSidecar capture{modules[m].instance_id};
                    capture.chain_revision = request.chain_revision();
                    capture.realization_id = request.realization_id();
                    capture.channel_layout = source.format().channel_layout();
                    capture.sample_rate_hz =
                        static_cast<std::uint32_t>(source.format().sample_rate().value());
                    capture.frame_domain_id = source.timebase().frame_domain_id();

                    const auto requested_start = rgsml::core::checked_add(
                        window.begin().value(), stage_accumulated_latency);
                    const auto requested_end = rgsml::core::checked_add(
                        window.end().value(), stage_accumulated_latency);
                    if (requested_start && requested_end) {
                        capture.requested_begin_frame = *requested_start.value();
                        capture.requested_end_frame = *requested_end.value();
                        capture.captured_begin_frame = capture.requested_begin_frame;

                        // Limit this exact PCM excerpt to 64 KiB; 400 ms
                        // correlation and live density are separate B4b/B4c
                        // streaming measurements, NEVER inferred from a
                        // truncated prefix as if it were full evidence.
                        constexpr std::size_t kMaxCaptureBytes = 64U * 1024U;
                        constexpr std::size_t kMaxCaptureFrames = 4096U;
                        const auto cap_bytes = std::min(
                            kMaxCaptureBytes,
                            request.max_telemetry_bytes().value_or(kMaxCaptureBytes));
                        const auto available = next_buffer.value()->view();
                        const auto capture_start = capture.requested_begin_frame;
                        const auto capture_end = capture.requested_end_frame;
                        const auto first = available.absolute_start_frame().value();
                        const auto last = available.absolute_end_frame().value();
                        if (capture_start >= first && capture_start < last
                            && capture_end > capture_start) {
                            const auto remaining = static_cast<std::size_t>(
                                std::min(capture_end, last) - capture_start);
                            const auto take = std::min({
                                remaining,
                                kMaxCaptureFrames,
                                cap_bytes / sizeof(std::array<double, 2>)});
                            if (take > 0) {
                                try {
                                    const auto left = *available.channel(0).value();
                                    const auto right = *available.channel(1).value();
                                    const auto offset = static_cast<std::size_t>(
                                        capture_start - first);
                                    capture.output_lr_frames.reserve(take);
                                    bool finite = true;
                                    for (std::size_t i = 0; i < take; ++i) {
                                        const double l = left[offset + i];
                                        const double r = right[offset + i];
                                        if (!std::isfinite(l) || !std::isfinite(r)) {
                                            finite = false;
                                            break;
                                        }
                                        capture.output_lr_frames.push_back({l, r});
                                    }
                                    if (finite) {
                                        const bool complete =
                                            capture_start == capture.requested_begin_frame
                                            && take == static_cast<std::size_t>(
                                                capture_end - capture_start);
                                        capture.status = complete
                                            ? StereoMsStageCaptureStatus::COMPLETE
                                            : StereoMsStageCaptureStatus::PARTIAL;
                                    } else {
                                        capture.output_lr_frames.clear();
                                    }
                                } catch (...) {
                                    // Telemetry allocation failures must NOT
                                    // turn successful audible PCM into a failure.
                                    capture.output_lr_frames.clear();
                                }
                            }
                        }
                    }
                    if (side_low_collector) {
                        capture.side_low_status = side_low_collector->status();
                        capture.side_low_windows = side_low_collector->take_windows();
                    }
                    // Compute canonical complete correlation windows from
                    // the FULL real stage output, never B4a's capped excerpt.
                    // A failed or incomplete window remains UNAVAILABLE.
                    try {
                        const auto stage_grid_origin = rgsml::core::checked_add(
                            source_start, stage_accumulated_latency);
                        if (stage_grid_origin) {
                            collect_stage_correlation(
                                capture, next_buffer.value()->view(),
                                *stage_grid_origin.value(),
                                request.max_telemetry_bytes().value_or(
                                    128U * 1024U * 1024U));
                        }
                    } catch (...) {
                        capture.correlation_windows.clear();
                        capture.correlation_status = StereoMsCorrelationStatus::UNAVAILABLE;
                    }
                    // B4c1 density is a separate complete Grid20 observation.
                    // It uses the FULL real post-M15 stage buffer, never the
                    // bounded B4a excerpt or any QML-generated points.
                    try {
                        const auto density_origin = rgsml::core::checked_add(
                            source_start, stage_accumulated_latency);
                        if (density_origin) {
                            collect_stage_density(
                                capture, next_buffer.value()->view(),
                                *density_origin.value(),
                                request.max_telemetry_bytes().value_or(
                                    128U * 1024U * 1024U));
                        }
                    } catch (...) {
                        capture.density_buckets.clear();
                        capture.density_status = StereoMsDensityStatus::UNAVAILABLE;
                    }
                    stereo_ms_stage_captures.push_back(std::move(capture));
                }

                current_buffer = std::move(next_buffer);
                stage_end = *rgsml::core::checked_add(stage_end, drain_length).value();
            }

            // Slice target raw range [window_begin + total_latency, window_end + total_latency]
            const auto target_raw_begin_res = rgsml::core::checked_add(window.begin().value(), total_latency_val);
            if (!target_raw_begin_res) {
                return rgsml::core::Result<RenderResult>::failure(*target_raw_begin_res.error());
            }
            const auto target_raw_begin = *target_raw_begin_res.value();
            const rgsml::core::FrameIndex slice_start{target_raw_begin};
            auto final_subview = current_buffer.value()->view().subview(
                slice_start,
                *range_length.value());
            if (!final_subview) {
                return rgsml::core::Result<RenderResult>::failure(render_error(
                    rgsml::core::ErrorCode::InvalidFrameRange,
                    "INVALID_RENDER_WINDOW",
                    "Render Preview could not slice the compensated output range."));
            }
            auto copied = copy_audio(*final_subview.value(), result_buffer.value()->mutable_view());
            if (!copied) {
                return rgsml::core::Result<RenderResult>::failure(*copied.error());
            }
        }

        return rgsml::core::Result<RenderResult>::success(RenderResult{
            std::move(*result_buffer.value()),
            window,
            source.timebase().frame_domain_id(),
            request.chain_revision(),
            std::move(signatures),
            std::move(compressor_sidecar),
            std::move(stereo_ms_stage_captures)});
    } catch (...) {
        return rgsml::core::Result<RenderResult>::failure(render_error(
            rgsml::core::ErrorCode::InvalidState,
            "RENDER_PREVIEW_FAILURE",
            "Render Preview contained an implementation failure at its public boundary."));
    }
}


core::Result<RenderResult> render_preview_p2_cached_prefix(
    const RenderRequest& full,
    const RenderResult& prefix,
    const dsp::ModuleRegistry& registry)
{
    using R = core::Result<RenderResult>;
    const auto fail = []() -> R {
        return R::failure(render_error(
            core::ErrorCode::InvalidState,
            "P2_INCREMENTAL_PREFIX_NOT_VERIFIED",
            "Streaming P2 incremental render requires an exact owned "
            "full-programme prefix without upstream latency or telemetry."));
    };
    try {
        const auto instances = full.chain_instances();
        const auto src = full.source();
        const auto prior = prefix.view();
        // Keep the first cache gate deliberately narrow: active Compressor
        // or Stereo/M-S may carry latency, lookahead or source-bound M15/M14
        // sidecars. Those configurations must render the full chain until
        // their full telemetry rebase has independent qualification.
        const bool manualShape=instances.size()==5U &&
            full.chain_context().segment==dsp::ChainSegment::MANUAL &&
            instances[0].module_type_id()==kGainTypeId &&
            instances[1].module_type_id()==kEqTypeId &&
            instances[2].module_type_id()==kCompressorTypeId &&
            instances[3].module_type_id()==kStereoMsTypeId &&
            !instances[2].active() && !instances[3].active();
        // REF_LINKED cache is deliberately restricted to zero-latency
        // Gain/EQ upstream. Do not split latency/tail-bearing processors.
        const bool ownedShape=!instances.empty()&&
            full.chain_context().segment==dsp::ChainSegment::REF_LINKED&&
            std::all_of(instances.begin(),instances.end()-1,[](const auto& node){
                return node.module_type_id()==kGainTypeId||node.module_type_id()==kEqTypeId;
            });
        if ((!manualShape&&!ownedShape) || instances.empty()
            || full.bindings().size()!=instances.size()
            || full.chain_context().stage!=dsp::ProcessingStage::MASTER
            || instances.back().module_type_id()!=kStreamingTruePeakTypeId
            || src.absolute_range()!=full.render_window()
            || prior.absolute_range()!=full.render_window()
            || prior.format()!=src.format()
            || prior.timebase().frame_domain_id()!=
                audio::FrameDomainId::SOURCE_PROCESSING_RATE
            || prefix.frame_domain_id()!=src.timebase().frame_domain_id()
            || prefix.render_window()!=full.render_window()
            || prefix.signatures().size()!=instances.size()-1U
            || prefix.compressor_telemetry_sidecar()
            || !prefix.stereo_ms_stage_output_sidecars().empty()
            || full.realization_id()
            || full.max_telemetry_bytes())
            return fail();

        for (std::size_t i=0;i<instances.size()-1U;++i) {
            if (prefix.signatures()[i].instance_id!=instances[i].instance_id()
                || prefix.signatures()[i].type_id!=instances[i].module_type_id())
                return fail();
        }
        // The prefix signatures were constructed by the canonical
        // renderer. The caller pins exact typed dependencies and owner.
        std::vector<dsp::ModuleInstance> terminal{instances.back()};
        auto suffixChain=dsp::ProcessingChain::restore(
            registry,full.chain_context(),full.chain_revision(),std::move(terminal));
        if(!suffixChain) return R::failure(*suffixChain.error());
        const auto terminalBinding=std::find_if(
            full.bindings().begin(),full.bindings().end(),
            [&](const dsp::ModuleExecutionBinding& b) {
                return b.instance_id==instances.back().instance_id();
            });
        if(terminalBinding==full.bindings().end())return fail();
        auto suffixRequest=RenderRequest::create(
            prior,full.render_window(),*suffixChain.value(),
            {*terminalBinding},full.maximum_block_frames());
        if(!suffixRequest)return R::failure(*suffixRequest.error());
        auto suffix=render_preview(*suffixRequest.value(),registry);
        if(!suffix)return suffix;
        if(suffix.value()->signatures().size()!=1U
            || suffix.value()->signatures()[0].instance_id
                !=instances.back().instance_id()
            || suffix.value()->compressor_telemetry_sidecar()
            || !suffix.value()->stereo_ms_stage_output_sidecars().empty())
            return fail();
        std::vector<ModuleExecutionSignature> signatures=prefix.signatures();
        signatures.push_back(suffix.value()->signatures()[0]);
        return R::success(RenderResult{
            std::move(suffix.value()->buffer_),
            full.render_window(),src.timebase().frame_domain_id(),
            full.chain_revision(),std::move(signatures)});
    } catch (...) {
        return R::failure(render_error(
            core::ErrorCode::InvalidState,
            "P2_INCREMENTAL_RENDER_EXCEPTION",
            "P2 incremental render refused an invalid prefix or resource."));
    }
}

}  // namespace rgsml::render
