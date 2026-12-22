#pragma once

#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/core/result.hpp>
#include <array>
#include <atomic>
#include <span>

namespace rgsml::dsp {

// L4-M01 isolated frozen subtraction primitive. Explicit, channel-specific
// offsets only. No detector, proposal, registry publication or UI authority.
class DcCorrectionParameters final {
public:
    [[nodiscard]] static core::Result<DcCorrectionParameters> create(
        audio::ChannelLayout layout, std::span<const double> stored_offsets);
    [[nodiscard]] audio::ChannelLayout layout() const noexcept { return layout_; }
    [[nodiscard]] double stored_offset(std::size_t channel) const noexcept {
        return offsets_[channel];
    }
    friend bool operator==(const DcCorrectionParameters&, const DcCorrectionParameters&) = default;
private:
    DcCorrectionParameters(audio::ChannelLayout layout, std::array<double,2> offsets)
        : layout_(layout), offsets_(offsets) {}
    audio::ChannelLayout layout_;
    std::array<double,2> offsets_;
};

// Isolated full-source preflight for an explicit correction. The source
// owner supplies an independently known complete native extent and must
// establish source identity, freshness and user authorization separately.
// Success describes these bytes only: it is not an authorization or a
// reusable receipt for subsequently changed PCM.
[[nodiscard]] core::Status preflight_stored_dc(
    const DcCorrectionParameters& parameters, core::FrameRange processing_scope,
    audio::AudioBufferView complete_source, core::FrameRange expected_source_range);

// Caller must establish full-source finite preflight and authorize scope.
// This stateless block primitive additionally refuses invalid block samples
// before writing anything. Absolute SOURCE_PROCESSING_RATE half-open scope;
// outside identity, no smoothing/limiting/normalization, no hidden analysis.
[[nodiscard]] core::Status subtract_stored_dc(
    const DcCorrectionParameters& parameters, core::FrameRange processing_scope,
    audio::AudioBufferView input, audio::MutableAudioBufferView output);

// Isolated explicit correction realization. Validate the entire immutable
// source before allocating output; return only the requested native window.
// The processing scope is independent of the preview/render window.
// No owner consent, automatic offset selection, registry or persistence.
[[nodiscard]] core::Result<audio::AudioBuffer> materialize_stored_dc_window(
    const DcCorrectionParameters& parameters, core::FrameRange processing_scope,
    audio::AudioBufferView complete_source, core::FrameRange expected_source_range,
    core::FrameRange output_window, core::FrameCount maximum_block_frames);

// Same explicit native subtraction, with cooperative cancellation during
// full-source preflight and between bounded output blocks. An aborted
// operation returns no PCM, never a partial realization.
[[nodiscard]] core::Result<audio::AudioBuffer> materialize_stored_dc_window_cancellable(
    const DcCorrectionParameters& parameters, core::FrameRange processing_scope,
    audio::AudioBufferView complete_source, core::FrameRange expected_source_range,
    core::FrameRange output_window, core::FrameCount maximum_block_frames,
    const std::atomic<bool>* cancellation);

} // namespace rgsml::dsp
