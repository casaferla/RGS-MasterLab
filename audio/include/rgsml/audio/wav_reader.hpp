#pragma once

#include <rgsml/audio/audio_buffer_view.hpp>
#include <rgsml/audio/wav_format.hpp>
#include <rgsml/core/resource_io.hpp>
#include <rgsml/core/result.hpp>

#include <cstdint>
#include <memory>
#include <optional>

namespace rgsml::audio {

// Seekable, read-only WAV v1 decoder. It owns one Task 004 resource reader and
// never exposes or logs the resource locator.
class WavReader final {
public:
    [[nodiscard]] static core::Result<std::unique_ptr<WavReader>> open(
        std::unique_ptr<core::IResourceReader> source);

    WavReader(WavReader&&) noexcept = default;
    WavReader& operator=(WavReader&&) noexcept = default;
    WavReader(const WavReader&) = delete;
    WavReader& operator=(const WavReader&) = delete;
    ~WavReader() noexcept = default;

    [[nodiscard]] const WavStreamInfo& info() const noexcept;
    // Upper bound of the simultaneous native staging PCM and encoded
    // batch payload of one read_frames call. Excludes allocator overhead,
    // resource IO, WAV header parsing and the caller-owned destination.
    [[nodiscard]] std::optional<std::uint64_t> read_payload_scratch_upper_bound(
        core::FrameCount maximum_read_frames) const noexcept;
    [[nodiscard]] core::Result<core::FrameCount> read_frames(
        core::FrameIndex absoluteStart,
        MutableAudioBufferView destination);
    [[nodiscard]] core::Status close();

private:
    static constexpr std::int64_t kReadFramesPerBatch=256;
    WavReader(
        std::unique_ptr<core::IResourceReader> source,
        WavStreamInfo info) noexcept;

    [[nodiscard]] static core::Result<WavStreamInfo> parse(
        core::IResourceReader& source);

    std::unique_ptr<core::IResourceReader> source_;
    WavStreamInfo info_;
    bool closed_{false};
};

}  // namespace rgsml::audio
