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
// A measurement, not an acceptance tolerance, M13 or M16 receipt.
// Geometry, source domain and absolute window must match.
[[nodiscard]] inline std::optional<PcmComparison> compare_pcm(
    audio::AudioBufferView a,audio::AudioBufferView b) {
    if(a.format()!=b.format()||a.absolute_range()!=b.absolute_range()||
       a.timebase().frame_domain_id()!=b.timebase().frame_domain_id()||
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
} // namespace rgsml::app::l3_automatch::canonical
