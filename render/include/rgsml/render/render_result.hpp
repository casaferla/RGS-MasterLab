#pragma once

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/audio_buffer_view.hpp>
#include <rgsml/audio/audio_format.hpp>
#include <rgsml/core/frame_time.hpp>
#include <rgsml/core/realization_identity.hpp>
#include <rgsml/core/result.hpp>
#include <rgsml/dsp/compressor_parameters.hpp>
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/module_instance.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/stereo_ms_parameters.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <memory>
#include <string_view>
#include <string>
#include <variant>
#include <vector>

namespace rgsml::dsp {
class ModuleRegistry;
}

namespace rgsml::render {

class RenderRequest;
class RenderResult;
namespace linked_activity {class LinkedActivityRenderCapture;}
struct LinkedDspActivitySidecar final {
    std::shared_ptr<const linked_activity::LinkedActivityRenderCapture> capture;
    std::string exact_plan_checksum;
    std::optional<core::RealizationId> realization_id;
};

struct CompressorTelemetryBucket final {
    double end_reduction_db{0.0};
    double mean_reduction_db{0.0};
    double peak_reduction_db{0.0};
    std::uint32_t peak_offset_frames{0};
    std::uint32_t attenuated_frame_count{0};
    std::int64_t begin_frame{0};
    std::int64_t end_frame{0};
    std::uint32_t frame_count{0};
    bool valid{true};
    rgsml::dsp::ModuleInstanceId module_instance_id;
    std::optional<rgsml::core::RealizationId> realization_id{std::nullopt};

    explicit CompressorTelemetryBucket(
        rgsml::dsp::ModuleInstanceId id,
        std::optional<rgsml::core::RealizationId> real_id = std::nullopt) noexcept
        : module_instance_id(id), realization_id(real_id) {}

    friend bool operator==(
        const CompressorTelemetryBucket&,
        const CompressorTelemetryBucket&) = default;
};

struct CompressorTelemetryLane final {
    std::vector<CompressorTelemetryBucket> buckets;

    friend bool operator==(
        const CompressorTelemetryLane&,
        const CompressorTelemetryLane&) = default;
};

enum class CompressorTelemetryStatus : std::uint8_t {
    OK,
    BYPASS,
    NOT_AUDITIONED,
    UNAVAILABLE,
};

struct CompressorTelemetrySidecar final {
    bool valid{true};
    CompressorTelemetryStatus status{CompressorTelemetryStatus::OK};
    rgsml::audio::ChannelLayout channel_layout{rgsml::audio::ChannelLayout::STEREO_LR};
    std::uint32_t sample_rate_hz{44100};
    rgsml::dsp::ModuleInstanceId module_instance_id;
    std::uint64_t chain_revision{0};
    std::optional<rgsml::core::RealizationId> realization_id{std::nullopt};
    std::vector<CompressorTelemetryLane> channel_lanes;

    explicit CompressorTelemetrySidecar(
        rgsml::dsp::ModuleInstanceId id,
        std::optional<rgsml::core::RealizationId> real_id = std::nullopt) noexcept
        : module_instance_id(id), realization_id(real_id) {}

    friend bool operator==(
        const CompressorTelemetrySidecar&,
        const CompressorTelemetrySidecar&) = default;
};

// B4a is a bounded, exact PCM excerpt from the output of the named M/S
// stage, BEFORE later DSP nodes. A partial excerpt is never full-window
// correlation/density evidence, and is not yet proof of current audition.
enum class StereoMsStageCaptureStatus : std::uint8_t {
    COMPLETE,
    PARTIAL,
    UNAVAILABLE,
};

// Canonical local correlation of one COMPLETE 400-ms output window.
// The canonical 100-ms grid is source-timeline anchored, NOT feeder-anchored.
enum class StereoMsCorrelationStatus : std::uint8_t {
    COMPLETE,
    PARTIAL,
    UNAVAILABLE,
};
enum class StereoMsCorrelationWindowValidity : std::uint8_t {
    VALID,
    UNDEFINED_LOW_AC,
};

struct StereoMsCorrelationWindow final {
    std::int64_t begin_frame{0};
    std::int64_t end_frame{0};
    StereoMsCorrelationWindowValidity validity{StereoMsCorrelationWindowValidity::UNDEFINED_LOW_AC};
    std::optional<double> rho{std::nullopt};
};

// Purely observational RMS of TRUE Side Low branch before/after Low Width;
// never reconstructed by a separate UI filter or a side-to-mid proxy.
enum class StereoMsSideLowStatus : std::uint8_t {
    COMPLETE,
    PARTIAL,
    UNAVAILABLE,
};
struct StereoMsSideLowWindow final {
    std::int64_t begin_frame{0};
    std::int64_t end_frame{0};
    double rms_before{0.0};
    double rms_after{0.0};
};

// M15 B4c1: real post-stage M/S sample OCCUPANCY. Each bin is a count
// of actual frames (not RMS/energy). Witnesses preserve one-frame extrema.
enum class StereoMsDensityStatus : std::uint8_t {
    COMPLETE,
    PARTIAL,
    UNAVAILABLE,
};
enum class StereoMsDensityWitnessKind : std::uint8_t {
    MIN_SIDE = 0,
    MAX_SIDE = 1,
    MIN_MID = 2,
    MAX_MID = 3,
    MAX_RADIUS = 4,
    FIRST_OPPOSITE_POLARITY = 5,
};

struct StereoMsDensityWitness final {
    std::int64_t absolute_frame{0};
    double side{0.0};
    double mid{0.0};
    bool valid{false};
};

struct StereoMsDensityBucket final {
    static constexpr std::size_t kGridSide = 33U;
    static constexpr std::size_t kBinCount = kGridSide * kGridSide;
    std::int64_t begin_frame{0};
    std::int64_t end_frame{0};
    std::uint32_t frame_count{0};
    std::uint32_t valid_frame_count{0};
    std::uint32_t overflow_count{0};
    std::uint32_t zero_vector_count{0};
    std::uint32_t invalid_count{0};
    std::uint32_t channel_overrange_count{0};
    std::array<std::uint32_t, kBinCount> occupancy{};
    std::array<StereoMsDensityWitness, 6U> witnesses{};
};

struct StereoMsStageOutputSidecar final {
    rgsml::dsp::ModuleInstanceId module_instance_id;
    std::uint64_t chain_revision{0};
    std::optional<rgsml::core::RealizationId> realization_id{std::nullopt};
    rgsml::audio::ChannelLayout channel_layout{rgsml::audio::ChannelLayout::STEREO_LR};
    std::uint32_t sample_rate_hz{0};
    rgsml::audio::FrameDomainId frame_domain_id{rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE};
    StereoMsStageCaptureStatus status{StereoMsStageCaptureStatus::UNAVAILABLE};
    std::int64_t requested_begin_frame{0};
    std::int64_t requested_end_frame{0};
    std::int64_t captured_begin_frame{0};
    std::vector<std::array<double, 2>> output_lr_frames;
    StereoMsCorrelationStatus correlation_status{StereoMsCorrelationStatus::UNAVAILABLE};
    std::vector<StereoMsCorrelationWindow> correlation_windows;
    StereoMsSideLowStatus side_low_status{StereoMsSideLowStatus::UNAVAILABLE};
    std::vector<StereoMsSideLowWindow> side_low_windows;
    StereoMsDensityStatus density_status{StereoMsDensityStatus::UNAVAILABLE};
    std::vector<StereoMsDensityBucket> density_buckets;

    explicit StereoMsStageOutputSidecar(
        rgsml::dsp::ModuleInstanceId instance_id) noexcept
        : module_instance_id(instance_id) {}
};

enum class ModuleExecutionDisposition : std::uint8_t {
    PROCESSED,
    BYPASS_IDENTITY,
};

struct GainExecutionSignaturePayload final {
    double gain_db{0.0};

    friend bool operator==(
        const GainExecutionSignaturePayload&,
        const GainExecutionSignaturePayload&) = default;
};

struct EqBandSignaturePayload final {
    rgsml::dsp::EqFilterType filter_type;
    rgsml::dsp::EqRouting routing;
    rgsml::dsp::EqBandPayload payload;

    friend bool operator==(
        const EqBandSignaturePayload&,
        const EqBandSignaturePayload&) = default;
};

struct ParametricEqExecutionSignaturePayload final {
    std::vector<EqBandSignaturePayload> enabled_bands;

    friend bool operator==(
        const ParametricEqExecutionSignaturePayload&,
        const ParametricEqExecutionSignaturePayload&) = default;
};

struct CompressorExecutionSignaturePayload final {
    rgsml::dsp::CompressorDetectorMode detector_mode;
    std::optional<rgsml::dsp::CompressorChannelLink> channel_link;
    double threshold_dbfs;
    double ratio;
    double knee_db;
    double attack_ms;
    double release_ms;
    double rms_time_constant_ms;
    double look_ahead_ms;
    double mix_percent;
    double makeup_gain_db;

    friend bool operator==(
        const CompressorExecutionSignaturePayload&,
        const CompressorExecutionSignaturePayload&) = default;
};

// Only audio-effective Stereo/M-S parameters participate in sonic
// execution identity. Non-effective fields must be absent (nullopt), not
// zeroed: mono input excludes all spatial fields; Side mute dominates
// Side gain and Mono Bass; OFF excludes crossover controls.
struct StereoMsExecutionSignaturePayload final {
    std::optional<double> mid_gain_db;
    std::optional<double> side_gain_db;
    std::optional<bool> side_muted;
    std::optional<rgsml::dsp::MonoBassMode> mono_bass_mode;
    std::optional<double> mono_bass_cutoff_hz;
    std::optional<double> low_band_width_percent;

    friend bool operator==(const StereoMsExecutionSignaturePayload&,
                           const StereoMsExecutionSignaturePayload&) = default;
};


struct StreamingTruePeakLimiterExecutionSignaturePayload final {
    double ceiling_db_tp;
    double drive_db;
    int margin_percent;
    friend bool operator==(const StreamingTruePeakLimiterExecutionSignaturePayload&,
                           const StreamingTruePeakLimiterExecutionSignaturePayload&) = default;
};

// Audio-effective Dynamic EQ identity: UUID and disabled bands deliberately
// excluded. Ordered active bands retain all controls that shape sound.
struct DynamicEqBandExecutionSignaturePayload final {
    rgsml::dsp::DynamicEqFilterType filter_type;
    rgsml::dsp::EqRouting routing;
    rgsml::dsp::DynamicEqShape shape;
    rgsml::dsp::DynamicEqControl control;
    friend bool operator==(const DynamicEqBandExecutionSignaturePayload&,
                           const DynamicEqBandExecutionSignaturePayload&)=default;
};
struct DynamicEqExecutionSignaturePayload final {
    std::vector<DynamicEqBandExecutionSignaturePayload> enabled_bands;
    friend bool operator==(const DynamicEqExecutionSignaturePayload&,
                           const DynamicEqExecutionSignaturePayload&)=default;
};

// Frozen M03 sound identity: both amounts, independent of forced UI
// layout, window/control representation and module UUID.
struct TransientShaperExecutionSignaturePayload final {
    double attack_amount_db{};
    double sustain_amount_db{};
    friend bool operator==(const TransientShaperExecutionSignaturePayload&,
                           const TransientShaperExecutionSignaturePayload&)=default;
};

using ModuleExecutionSignaturePayload = std::variant<
    GainExecutionSignaturePayload,
    ParametricEqExecutionSignaturePayload,
    CompressorExecutionSignaturePayload,
    StereoMsExecutionSignaturePayload,
    StreamingTruePeakLimiterExecutionSignaturePayload,
    DynamicEqExecutionSignaturePayload,
    TransientShaperExecutionSignaturePayload>;

struct ModuleExecutionSignature final {
    rgsml::dsp::ModuleInstanceId instance_id;
    std::string type_id;
    std::string algorithm_version;
    std::string parameter_schema_id;
    ModuleExecutionDisposition disposition;
    ModuleExecutionSignaturePayload payload;

    friend bool operator==(
        const ModuleExecutionSignature&,
        const ModuleExecutionSignature&) = default;
};

class RenderResult final {
public:
    RenderResult(RenderResult&&) noexcept = default;
    RenderResult& operator=(RenderResult&&) noexcept = default;
    RenderResult(const RenderResult&) = delete;
    RenderResult& operator=(const RenderResult&) = delete;
    ~RenderResult() = default;

    // Wrap an already materialized full native repair candidate, without a
    // second render or PCM copy. Geometry only: this is not evidence of
    // repair consent, source authority, or a MASTER execution signature.
    [[nodiscard]] static core::Result<RenderResult> wrap_native_prepared_candidate(
        audio::AudioBuffer&& buffer, audio::AudioFormat expected_format,
        core::FrameRange expected_range, std::uint64_t predecessor_chain_revision);

    // Runtime repair provenance, NOT consent or persisted reconstruction.
    // The existing Project serializer cannot silently save this PCM as RAW.
    [[nodiscard]] bool runtime_restore_candidate() const noexcept {return runtimeRestoreCandidate_;}

    [[nodiscard]] bool adopt_linked_activity(
        std::unique_ptr<linked_activity::LinkedActivityRenderCapture> capture,
        std::string_view exact_plan_checksum) noexcept;
    void bind_linked_activity_realization_id(core::RealizationId id) noexcept;
    [[nodiscard]] const std::optional<LinkedDspActivitySidecar>& linked_activity_sidecar() const noexcept
    {return linked_activity_sidecar_;}
    [[nodiscard]] const rgsml::audio::AudioBuffer& buffer() const noexcept;
    [[nodiscard]] rgsml::audio::AudioBufferView view() const noexcept;
    [[nodiscard]] rgsml::core::FrameRange render_window() const noexcept;
    [[nodiscard]] rgsml::audio::FrameDomainId frame_domain_id() const noexcept;
    [[nodiscard]] std::uint64_t chain_revision() const noexcept;
    [[nodiscard]] const std::vector<ModuleExecutionSignature>&
    signatures() const noexcept;
    [[nodiscard]] const std::optional<CompressorTelemetrySidecar>&
    compressor_telemetry_sidecar() const noexcept;
    [[nodiscard]] const std::vector<StereoMsStageOutputSidecar>&
    stereo_ms_stage_output_sidecars() const noexcept;
    [[nodiscard]] rgsml::core::Status bind_stereo_ms_stage_output_realization_id(
        rgsml::core::RealizationId realization_id) noexcept;
    [[nodiscard]] rgsml::core::Status bind_compressor_telemetry_realization_id(
        rgsml::core::RealizationId realization_id) noexcept;

private:
    friend rgsml::core::Result<RenderResult> render_preview(
        const RenderRequest& request,
        const rgsml::dsp::ModuleRegistry& registry);
    friend rgsml::core::Result<RenderResult> render_preview_p2_cached_prefix(
        const RenderRequest& full_request,
        const RenderResult& exact_four_stage_prefix,
        const rgsml::dsp::ModuleRegistry& registry);

    RenderResult(
        rgsml::audio::AudioBuffer buffer,
        rgsml::core::FrameRange render_window,
        rgsml::audio::FrameDomainId frame_domain_id,
        std::uint64_t chain_revision,
        std::vector<ModuleExecutionSignature> signatures,
        std::optional<CompressorTelemetrySidecar> compressor_telemetry_sidecar = std::nullopt,
        std::vector<StereoMsStageOutputSidecar> stereo_ms_stage_output_sidecars = {}) noexcept;

    bool runtimeRestoreCandidate_{false};
    std::optional<LinkedDspActivitySidecar> linked_activity_sidecar_;
    rgsml::audio::AudioBuffer buffer_;
    rgsml::core::FrameRange render_window_;
    rgsml::audio::FrameDomainId frame_domain_id_;
    std::uint64_t chain_revision_;
    std::vector<ModuleExecutionSignature> signatures_;
    std::optional<CompressorTelemetrySidecar> compressor_telemetry_sidecar_;
    std::vector<StereoMsStageOutputSidecar> stereo_ms_stage_output_sidecars_;
};

}  // namespace rgsml::render
