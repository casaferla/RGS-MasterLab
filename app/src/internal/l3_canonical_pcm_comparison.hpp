#pragma once
#include <rgsml/audio/audio_buffer_view.hpp>
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <limits>
namespace rgsml::app::l3_automatch::canonical {
struct PcmComparison final {
    std::uint64_t samples{},different_bits{};
    double maximum_absolute_error{},maximum_reference_magnitude{};
    [[nodiscard]] bool bit_identical()const noexcept{return samples>0&&different_bits==0;}
};
namespace pcm_comparison_detail {
// Geometry and absolute window must match before reading sample storage.
[[nodiscard]] inline std::optional<PcmComparison> compare_payload(
    audio::AudioBufferView a,audio::AudioBufferView b) {
    if(a.format()!=b.format()||a.absolute_range()!=b.absolute_range()||
       a.frame_count()!=b.frame_count()||a.frame_count().value()<=0)return {};
    PcmComparison out;
    for(std::size_t c=0;c<a.format().channel_count();++c){
        const auto x=a.channel(c),y=b.channel(c);
        if(!x||!y||x.value()->size()!=y.value()->size())return {};
        for(std::size_t i=0;i<x.value()->size();++i){
            const auto v=(*x.value())[i],w=(*y.value())[i];
            if(!std::isfinite(v)||!std::isfinite(w)||
               out.samples==(std::numeric_limits<std::uint64_t>::max)())return {};
            const auto error=std::abs(v-w);
            if(!std::isfinite(error))return {};
            ++out.samples;
            if(std::bit_cast<std::uint64_t>(v)!=std::bit_cast<std::uint64_t>(w))++out.different_bits;
            out.maximum_absolute_error=(std::max)(out.maximum_absolute_error,error);
            out.maximum_reference_magnitude=(std::max)(out.maximum_reference_magnitude,std::abs(v));
        }
    }
    return out;
}
} // namespace pcm_comparison_detail

// A measurement, not an acceptance tolerance, M13 or M16 receipt.
// Preserve the strict same-domain contract for canonical Apply and history.
[[nodiscard]] inline std::optional<PcmComparison> compare_pcm(
    audio::AudioBufferView a,audio::AudioBufferView b) {
    if(a.timebase().frame_domain_id()!=b.timebase().frame_domain_id())return {};
    return pcm_comparison_detail::compare_payload(a,b);
}

// Narrow, directional diagnostic for M17's same-rate whole-programme
// source-to-output bridge. No SRC, partial window, or arbitrary relabeling.
[[nodiscard]] inline std::optional<PcmComparison> compare_same_rate_export_input(
    audio::AudioBufferView source,audio::AudioBufferView output,core::FrameCount expectedFullFrames) {
    if(source.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       output.timebase().frame_domain_id()!=audio::FrameDomainId::OUTPUT_RATE||
       source.absolute_start_frame().value()!=0||output.absolute_start_frame().value()!=0||
       expectedFullFrames.value()<=0||source.frame_count()!=expectedFullFrames||
       output.frame_count()!=expectedFullFrames)return {};
    return pcm_comparison_detail::compare_payload(source,output);
}
} // namespace rgsml::app::l3_automatch::canonical
