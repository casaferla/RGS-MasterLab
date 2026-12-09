#pragma once

#include <rgsml/audio/audio_buffer_view.hpp>
#include <rgsml/core/result.hpp>
#include <rgsml/core/resource_reference.hpp>
#include <cstdint>
#include <array>
#include <atomic>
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
[[nodiscard]] core::Result<DcMeanObservation> observe_dc_mean_cancellable(
    audio::AudioBufferView complete_source,core::FrameRange expected_source_range,
    core::FrameRange analysis_range,const std::atomic<bool>* cancellation);

// Runtime-only RAW diagnostic stamp. Not a persisted module identity or
// evidence of physical bias. The owner must supply the actual immutable
// RAW PCM and independently captured current source/request stamp.
// The source generation must change when PCM changes, even at the same path.
enum class DcAnalysisScopeOrigin : std::uint8_t {
    full_source, explicit_selection
};

struct RawDcObservationRequest final {
    core::ResourceReference resource;
    std::uint64_t owner_epoch;
    std::uint64_t source_generation;
    std::uint64_t request_revision;
    audio::AudioFormat native_format;
    core::FrameRange source_range;
    core::FrameRange analysis_range;
    DcAnalysisScopeOrigin scope_origin;
};

class RawDcObservation final {
public:
    [[nodiscard]] const RawDcObservationRequest& request() const noexcept { return request_; }
    [[nodiscard]] const DcMeanObservation& measurement() const noexcept { return measurement_; }
    // A value match is necessary, not sufficient, for publication. Recheck
    // on the actual owner thread using a newly captured authoritative stamp.
    [[nodiscard]] bool matches_current_request(const RawDcObservationRequest& current) const noexcept;
private:
    friend core::Result<RawDcObservation> observe_raw_dc_mean(
        audio::AudioBufferView, const RawDcObservationRequest&);
    friend core::Result<RawDcObservation> observe_raw_dc_mean_cancellable(
        audio::AudioBufferView,const RawDcObservationRequest&,const std::atomic<bool>*);
    RawDcObservation(RawDcObservationRequest request, DcMeanObservation measurement)
        : request_(std::move(request)), measurement_(std::move(measurement)) {}
    RawDcObservationRequest request_;
    DcMeanObservation measurement_;
};

// RAW is the sole supported tap of this isolated interface. The view itself
// cannot prove it is RAW; authenticating the tap is the caller's obligation.
[[nodiscard]] core::Result<RawDcObservation> observe_raw_dc_mean(
    audio::AudioBufferView complete_raw, const RawDcObservationRequest& request);
[[nodiscard]] core::Result<RawDcObservation> observe_raw_dc_mean_cancellable(
    audio::AudioBufferView complete_raw,const RawDcObservationRequest& request,
    const std::atomic<bool>* cancellation);

} // namespace rgsml::dsp
