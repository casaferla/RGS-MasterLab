#pragma once
#include <rgsml/audio/audio_buffer_view.hpp>
#include <QCryptographicHash>
#include <QString>
#include <algorithm>
#include <atomic>
#include <bit>
#include <limits>
#include <span>

namespace rgsml::app::internal {
// Version 1: channel-major, little-endian IEEE binary64 native SOURCE
// samples, without metadata or WAV headers. Geometry must be checked
// separately. No endian-dependent persistence on unsupported hosts.
// Read-only, bounded chunks; never duplicate full PCM.
[[nodiscard]] inline QString rp_native_pcm_sha256_v1(
    const audio::AudioBufferView& view,const std::atomic<bool>* cancellation=nullptr)
{
    if constexpr(std::endian::native!=std::endian::little||
                 sizeof(double)!=8||!std::numeric_limits<double>::is_iec559)return {};
    const auto cancelled=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(cancelled()||view.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       view.absolute_start_frame().value()!=0||view.frame_count().value()<=0||
       view.format().channel_count()==0||view.format().channel_count()>2)return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for(std::size_t channel=0;channel<view.format().channel_count();++channel){
        const auto pcm=view.channel(channel);
        if(!pcm||pcm.value()->size()!=static_cast<std::size_t>(view.frame_count().value()))return {};
        const auto bytes=std::as_bytes(*pcm.value());
        constexpr std::size_t chunk=64U*1024U;
        for(std::size_t offset=0;offset<bytes.size();){
            if(cancelled())return {};
            const auto count=std::min(chunk,bytes.size()-offset);
            hash.addData(QByteArrayView(reinterpret_cast<const char*>(bytes.data()+offset),
                static_cast<qsizetype>(count)));
            offset+=count;
        }
    }
    if(cancelled())return {};
    return QString::fromLatin1(hash.result().toHex());
}
} // namespace rgsml::app::internal
