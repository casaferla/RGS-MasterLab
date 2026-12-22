#pragma once
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/wav_reader.hpp>
#include <algorithm>
#include <atomic>

namespace rgsml::app::internal {
// Same complete native decode used by the existing SOURCE selector.
// Caller owns the reader and any required allocation reservation BEFORE
// entry. No selector state or processing chain access on this path.
[[nodiscard]] inline core::Result<audio::AudioBuffer> rp_decode_native_wav(
    audio::WavReader& reader,core::FrameCount block,
    const std::atomic<bool>* cancellation=nullptr)
{
    using Out=core::Result<audio::AudioBuffer>;
    const auto cancelled=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto refuse=[](const char* reason){return Out::failure(core::Error{core::ErrorCode::InvalidState,reason});};
    if(block.value()<=0)return refuse("RP_NATIVE_DECODE_BLOCK");
    if(cancelled())return refuse("RP_NATIVE_DECODE_CANCELLED");
    const auto info=reader.info();
    auto decoded=audio::AudioBuffer::create(info.audio_format(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},info.frame_count());
    if(!decoded)return decoded;
    std::int64_t completed=0;
    while(completed<info.frame_count().value()){
        if(cancelled())return refuse("RP_NATIVE_DECODE_CANCELLED");
        const auto countValue=std::min(block.value(),info.frame_count().value()-completed);
        const auto count=core::FrameCount::create(countValue);
        if(!count)return Out::failure(*count.error());
        auto destination=decoded.value()->mutable_view().subview(core::FrameIndex{completed},*count.value());
        if(!destination)return Out::failure(*destination.error());
        const auto read=reader.read_frames(core::FrameIndex{completed},*destination.value());
        if(!read)return Out::failure(*read.error());
        if(read.value()->value()!=countValue)return refuse("Prepared realization decode returned a short block.");
        completed+=countValue;
    }
    const auto closed=reader.close();
    if(!closed)return Out::failure(*closed.error());
    if(cancelled())return refuse("RP_NATIVE_DECODE_CANCELLED");
    return decoded;
}
} // namespace rgsml::app::internal
