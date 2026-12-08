#pragma once

#include <rgsml/audio/audio_buffer_view.hpp>
#include <rgsml/core/result.hpp>
#include <array>
#include <optional>

namespace rgsml::dsp {

// Descriptive O1 measurement only. This record carries native geometry,
// not resource identity/revision or an authorization to modify samples.
// Publication and freshness remain the source-owner's responsibility.
struct DcMeanObservation final {
    audio::AudioFormat format;
    core::FrameRange source_range;
    core::FrameRange analysis_range;
    core::FrameCount sample_count;
    std::array<std::optional<double>,2> means_fs;
};

// The caller must pass the complete native source, not a cropped block.
// expected_source_range is the independently known source extent.
// All channels and frames are checked for finite PCM, including outside
// analysis_range. No causal inference, threshold, proposal or correction.
[[nodiscard]] core::Result<DcMeanObservation> observe_dc_mean(
    audio::AudioBufferView complete_source,
    core::FrameRange expected_source_range,
    core::FrameRange analysis_range);

} // namespace rgsml::dsp
