#pragma once
#include <rgsml/audio/audio_buffer_view.hpp>
#include <optional>
#include <cstddef>
#include <cstdint>

namespace rgsml::app::internal {
// Coordinates only: zero-local A/B views and exact half-open SOURCE crop.
// No authority to install, resample, play or apply the correction.
struct RpPrivateReviewViewGeometry final {
    core::FrameRange source,crop,local;
    core::FrameCount count;
    [[nodiscard]] static std::optional<RpPrivateReviewViewGeometry> make(
        const audio::AudioBufferView& sourceView,std::size_t begin,std::size_t end)
    {
        const auto frames=sourceView.frame_count().value();
        const auto channels=sourceView.format().channel_count();
        if(frames<=0||(channels!=1&&channels!=2)||
           sourceView.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
           sourceView.absolute_start_frame().value()!=0||
           sourceView.absolute_end_frame().value()!=frames||
           begin>=end||end>static_cast<std::uint64_t>(frames))return {};
        const auto length=static_cast<std::int64_t>(end-begin);
        const auto count=core::FrameCount::create(length);
        const auto crop=core::FrameRange::create(core::FrameIndex{static_cast<std::int64_t>(begin)},
            core::FrameIndex{static_cast<std::int64_t>(end)});
        const auto local=core::FrameRange::create(core::FrameIndex{0},core::FrameIndex{length});
        if(!count||!crop||!local)return {};
        return RpPrivateReviewViewGeometry{sourceView.absolute_range(),*crop.value(),*local.value(),*count.value()};
    }
};
}
